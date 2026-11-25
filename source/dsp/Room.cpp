#include "Room.h"

#include "physics/Rooms.h"

#include <algorithm>

void Room::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    dcPole = 1.0f - Dsp::twoPi * 5.0f / (float) sampleRate;

    // Two hundred milliseconds of what the capsule heard, and sixty per tail line: more
    // than a room of any size this side of a cathedral can use. Allocated here, once.
    const auto ringSize = Dsp::ringSizeFor ((int) (sampleRate * 0.20));
    ring.assign ((size_t) ringSize, 0.0f);
    ringMask = ringSize - 1;

    const auto lineSize = Dsp::ringSizeFor ((int) (sampleRate * 0.06));

    for (auto& line : lines)
    {
        line.buffer.assign ((size_t) lineSize, 0.0f);
        line.mask = lineSize - 1;
    }

    clear();
}

void Room::clear() noexcept
{
    resetState();

    std::fill (ring.begin(), ring.end(), 0.0f);
    ringWrite = 0;
    built = false;
}

void Room::resetState() noexcept
{
    for (auto& tap : taps)
        tap.lpState = 0.0f;

    for (auto& line : lines)
    {
        std::fill (line.buffer.begin(), line.buffer.end(), 0.0f);
        line.write = 0;
        line.lpState = 0.0f;
        line.dcState = 0.0f;
        line.dcInput = 0.0f;
    }
}

void Room::snap() noexcept
{
    lateGain = lateGainTarget;

    for (auto& tap : taps)
    {
        tap.gain = tap.targetGain;
        tap.delaySamples = tap.targetDelay;
        tap.lpCoefficient = tap.targetLp;
    }

    for (auto& line : lines)
    {
        line.feedback = line.targetFeedback;
        line.lpCoefficient = line.targetLp;
    }
}

//==============================================================================
void Room::build (const Shape& shape) noexcept
{
    const auto room = Physics::roomFor (shape.size, shape.placement);

    const auto absorption = juce::jlimit (0.05f, 0.9f, 0.06f + 0.62f * shape.damping);
    const auto seconds = juce::jlimit (0.18f, 4.0f, Physics::reverberationTime (room, absorption));
    reverb.store (seconds, std::memory_order_relaxed);

    buildReflections (room, shape, absorption);
    buildTail (room, shape.damping, seconds);
}

void Room::buildReflections (const Physics::RoomSpec& room, const Shape& shape, float alpha) noexcept
{
    // **The room is listened to from inside the room, not from the grille.** A capsule
    // five centimetres from a cone is 30 dB above the walls; mixing that spill back in
    // would be a room nobody could hear, and turning the send up to compensate would be
    // an effect pretending to be physics. What this computes instead is the room *as a
    // room microphone would hear it* -- a metre or two out, where the reflections stand
    // at a level worth having. The mix control is the fader between the close microphone
    // and that one, which is exactly how a room is added in a real session.
    const auto roomMicDistance = microphoneDistance (shape.size);

    const auto sourceX = room.positionX;
    const auto sourceY = room.positionY;
    const auto sourceZ = sourceHeightM;

    const auto micPosX = sourceX + shape.micOffset.x;
    const auto micPosY = sourceY + roomMicDistance;
    const auto micPosZ = sourceZ + shape.micOffset.y;

    const auto directX = micPosX - sourceX;
    const auto directY = micPosY - sourceY;
    const auto directZ = micPosZ - sourceZ;
    const auto directDistance = roomMicDistance;

    // The microphone points at the baffle: its axis is -y, so a wave arriving from +y is
    // on axis. Used to weight each reflection by where it comes from, which is how a
    // cardioid rejects the wall behind it.
    const auto micAxisX = -directX / directDistance;
    const auto micAxisY = -directY / directDistance;
    const auto micAxisZ = -directZ / directDistance;

    const auto polar = juce::jlimit (0.0f, 1.0f, shape.micPolar);

    const auto patternFor = [polar] (float cosIncidence)
    {
        return (1.0f - polar) + polar * juce::jlimit (-1.0f, 1.0f, cosIncidence);
    };

    struct Candidate
    {
        float delaySamples = 0.0f;
        float gain = 0.0f;
        float corner = 20000.0f;
    };

    std::array<Candidate, 96> candidates {};
    int count = 0;

    const auto consider = [&] (float x, float y, float z, int bounces)
    {
        if (count >= (int) candidates.size())
            return;

        const auto dx = x - micPosX;
        const auto dy = y - micPosY;
        const auto dz = z - micPosZ;
        const auto distance = std::sqrt (dx * dx + dy * dy + dz * dz);

        if (distance <= directDistance || distance > 80.0f)
            return;

        // The reflection leaves the cabinet and arrives at the room microphone after the
        // whole path, not after the difference from a close one: the close capsule's own
        // delay is a fraction of a millisecond and is already in the direct sound.
        const auto delay = distance / Physics::speedOfSound;

        if (delay > 0.12f || delay < 1.0f / (float) sampleRate)
            return;

        // Each reflection loses what the wall and the air take. Beyond the second order
        // the model stops enumerating them and the diffuse tail takes over, so the ones
        // it does enumerate carry a small lift for the ones it does not.
        const auto reflection = std::pow (1.0f - alpha, (float) juce::jlimit (1, 4, bounces));
        const auto incidence = (dx * micAxisX + dy * micAxisY + dz * micAxisZ) / juce::jmax (1.0e-6f, distance);
        const auto gain = (directDistance / distance) * reflection * patternFor (incidence) * 1.2f;

        if (std::abs (gain) < 1.0e-4f)
            return;

        Candidate candidate;
        candidate.delaySamples = delay * (float) sampleRate;
        candidate.gain = gain;
        candidate.corner = 20000.0f * std::exp (-distance / 55.0f);
        candidates[(size_t) count++] = candidate;
    };

    // The image sources, up to two reflections deep, which is where the ear stops counting
    // them and the diffuse tail takes over.
    //
    // Per axis an image sits at 2mL + (1 - 2p)s, for a source at s in a room L long and p
    // either 0 or 1, and it has been reflected |2m - p| times: (0, 0) is the source
    // itself, (0, 1) and (1, 1) are the two walls once each, (+-1, 0) is both walls.
    // Orders one and two over three axes are 6 + 18 = 24 images, which is the number of
    // early taps.
    const auto image = [] (int m, int p, float length, float source)
    {
        return 2.0f * (float) m * length + (p == 0 ? source : -source);
    };

    for (int mx = -1; mx <= 1; ++mx)
        for (int px = 0; px <= 1; ++px)
            for (int my = -1; my <= 1; ++my)
                for (int py = 0; py <= 1; ++py)
                    for (int mz = -1; mz <= 1; ++mz)
                        for (int pz = 0; pz <= 1; ++pz)
                        {
                            const auto order = std::abs (2 * mx - px) + std::abs (2 * my - py)
                                             + std::abs (2 * mz - pz);

                            if (order == 0 || order > 2)
                                continue;

                            consider (image (mx, px, room.width, sourceX),
                                      image (my, py, room.depth, sourceY),
                                      image (mz, pz, room.height, sourceZ),
                                      order);
                        }

    // Shortest first, and only as many as there are taps. The earliest are the ones an
    // ear separates; the rest are the beginning of the tail.
    std::sort (candidates.begin(), candidates.begin() + count,
               [] (const Candidate& a, const Candidate& b) { return a.delaySamples < b.delaySamples; });

    const auto active = juce::jmin (count, numTaps);
    activeTaps.store (active, std::memory_order_relaxed);
    firstReflection.store (active > 0 ? candidates[0].gain : 0.0f, std::memory_order_relaxed);

    for (int i = 0; i < numTaps; ++i)
    {
        auto& tap = taps[(size_t) i];

        if (i < active)
        {
            const auto& candidate = candidates[(size_t) i];
            tap.targetDelay = juce::jmax (1.0f, candidate.delaySamples);
            tap.targetGain = candidate.gain;
            tap.targetLp = Dsp::onePoleCoefficient (Dsp::clampFrequency (candidate.corner, sampleRate), sampleRate);
        }
        else
        {
            tap.targetDelay = 1.0f;
            tap.targetGain = 0.0f;
            tap.targetLp = 1.0f;
        }

        // The filter's state is deliberately left alone: zeroing it is right only when the
        // room is built from nothing, and is a click every time the room is merely
        // adjusted. `resetState` owns that, after a model change.
    }
}

void Room::buildTail (const Physics::RoomSpec& room, float damping, float reverbSeconds) noexcept
{
    // Eight delay lines at the room's mean free path, mixed through a Hadamard matrix:
    // the standard feedback delay network, whose decay time is set from Sabine rather
    // than dialled in by ear, and whose lines are long enough in a bigger room to give a
    // bigger room.
    const auto volume = room.volume();
    const auto surface = juce::jmax (1.0f, room.surfaceArea());
    const auto meanFreePath = 4.0f * volume / surface;

    constexpr std::array<float, numLines> spread { 0.55f, 0.68f, 0.81f, 0.95f,
                                                   1.09f, 1.24f, 1.41f, 1.60f };

    auto averageFeedback = 0.0f;

    for (int i = 0; i < numLines; ++i)
    {
        auto& line = lines[(size_t) i];

        const auto seconds = juce::jlimit (0.0006f, 0.09f,
                                           meanFreePath / Physics::speedOfSound * spread[(size_t) i]);

        line.targetLength = juce::jlimit (2.0f, (float) line.mask * 0.9f, seconds * (float) sampleRate);
        line.targetFeedback = juce::jlimit (0.35f, 0.995f,
                                            std::pow (10.0f, -3.0f * seconds / juce::jmax (0.1f, reverbSeconds)));
        line.targetLp = Dsp::onePoleCoefficient (Dsp::clampFrequency (16000.0f - 12500.0f * damping, sampleRate),
                                                 sampleRate);
        averageFeedback += line.targetFeedback;

        if (! built)
        {
            line.length = line.targetLength;
            line.feedback = line.targetFeedback;
            line.lpCoefficient = line.targetLp;
        }
    }

    built = true;

    averageFeedback /= (float) numLines;
    lateGainTarget = 6.0f * (1.0f - averageFeedback);
}

#include "Room.h"

#include "physics/Rooms.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    /** Which way a sound leaving the cabinet along (`leftX`, `leftY`, `leftZ`) is heard, as
        the cabinet's front is pointed. The front is horizontal, so only the horizontal part
        of the direction is compared against it.

        **A guitar cabinet beams forward.** The cone's top octaves leave in its front, and
        a sound that left towards the back is quieter and duller than one that left towards
        the room. Straight out of the back it keeps 0.35 of its level and 0.3 of its top end,
        which is what turning the cabinet to a wall changes in a real room. */
    struct Directivity
    {
        float radiation = 1.0f;
        float dullness = 1.0f;
    };

    Directivity directivityToward (float leftX, float leftY, float leftZ,
                                   float facingX, float facingY, float facingZ) noexcept
    {
        // The vertical term is last and is an exact zero for a cabinet standing level, so a level
        // cabinet's room is the room it was before cabinets could lean back.
        const auto length = juce::jmax (1.0e-6f, std::sqrt (leftX * leftX + leftY * leftY + leftZ * leftZ));
        const auto cosTheta = juce::jlimit (-1.0f, 1.0f, (leftX * facingX + leftY * facingY + leftZ * facingZ) / length);
        const auto front = 0.5f + 0.5f * cosTheta;

        return { 0.35f + 0.65f * front, 0.3f + 0.7f * front };
    }
}

void Room::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    dcPole = 1.0f - Dsp::twoPi * 5.0f / (float) sampleRate;

    // Two hundred milliseconds of what the cabinet radiated, and sixty per tail line: more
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
    pairGain = 0.0f;
}

void Room::resetState() noexcept
{
    for (auto& mic : mics)
    {
        mic.direct.lpState = 0.0f;

        for (auto& tap : mic.taps)
            tap.lpState = 0.0f;
    }

    for (auto& line : lines)
    {
        std::fill (line.buffer.begin(), line.buffer.end(), 0.0f);
        line.write = 0;
        line.lpState = 0.0f;
        line.dcState = 0.0f;
        line.dcInput = 0.0f;
    }

    // The second microphone starts again from its targets when it is next in use.
    pairActive = false;
}

namespace
{
    void landTap (float& gain, float& delay, float& lpCoefficient, float targetGain, float targetDelay, float targetLp) noexcept
    {
        gain = targetGain;
        delay = targetDelay;
        lpCoefficient = targetLp;
    }
}

void Room::snap() noexcept
{
    lateGain = lateGainTarget;

    for (auto& mic : mics)
    {
        landTap (mic.direct.gain, mic.direct.delaySamples, mic.direct.lpCoefficient,
                 mic.direct.targetGain, mic.direct.targetDelay, mic.direct.targetLp);

        for (auto& tap : mic.taps)
            landTap (tap.gain, tap.delaySamples, tap.lpCoefficient, tap.targetGain, tap.targetDelay, tap.targetLp);
    }

    pairGain = pairGainTarget;

    for (auto& line : lines)
    {
        line.feedback = line.targetFeedback;
        line.lpCoefficient = line.targetLp;
    }
}

void Room::startMic (RoomMic& mic) noexcept
{
    // Every filter is cleared and every gain and delay lands on its target: a microphone
    // coming into use has no history to sweep out of.
    landTap (mic.direct.gain, mic.direct.delaySamples, mic.direct.lpCoefficient,
             mic.direct.targetGain, mic.direct.targetDelay, mic.direct.targetLp);
    mic.direct.lpState = 0.0f;

    for (auto& tap : mic.taps)
    {
        landTap (tap.gain, tap.delaySamples, tap.lpCoefficient, tap.targetGain, tap.targetDelay, tap.targetLp);
        tap.lpState = 0.0f;
    }
}

//==============================================================================
void Room::build (const Shape& shape) noexcept
{
    const auto room = Physics::placeCabinet (Physics::roomFor (shape.size),
                                             { shape.cabX, shape.cabY, shape.cabAngleDegrees, shape.cabTiltDegrees },
                                             shape.cabWidthM, shape.cabDepthM);

    const auto absorption = juce::jlimit (0.05f, 0.9f, 0.06f + 0.62f * shape.damping);
    const auto seconds = juce::jlimit (0.18f, 4.0f, Physics::reverberationTime (room, absorption));
    reverb.store (seconds, std::memory_order_relaxed);

    diffuse = Physics::diffuseSensitivityOf (shape.micPolar);

    const auto first = buildMic (mics[0], room, shape.micFractions[0], shape, absorption);
    buildMic (mics[1], room, shape.micFractions[1], shape, absorption);

    pairGainTarget = shape.pair ? 1.0f : 0.0f;

    activeTaps.store (first.active, std::memory_order_relaxed);
    firstReflection.store (first.firstGain, std::memory_order_relaxed);
    micDistance.store (first.distance, std::memory_order_relaxed);

    buildTail (room, shape.damping, seconds);
}

Room::MicBuild Room::buildMic (RoomMic& mic, const Physics::RoomSpec& room, Physics::RoomPoint fractions,
                               const Shape& shape, float alpha) noexcept
{
    const auto placed = roomMicrophone (room, fractions);
    const auto source = sourcePosition (room);

    const auto micX = placed.position.x;
    const auto micY = placed.position.y;
    const auto micZ = placed.position.z;

    // The microphone is aimed at the cabinet's source, so a sound arriving from the cabinet is
    // on axis: `axis` is the unit vector from the microphone to the source.
    const auto axisX = placed.axis.x;
    const auto axisY = placed.axis.y;
    const auto axisZ = placed.axis.z;

    // The direct sound's path, from the source to the microphone.
    const auto directX = micX - source.x;
    const auto directY = micY - source.y;
    const auto directZ = micZ - source.z;

    // Every reflection is normalised against the path the direct sound takes, so it is judged
    // at the microphone's own distance, and a reflection of the direct sound is never louder
    // than the sound it follows.
    const auto directDistance = juce::jmax (1.0e-3f, std::sqrt (directX * directX + directY * directY + directZ * directZ));

    // The cabinet's facing direction: what source directivity is measured against. The front
    // points where `yaw` says -- at zero, into the room along +y, turning towards +x as it
    // grows -- and is lifted towards the ceiling by the tilt, so a cabinet leaned back sends
    // its beam up and gives the floor less and the ceiling more.
    const auto yaw = juce::degreesToRadians (room.yawDegrees);
    const auto tilt = juce::degreesToRadians (room.tiltDegrees);
    const auto level = std::cos (tilt);
    const auto facingX = std::sin (yaw) * level, facingY = std::cos (yaw) * level, facingZ = std::sin (tilt);

    const auto polar = juce::jlimit (0.0f, 1.0f, shape.micPolar);

    const auto patternFor = [polar] (float cosIncidence)
    {
        return (1.0f - polar) + polar * juce::jlimit (-1.0f, 1.0f, cosIncidence);
    };

    //----------------------------------------------------------------------
    // The direct sound: the cabinet's radiation toward the microphone, one path long. Its
    // incidence is on axis by construction, so the pattern is one for every microphone, but it
    // is still computed against the aim, the same as a reflection, so a change to the aim is
    // a change to the sound rather than a constant left behind.
    {
        const auto incidence = ((source.x - micX) * axisX + (source.y - micY) * axisY + (source.z - micZ) * axisZ)
                             / directDistance;
        const auto directivity = directivityToward (directX, directY, directZ, facingX, facingY, facingZ);

        mic.direct.targetDelay = juce::jmax (1.0f, directDistance / Physics::speedOfSound * (float) sampleRate);
        mic.direct.targetGain = directivity.radiation * patternFor (incidence);
        mic.direct.targetLp = Dsp::onePoleCoefficient (Dsp::clampFrequency (20000.0f * std::exp (-directDistance / 55.0f) * directivity.dullness,
                                                                            sampleRate),
                                                       sampleRate);
    }

    //----------------------------------------------------------------------
    // The reflections.
    struct Candidate
    {
        float delaySamples = 0.0f;
        float gain = 0.0f;
        float corner = 20000.0f;
        bool heard = false;
    };

    // One slot per image, for good: the image a slot holds is the same image whatever the room,
    // the cabinet or the microphone does. They used to be sorted by arrival and handed to the taps
    // by rank, so two reflections passing each other as something moved swapped taps -- each tap's
    // delay then glided across the gap between them and its level and tone jumped, which is a zip
    // and a tick every time the order changed. Now a move only moves each tap's own delay.
    std::array<Candidate, numTaps> candidates {};
    int slot = 0;

    // Per axis, the image is reached by reflecting off that axis's walls |2m - p| times.
    // The ones it took an odd number of times have been flipped, and that is what the
    // direction the ray really left the cabinet in looks like.
    const auto consider = [&] (float x, float y, float z, int order, int reflectionsX, int reflectionsY, int reflectionsZ)
    {
        if (slot >= (int) candidates.size())
            return;

        auto& candidate = candidates[(size_t) slot++];

        const auto dx = x - micX;
        const auto dy = y - micY;
        const auto dz = z - micZ;
        const auto distance = std::sqrt (dx * dx + dy * dy + dz * dz);

        if (distance <= directDistance || distance > 80.0f)
            return;

        // The reflection leaves the cabinet and arrives at the microphone after the whole path,
        // not after the difference from a close one: the close capsule's own delay is a fraction
        // of a millisecond and is already in the direct sound.
        const auto delay = distance / Physics::speedOfSound;

        if (delay > 0.12f || delay < 1.0f / (float) sampleRate)
            return;

        // Each reflection loses what the wall and the air take. Beyond the second order the model
        // stops enumerating them and the diffuse tail takes over, so the ones it does enumerate
        // carry a small lift for the ones it does not.
        const auto reflection = std::pow (1.0f - alpha, (float) juce::jlimit (1, 4, order));

        // The microphone's pattern is judged against its own aim: a wave arriving from the cabinet's
        // side is on axis, and one arriving from behind the microphone is rejected by a cardioid.
        const auto incidence = (dx * axisX + dy * axisY + dz * axisZ) / juce::jmax (1.0e-6f, distance);

        // The direction the ray really left the cabinet in: the vector from the image back to the
        // microphone, folded back along the axes that were reflected an odd number of times.
        const auto leftX = -dx * ((reflectionsX & 1) ? -1.0f : 1.0f);
        const auto leftY = -dy * ((reflectionsY & 1) ? -1.0f : 1.0f);
        const auto leftZ = -dz * ((reflectionsZ & 1) ? -1.0f : 1.0f);
        const auto directivity = directivityToward (leftX, leftY, leftZ, facingX, facingY, facingZ);

        const auto gain = (directDistance / distance) * reflection * patternFor (incidence) * 1.2f * directivity.radiation;

        if (std::abs (gain) < 1.0e-4f)
            return;

        candidate.delaySamples = delay * (float) sampleRate;
        candidate.gain = gain;
        candidate.corner = 20000.0f * std::exp (-distance / 55.0f) * directivity.dullness;
        candidate.heard = true;
    };

    // The image sources, up to two reflections deep, which is where the ear stops counting them
    // and the diffuse tail takes over.
    //
    // Per axis an image sits at 2mL + (1 - 2p)s, for a source at s in a room L long and p either
    // 0 or 1, and it has been reflected |2m - p| times: (0, 0) is the source itself, (0, 1) and
    // (1, 1) are the two walls once each, (+-1, 0) is both walls. Orders one and two over three
    // axes are 6 + 18 = 24 images, which is the number of early taps.
    const auto image = [] (int m, int p, float length, float at)
    {
        return 2.0f * (float) m * length + (p == 0 ? at : -at);
    };

    for (int mx = -1; mx <= 1; ++mx)
        for (int px = 0; px <= 1; ++px)
            for (int my = -1; my <= 1; ++my)
                for (int py = 0; py <= 1; ++py)
                    for (int mz = -1; mz <= 1; ++mz)
                        for (int pz = 0; pz <= 1; ++pz)
                        {
                            const auto reflectionsX = std::abs (2 * mx - px);
                            const auto reflectionsY = std::abs (2 * my - py);
                            const auto reflectionsZ = std::abs (2 * mz - pz);
                            const auto order = reflectionsX + reflectionsY + reflectionsZ;

                            if (order == 0 || order > 2)
                                continue;

                            consider (image (mx, px, room.width, source.x),
                                      image (my, py, room.depth, source.y),
                                      image (mz, pz, room.height, source.z),
                                      order, reflectionsX, reflectionsY, reflectionsZ);
                        }

    // Each image into its own tap. One that is not heard -- beyond the early window, inside the
    // direct sound, or too quiet -- is faded out at the delay it had, rather than moved.
    auto active = 0;
    auto firstDelay = std::numeric_limits<float>::max();
    auto firstGain = 0.0f;

    for (int i = 0; i < numTaps; ++i)
    {
        auto& tap = mic.taps[(size_t) i];
        const auto& candidate = candidates[(size_t) i];

        if (candidate.heard)
        {
            tap.targetDelay = juce::jmax (1.0f, candidate.delaySamples);

            // A tap coming in from silence starts at its own delay: there is nothing to glide from.
            if (std::abs (tap.gain) < 1.0e-6f)
                tap.delaySamples = tap.targetDelay;
            tap.targetGain = candidate.gain;
            tap.targetLp = Dsp::onePoleCoefficient (Dsp::clampFrequency (candidate.corner, sampleRate), sampleRate);

            ++active;

            if (candidate.delaySamples < firstDelay)
            {
                firstDelay = candidate.delaySamples;
                firstGain = candidate.gain;
            }
        }
        else
        {
            tap.targetGain = 0.0f;
        }

        // The filter's state is deliberately left alone: zeroing it is right only when the room is
        // built from nothing, and is a click every time the room is merely adjusted. `resetState`
        // owns that, after a model change.
    }

    MicBuild result;
    result.active = active;
    result.firstGain = firstGain;
    result.distance = directDistance;
    return result;
}

Room::Point3 Room::sourcePosition (const Physics::RoomSpec& room) noexcept
{
    return { room.positionX, room.positionY, sourceHeightM };
}

Room::RoomMicrophone Room::roomMicrophone (const Physics::RoomSpec& room, Physics::RoomPoint fractions) noexcept
{
    const auto spot = Physics::roomMicPosition (room, fractions.x, fractions.y);
    const Point3 position { spot.x, spot.y, roomMicHeightM };

    // A microphone stands at 1.2 m and the source at 0.38 m, so the two are never in the same
    // place and the aim is always defined.
    const auto source = sourcePosition (room);
    const auto dx = source.x - position.x;
    const auto dy = source.y - position.y;
    const auto dz = source.z - position.z;
    const auto length = juce::jmax (1.0e-6f, std::sqrt (dx * dx + dy * dy + dz * dz));

    return { position, { dx / length, dy / length, dz / length } };
}

void Room::buildTail (const Physics::RoomSpec& room, float damping, float reverbSeconds) noexcept
{
    // Eight delay lines at the room's mean free path, mixed through a Hadamard matrix: the
    // standard feedback delay network, whose decay time is set from Sabine rather than dialled
    // in by ear, and whose lines are long enough in a bigger room to give a bigger room.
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

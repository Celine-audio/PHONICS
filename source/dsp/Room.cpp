#include "Room.h"

#include "physics/Rooms.h"

#include <algorithm>
#include <cmath>
#include <limits>

void Room::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    dcPole = 1.0f - Dsp::twoPi * 5.0f / (float) sampleRate;

    // Two hundred milliseconds of what the cabinet radiated, and sixty per tail line: more
    // than a room of any size this side of a cathedral can use. Allocated here, once.
    const auto ringSize = Dsp::ringSizeFor ((int) (sampleRate * 0.20));
    ring.assign ((size_t) ringSize, 0.0f);
    rearRing.assign ((size_t) ringSize, 0.0f);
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
    std::fill (rearRing.begin(), rearRing.end(), 0.0f);
    ringWrite = 0;
    built = false;
    pairGain = 0.0f;
}

void Room::resetState() noexcept
{
    for (auto& mic : mics)
        for (auto* paths : { &mic.front, &mic.rear })
        {
            paths->direct.lpState = 0.0f;

            for (auto& tap : paths->taps)
                tap.lpState = 0.0f;
        }

    tailFrontState = 0.0f;
    tailRearState = 0.0f;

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
    template <typename Tap>
    void landTap (Tap& tap) noexcept
    {
        tap.gain = tap.targetGain;
        tap.delaySamples = tap.targetDelay;
        tap.lpCoefficient = tap.targetLp;
    }
}

void Room::snap() noexcept
{
    lateGain = lateGainTarget;

    for (auto& mic : mics)
        for (auto* paths : { &mic.front, &mic.rear })
        {
            landTap (paths->direct);

            for (auto& tap : paths->taps)
                landTap (tap);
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
    for (auto* paths : { &mic.front, &mic.rear })
    {
        landTap (paths->direct);
        paths->direct.lpState = 0.0f;

        for (auto& tap : paths->taps)
        {
            landTap (tap);
            tap.lpState = 0.0f;
        }
    }
}

//==============================================================================
Physics::BoxPoint Room::Scene::local (float x, float y, float z) const noexcept
{
    const auto dx = x - centreX, dy = y - centreY;
    return { dx * rightX + dy * rightY, dx * forwardX + dy * forwardY, z };
}

Room::Point3 Room::Scene::world (const Physics::BoxPoint& p) const noexcept
{
    return { centreX + p.x * rightX + p.y * forwardX, centreY + p.x * rightY + p.y * forwardY, p.z };
}

void Room::build (const Shape& shape) noexcept
{
    const auto room = Physics::placeCabinet (Physics::roomFor (shape.size),
                                             { shape.cabX, shape.cabY, shape.cabAngleDegrees, shape.cabTiltDegrees },
                                             shape.cabWidthM, shape.cabDepthM, shape.cabSourceHeightM);

    const auto absorption = juce::jlimit (0.05f, 0.9f, 0.06f + 0.62f * shape.damping);
    const auto seconds = juce::jlimit (0.18f, 4.0f, Physics::reverberationTime (room, absorption));
    reverb.store (seconds, std::memory_order_relaxed);

    diffuse = Physics::diffuseSensitivityOf (shape.micPolar);

    // The cabinet in the room, as an obstacle in its own frame: its front points where `yaw` says --
    // at zero into the room along +y, turning towards +x as it grows.
    const auto yaw = juce::degreesToRadians (room.yawDegrees);
    const auto tilt = juce::degreesToRadians (room.tiltDegrees);

    Scene scene;
    scene.room = room;
    scene.box = { shape.cabWidthM, shape.cabDepthM, juce::jmax (0.1f, shape.cabHeightM) };
    scene.centreX = room.positionX;
    scene.centreY = room.positionY;
    scene.forwardX = std::sin (yaw);
    scene.forwardY = std::cos (yaw);
    scene.rightX = std::cos (yaw);
    scene.rightY = -std::sin (yaw);

    // The front's facing, lifted towards the ceiling by the tilt, so a cabinet leaned back sends its
    // beam up and gives the floor less and the ceiling more; the back's is the front's turned round.
    // The box as an obstacle stands upright: the lean is in where it aims, not in what it shades.
    const auto level = std::cos (tilt);
    const auto facingX = std::sin (yaw) * level, facingY = std::cos (yaw) * level, facingZ = std::sin (tilt);

    // Each source a centimetre off its face, so a sound leaving it away from the box is in clear air
    // and one leaving into the box has to go round.
    const auto out = 0.5f * shape.cabDepthM + 0.01f;

    Source front;
    front.position = { scene.centreX + scene.forwardX * out, scene.centreY + scene.forwardY * out, shape.cabSourceHeightM };
    front.facingX = facingX;
    front.facingY = facingY;
    front.facingZ = facingZ;
    front.radiusM = shape.frontRadiusM;

    Source rear;
    rear.position = { scene.centreX - scene.forwardX * out, scene.centreY - scene.forwardY * out,
                      juce::jlimit (0.02f, scene.box.height - 0.02f, shape.rearHeightM) };
    rear.facingX = -facingX;
    rear.facingY = -facingY;
    rear.facingZ = -facingZ;
    rear.radiusM = shape.rearRadiusM;

    rearOpen = shape.rearOpen;

    // The tail is the power the cabinet puts into the room, summed over every direction. A front and
    // a back in opposition, `s` apart, put in (k s)^2 / 3 of what one of them alone does at the
    // bottom -- the dipole's, averaged over the sphere -- which is what the back heard `s / (c sqrt 3)`
    // after the front gives. `s` is the way round the box: its depth and half its width.
    const auto separation = shape.cabDepthM + 0.5f * shape.cabWidthM;
    tailRearDelay = juce::jlimit (1.0f, (float) ringMask - 4.0f,
                                  separation / (Physics::speedOfSound * std::sqrt (3.0f)) * (float) sampleRate);

    // The tail is fed what each source puts into the room in every direction, its power, which is
    // its sound on its axis less what its beam keeps out of the rest of the room. A piston's beam is
    // two to one at the bottom (a half-space, the baffle step's share) and (k a)^2 above, so its power
    // against its axis is a one-pole at k a = sqrt 2: a 12" cone's at 640 Hz, which is why a room
    // fed by a guitar cabinet is darker than the cabinet heard in front of it.
    const auto powerCorner = [] (float radius)
    {
        return std::sqrt (2.0f) * Physics::speedOfSound / (Dsp::twoPi * juce::jmax (0.01f, radius));
    };

    tailFrontLp = Dsp::onePoleCoefficient (Dsp::clampFrequency (powerCorner (shape.frontRadiusM), sampleRate), sampleRate);
    tailRearLp = Dsp::onePoleCoefficient (Dsp::clampFrequency (powerCorner (shape.rearRadiusM), sampleRate), sampleRate);

    // Absorbers take the top of a reflection before its bottom; the tail's lines lose it at the same
    // corner (`buildTail`).
    wallCornerHz = 16000.0f - 12500.0f * shape.damping;

    MicBuild first;

    for (size_t i = 0; i < mics.size(); ++i)
    {
        const auto placed = roomMicrophone (room, shape.micFractions[i]);
        const auto heard = buildPaths (mics[i].front, scene, front, placed, shape.micPolar, absorption);

        if (i == 0)
            first = heard;

        if (rearOpen)
        {
            buildPaths (mics[i].rear, scene, rear, placed, shape.micPolar, absorption);
        }
        else
        {
            mics[i].rear.direct.targetGain = 0.0f;

            for (auto& tap : mics[i].rear.taps)
                tap.targetGain = 0.0f;
        }
    }

    pairGainTarget = shape.pair ? 1.0f : 0.0f;

    activeTaps.store (first.active, std::memory_order_relaxed);
    firstReflection.store (first.firstGain, std::memory_order_relaxed);
    micDistance.store (first.distance, std::memory_order_relaxed);

    buildTail (room, shape.damping, seconds);
}

Room::MicBuild Room::buildPaths (Paths& paths, const Scene& scene, const Source& source, const RoomMicrophone& placed,
                                 float micPolar, float alpha) noexcept
{
    const auto& room = scene.room;
    const auto& mic = placed.position;

    // The microphone is aimed at the cabinet's centre, so a sound arriving from the cabinet's front
    // is nearly on axis: `axis` is the unit vector from the microphone towards it.
    const auto& axis = placed.axis;

    const auto polar = juce::jlimit (0.0f, 1.0f, micPolar);

    const auto patternToward = [&] (const Point3& from)
    {
        const auto dx = from.x - mic.x, dy = from.y - mic.y, dz = from.z - mic.z;
        const auto length = juce::jmax (1.0e-6f, std::sqrt (dx * dx + dy * dy + dz * dz));
        const auto cosine = (dx * axis.x + dy * axis.y + dz * axis.z) / length;
        return (1.0f - polar) + polar * juce::jlimit (-1.0f, 1.0f, cosine);
    };

    // What the way out leaves of the top: the air over the whole path, the source's beam in the
    // direction it left, and the box's shadow for whatever detour the path took round it.
    const auto cornerFor = [&] (float leftX, float leftY, float leftZ, float length, float detour)
    {
        const auto norm = juce::jmax (1.0e-6f, std::sqrt (leftX * leftX + leftY * leftY + leftZ * leftZ));
        const auto cosine = (leftX * source.facingX + leftY * source.facingY + leftZ * source.facingZ) / norm;

        return Physics::seriesCornerHz (20000.0f * std::exp (-length / 55.0f),
                                        Physics::beamCornerHz (source.radiusM, cosine),
                                        Physics::diffractionCornerHz (detour));
    };

    const auto at = source.position;
    const auto sourceLocal = scene.local (at.x, at.y, at.z);
    const auto micLocal = scene.local (mic.x, mic.y, mic.z);

    //----------------------------------------------------------------------
    // The direct sound: the source's radiation toward the microphone, round the box if the box is in
    // the way. Every path falls as one over its own length, the direct sound's and each reflection's
    // alike, against `referenceDistanceM`: a room microphone moved from one metre to three is ten
    // decibels less of the cabinet and its first reflections, while the diffuse tail, which fills
    // the room, stays where it is. A reflection is never nearer than the direct sound, so never louder.
    const auto direct = Physics::pathRoundBox (sourceLocal, micLocal, scene.box);
    {
        // A sound that came round the box arrives from the edge it came round.
        const auto arrives = direct.detour() > 0.0f ? scene.world (direct.arrivesFrom) : at;
        const auto length = juce::jmax (1.0e-3f, direct.length);

        paths.direct.targetDelay = juce::jmax (1.0f, length / Physics::speedOfSound * (float) sampleRate);
        paths.direct.targetGain = (referenceDistanceM / length) * patternToward (arrives);
        paths.direct.targetLp = Dsp::onePoleCoefficient (
            Dsp::clampFrequency (cornerFor (mic.x - at.x, mic.y - at.y, mic.z - at.z, length, direct.detour()), sampleRate),
            sampleRate);
    }

    const auto directDistance = juce::jmax (1.0e-3f, direct.straight);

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

    // What a wall gives back of what reaches it, once and twice: the only orders enumerated.
    const auto kept = 1.0f - alpha;
    int slot = 0;

    // Per axis, the image is reached by reflecting off that axis's walls |2m - p| times.
    // The ones it took an odd number of times have been flipped, and that is what the
    // direction the ray really left the cabinet in looks like.
    const auto consider = [&] (float x, float y, float z, int order, int reflectionsX, int reflectionsY, int reflectionsZ)
    {
        if (slot >= (int) candidates.size())
            return;

        auto& candidate = candidates[(size_t) slot++];

        const auto dx = x - mic.x;
        const auto dy = y - mic.y;
        const auto dz = z - mic.z;
        const auto distance = std::sqrt (dx * dx + dy * dy + dz * dz);

        if (distance <= directDistance || distance > 80.0f)
            return;

        // The direction the ray really left the cabinet in: the vector from the image back to the
        // microphone, folded back along the axes that were reflected an odd number of times.
        const auto leftX = -dx * ((reflectionsX & 1) ? -1.0f : 1.0f);
        const auto leftY = -dy * ((reflectionsY & 1) ? -1.0f : 1.0f);
        const auto leftZ = -dz * ((reflectionsZ & 1) ? -1.0f : 1.0f);

        // The box in the way of either end: the ray leaving the source into it goes round it before
        // it reaches its wall, and one coming back to a microphone with the box between them goes
        // round it again. Each is the straight leg, unfolded, checked against the box where it is.
        const auto away = Physics::pathRoundBox (sourceLocal,
                                                 scene.local (at.x + leftX, at.y + leftY, at.z + leftZ), scene.box);
        const auto back = Physics::pathRoundBox (micLocal, scene.local (x, y, z), scene.box);
        const auto detour = away.detour() + back.detour();
        const auto length = distance + detour;

        // The reflection leaves the cabinet and arrives at the microphone after the whole path,
        // not after the difference from a close one: the close capsule's own delay is a fraction
        // of a millisecond and is already in the direct sound.
        const auto delay = length / Physics::speedOfSound;

        if (delay > 0.12f || delay < 1.0f / (float) sampleRate)
            return;

        // Each reflection loses what the wall and the air take. Beyond the second order the model
        // stops enumerating them and the diffuse tail takes over, so the ones it does enumerate
        // carry a small lift for the ones it does not.
        const auto reflection = order == 1 ? kept : kept * kept;

        // The microphone's pattern is judged against its own aim, from where the sound arrives:
        // the image, or the edge of the box it came round on its way in.
        const auto arrives = back.detour() > 0.0f ? scene.world (back.arrivesFrom) : Point3 { x, y, z };
        const auto gain = (referenceDistanceM / length) * reflection * patternToward (arrives) * 1.2f;

        if (std::abs (gain) < 1.0e-4f)
            return;

        candidate.delaySamples = delay * (float) sampleRate;
        candidate.gain = gain;
        candidate.corner = Physics::seriesCornerHz (cornerFor (leftX, leftY, leftZ, length, detour), wallCornerHz / (float) order);
        candidate.heard = true;
    };

    // The image sources, up to two reflections deep, which is where the ear stops counting them
    // and the diffuse tail takes over.
    //
    // Per axis an image sits at 2mL + (1 - 2p)s, for a source at s in a room L long and p either
    // 0 or 1, and it has been reflected |2m - p| times: (0, 0) is the source itself, (0, 1) and
    // (1, 1) are the two walls once each, (+-1, 0) is both walls. Orders one and two over three
    // axes are 6 + 18 = 24 images, which is the number of early taps.
    const auto image = [] (int m, int p, float length, float place)
    {
        return 2.0f * (float) m * length + (p == 0 ? place : -place);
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

                            consider (image (mx, px, room.width, at.x),
                                      image (my, py, room.depth, at.y),
                                      image (mz, pz, room.height, at.z),
                                      order, reflectionsX, reflectionsY, reflectionsZ);
                        }

    // Each image into its own tap. One that is not heard -- beyond the early window, inside the
    // direct sound, or too quiet -- is faded out at the delay it had, rather than moved.
    auto active = 0;
    auto firstDelay = std::numeric_limits<float>::max();
    auto firstGain = 0.0f;

    for (int i = 0; i < numTaps; ++i)
    {
        auto& tap = paths.taps[(size_t) i];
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
    return { room.positionX, room.positionY, room.sourceHeightM };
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

#pragma once

#include "DelayRead.h"
#include "DspMath.h"
#include "physics/Cabinets.h"
#include "physics/Constants.h"
#include "physics/Diffraction.h"
#include "physics/Microphones.h"
#include "physics/Rooms.h"

#include <array>
#include <atomic>
#include <vector>

/**
    The room, as room microphones hear it.

    The room is listened to from inside the room, by one or two microphones that stand on
    its floor a metre or two from the cabinet, each aimed at the cabinet's centre. They
    hear the cabinet, not the close microphone: the model feeds the room the pressure the
    cabinet radiates, so a room microphone moved across the floor is a different room
    rather than the same signal with a delay on it.

    **The cabinet is two sources, its front and its back.** The front is the cones and the front
    ports, leaving from the middle of the baffle; the back is what leaves through an open back or a
    back port, leaving from the middle of the back panel. Each has its own place, its own facing (the
    back's is the front's turned round) and its own aperture -- a cone's radius for the front, the
    hole's or the ports' for the back -- and each is heard along paths of its own. The box between
    them is an obstacle (`Physics::pathRoundBox`): a sound that has to go round it to reach a
    microphone, or to leave towards a wall, takes the way round its sides or over its top, arrives
    that much later and from the edge it came round, and keeps only what is long against the detour
    (`Physics::diffractionCornerHz`). So behind a cabinet the front is late and dark, and the back,
    when there is one, is early and plain -- an open back's dipole is the geometry, not a delay.

    Each room microphone hears, from each source,

    - its **direct sound**: the source's radiation toward it, with its own delay, the
      microphone's pattern against its aim from the way the sound arrives, and the top the
      source's beam (`Physics::beamCornerHz`), the box's shadow and the air take off it;
    - up to twenty-four **image-source early reflections** inside 120 ms, each with the
      wall's absorption, the extra path length, the source's beam and the box's shadow on the
      way out and on the way in, and the room microphone's polar response on the way in, so a
      cardioid with a wall behind it is not an omnidirectional microphone with a wall behind it;

    and the room then has one shared **diffuse tail**: eight delay lines in a Hadamard
    feedback matrix, their lengths ramped rather than jumped when the size changes, damping
    that takes the top off as the tail decays, and a DC blocker so the feedback cannot walk.
    Its reverberation time is Sabine's, from the room's volume and the absorption the damping
    implies, which is what makes the readout in the panel the truth rather than a label.

    A second room microphone is a pair: it is built whether or not it is in use, and fades in
    and out, so switching between one and two is a fade rather than a rebuild.
*/
class Room
{
public:
    /** What the room is built from: the controls that shape it, where the cabinet stands in
        it and which way it faces, the footprint it stands with, and the room microphones:
        whether there is a second, what pattern they both have, and where each stands on the
        floor as fractions of the usable floor (`Physics::roomMicPosition`). */
    struct Shape
    {
        float size = 0.45f;
        float damping = 0.4f;
        float cabX = 0.5f;
        float cabY = 0.0f;
        float cabAngleDegrees = 0.0f;
        float cabTiltDegrees = 0.0f;
        float cabWidthM = 0.78f;
        float cabDepthM = 0.36f;

        /** How high the cabinet's sound leaves from (`CabinetLayout::soundHeightM`). */
        float cabSourceHeightM = 0.38f;

        /** How tall the cabinet is: the box sounds go round or over. */
        float cabHeightM = 0.76f;

        /** The radius the front beams with: one cone's (`DriverSpec::sd`). */
        float frontRadiusM = 0.12f;

        /** Whether anything leaves through the back -- an open back or a back port -- and if so
            from how high, and the radius it beams with: the hole's, or the back ports' together. */
        bool rearOpen = false;
        float rearHeightM = 0.38f;
        float rearRadiusM = 0.2f;

        /** Whether the second room microphone is in use. Both are always built. */
        bool pair = false;

        /** The pattern's polar value, 0 pressure to 1 figure-of-eight: `Physics::roomMicPolar`. */
        float micPolar = 0.5f;

        std::array<Physics::RoomPoint, 2> micFractions {};
    };

    /** What the room hears, per sample, in the two channels, before the room's send and the
        model's level are applied. The tails are already scaled by the room microphones'
        diffuse sensitivity. */
    struct Output
    {
        float earlyLeft = 0.0f;
        float earlyRight = 0.0f;
        float lateLeft = 0.0f;
        float lateRight = 0.0f;
    };

    /** The room's level against the model's close sound, measured rather than derived.

        The room is fed the cabinet's radiated pressure, which is per metre. Before the room
        microphones existed it was fed the close capsule, seven centimetres from the cone,
        whose gain over the per-metre pressure is about 1 / 0.07 = 14.3. The constant is
        the measured ratio instead, taken at the defaults: a 4x12, one room microphone,
        cardioid, room 35%, room size 0.45, pink noise, after settling. The room's RMS at those
        settings is then the RMS it had before the change, to within a hundredth of a decibel.
        It was 14.25 (23.08 dB); when the speaker gained its breakup modes and the cone became a
        surface, the close sound was brought back to its level and the room, fed the brighter
        speaker, came out a decibel over its own, so it was measured again: 12.70 (22.08 dB).
        When the cabinet gained its interior, its richer breakup and the baffle step on what the
        room is fed -- half the bottom gone, as a cabinet heard from across a room has it -- it came
        out 2.36 dB under, and was measured again: 16.66 (24.43 dB). When the room's paths fell as one
        over their own length (`referenceDistanceM`) and the sound left from the middle of the cones
        rather than a fixed height, it came out 0.2 dB under: 17.06 (24.64 dB). When the cabinet became a
        front and a back with the box between them, each beaming by its radius, the reflections losing
        their top to the absorbers and the tail fed the cabinet's power rather than its sound on its
        axis, it came out 0.55 dB under: 18.17 (25.19 dB). Changing the room's physics,
        or what the speaker radiates, changes this number; re-measure it against the old room, as
        the room-level test does. */
    static constexpr float levelCalibration = 18.17f;

    /** Message thread: sizes the delay lines for `sampleRate`, then clears everything. */
    void prepare (double sampleRate);

    /** Everything back to an empty room, the next build landing rather than ramping. */
    void clear() noexcept;

    /** The tail's and the taps' running state, for a model change; the ring of what the
        cabinet radiated is left alone. */
    void resetState() noexcept;

    /** Rebuilds the reflections, the direct sound and the tail for `shape`. Cheap enough for
        the audio thread, and the one expensive thing the model does when a knob moves. */
    void build (const Shape&) noexcept;

    /** After a rebuild at silence: every gain, delay and filter lands on its target. */
    void snap() noexcept;

    /** One sample of the pressure the cabinet radiated from its front and from its back, already
        faded with the model. The back is ignored unless the shape has one (`Shape::rearOpen`). */
    inline Output process (float front, float rear, const Dsp::Ramps& ramps) noexcept;

    float reverbSeconds() const noexcept { return reverb.load (std::memory_order_relaxed); }

    /** How many early reflections room microphone A hears, and how loud the first is. */
    int reflectionCount() const noexcept { return activeTaps.load (std::memory_order_relaxed); }
    float firstReflectionGain() const noexcept { return firstReflection.load (std::memory_order_relaxed); }

    /** How far room microphone A stands from the cabinet's source, metres. */
    float roomMicrophoneDistance() const noexcept { return micDistance.load (std::memory_order_relaxed); }

    /** The distance the room's paths are heard against, metres: about where room microphone A
        stands at the defaults, where `levelCalibration` was measured. A path this long is heard at
        the cabinet's own level; one twice as long, six decibels under it. */
    static constexpr float referenceDistanceM = 2.0f;

    /** A room microphone's height, metres. The same number `Physics::roomMicHeightM` holds. */
    static constexpr float roomMicHeightM = Physics::roomMicHeightM;

    /** A point in the room, metres from the left wall, the back wall and the floor. */
    struct Point3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    /** Where a room microphone is: its place in the room and the unit vector it is aimed
        along, from the microphone to the cabinet's source. */
    struct RoomMicrophone
    {
        Point3 position;
        Point3 axis;
    };

    /** Where the cabinet's sound leaves from in `room`: over the cabinet's centre, at the middle
        of its cones (`RoomSpec::sourceHeightM`). The picture draws the cabinet's position from the same numbers. */
    static Point3 sourcePosition (const Physics::RoomSpec& room) noexcept;

    /** Where a room microphone stands in `room` (the room with the cabinet placed in it),
        for the fractions of its floor, and which way it is aimed. The model is built from
        this, and the picture draws the microphone at it, so the two cannot disagree. */
    static RoomMicrophone roomMicrophone (const Physics::RoomSpec& room, Physics::RoomPoint fractions) noexcept;

private:
    static constexpr int numTaps = 24;
    static constexpr int numLines = 8;

    struct EarlyTap
    {
        /** Fractional, and ramped: a reflection that moves as the room is resized must
            move continuously, or every resize is a handful of clicks. */
        float delaySamples = 1.0f;
        float targetDelay = 1.0f;
        float gain = 0.0f;
        float targetGain = 0.0f;
        float lpCoefficient = 1.0f;
        float targetLp = 1.0f;
        float lpState = 0.0f;
    };

    struct Line
    {
        std::vector<float> buffer;
        int mask = 0;
        int write = 0;
        float length = 100.0f;
        float targetLength = 100.0f;
        float feedback = 0.9f;
        float targetFeedback = 0.9f;
        float lpCoefficient = 0.5f;
        float targetLp = 0.5f;
        float lpState = 0.0f;
        float dcState = 0.0f;
        float dcInput = 0.0f;
    };

    /** One room microphone's sound from one of the cabinet's sources: the direct sound, then the
        reflections that are built for it. */
    struct Paths
    {
        EarlyTap direct;
        std::array<EarlyTap, numTaps> taps {};
    };

    /** One room microphone: what it hears of the front, and of the back. */
    struct RoomMic
    {
        Paths front, rear;
    };

    /** One of the cabinet's two sources, as the room is built from it. */
    struct Source
    {
        Point3 position;
        float facingX = 0.0f, facingY = 1.0f, facingZ = 0.0f;
        float radiusM = 0.12f;
    };

    /** The room with the cabinet in it, as `buildPaths` reads it: the room, the box in its own
        frame (`Physics::BoxObstacle`) and the frame's place and turn. */
    struct Scene
    {
        Physics::RoomSpec room;
        Physics::BoxObstacle box;
        float centreX = 0.0f, centreY = 0.0f;
        float rightX = 1.0f, rightY = 0.0f, forwardX = 0.0f, forwardY = 1.0f;

        Physics::BoxPoint local (float x, float y, float z) const noexcept;
        Point3 world (const Physics::BoxPoint&) const noexcept;
    };

    /** What `buildMic` reports back for the readouts. */
    struct MicBuild
    {
        int active = 0;
        float firstGain = 0.0f;
        float distance = 0.0f;
    };

    MicBuild buildPaths (Paths&, const Scene&, const Source&, const RoomMicrophone&, float polar, float alpha) noexcept;
    void buildTail (const Physics::RoomSpec&, float damping, float reverbSeconds) noexcept;

    /** One room microphone's sound for one sample: direct and early reflections. */
    inline float readMic (RoomMic&, const Dsp::Ramps&) noexcept;
    inline float readPaths (Paths&, const std::vector<float>& from, const Dsp::Ramps&) noexcept;

    /** Lands a microphone's taps on their targets and clears their filters, for a microphone
        that is coming into use. */
    void startMic (RoomMic&) noexcept;

    double sampleRate = 48000.0;

    /** The loop's DC blocker pole, at about five hertz whatever the rate: low enough to
        leave a bass note's tail alone however many times it goes round. */
    float dcPole = 0.999f;

    /** What the cabinet radiated, for the taps to read behind. */
    std::vector<float> ring, rearRing;
    int ringMask = 0;
    int ringWrite = 0;

    /** Whether the back is heard at all: only when something leaves through it. It changes only
        with what the cabinet is made of, which is a fade to silence and a rebuild. */
    bool rearOpen = false;

    /** How late the tail hears the back against the front, samples (`build`). */
    float tailRearDelay = 1.0f;

    /** What a wall's absorbers leave of a reflection's top, hertz: the tail's own damping corner,
        once per reflection. */
    float wallCornerHz = 11000.0f;

    /** The tail is fed each source's power, not its sound on its axis: a one-pole each at the
        corner its beam narrows from (`build`), and its state. */
    float tailFrontLp = 1.0f, tailRearLp = 1.0f;
    float tailFrontState = 0.0f, tailRearState = 0.0f;

    std::array<RoomMic, 2> mics {};

    /** The second microphone's share: how far it is in use, ramped in and out. The first is
        always in use, so it has no share. `pairActive` says whether the second microphone's
        taps are being read at all, which they are not while it is off. */
    float pairGain = 0.0f;
    float pairGainTarget = 0.0f;
    bool pairActive = false;

    std::array<Line, numLines> lines {};
    std::array<float, numLines> mix {};

    /** How hard the tail is fed: what keeps a long tail from being louder than a short
        one, from the lines' average feedback. */
    float lateGain = 0.0f;
    float lateGainTarget = 0.0f;

    /** The room microphones' diffuse sensitivity, for the tail: a cardioid picks up a diffuse
        field less than an omnidirectional microphone does, and a room microphone's pattern
        is what decides it. */
    float diffuse = 0.577f;

    /** False until the first build, which lands the lines' lengths instead of ramping. */
    bool built = false;

    // For the interface's readouts, so atomics: the room is rebuilt on the audio thread
    // while the page is reading them.
    std::atomic<float> reverb { 0.5f };
    std::atomic<int> activeTaps { 0 };
    std::atomic<float> firstReflection { 0.0f };
    std::atomic<float> micDistance { 1.8f };
};

//==============================================================================
inline float Room::readMic (RoomMic& mic, const Dsp::Ramps& ramps) noexcept
{
    auto sum = readPaths (mic.front, ring, ramps);

    if (rearOpen)
        sum += readPaths (mic.rear, rearRing, ramps);

    return sum;
}

inline float Room::readPaths (Paths& paths, const std::vector<float>& from, const Dsp::Ramps& ramps) noexcept
{
    // Every tap is read, not only the active ones: the count changes as the room is resized,
    // and a tap dropped out of the loop would take its share of the output with it in one
    // sample. An inactive tap has a target gain of zero and fades out.
    const auto tap = [this, &ramps, &from] (EarlyTap& t)
    {
        t.gain += ramps.gain * (t.targetGain - t.gain);
        t.delaySamples += ramps.delay * (t.targetDelay - t.delaySamples);
        t.lpCoefficient += ramps.gain * (t.targetLp - t.lpCoefficient);

        const auto delayed = Dsp::readLinear (from.data(), ringWrite, ringMask, juce::jmax (1.0f, t.delaySamples));

        t.lpState += t.lpCoefficient * (delayed - t.lpState);
        return t.gain * t.lpState;
    };

    auto sum = tap (paths.direct);

    for (auto& t : paths.taps)
        sum += tap (t);

    return sum;
}

inline Room::Output Room::process (float front, float rear, const Dsp::Ramps& ramps) noexcept
{
    constexpr auto norm = 0.35355339f;   // 1 / sqrt 8, after the Hadamard

    lateGain += ramps.drive * (lateGainTarget - lateGain);

    // Written once; every read is behind the write pointer and the tail is fed from the
    // same sample.
    ring[(size_t) (ringWrite & ringMask)] = front;
    rearRing[(size_t) (ringWrite & ringMask)] = rearOpen ? rear : 0.0f;

    // The first room microphone is always in use.
    const auto earlyA = readMic (mics[0], ramps);

    // The second walks in and out as a whole. Its taps are not read while it is off, and when
    // it comes back it starts from its targets with cleared filters, so it does not sweep in
    // from wherever it was left.
    pairGain += ramps.gain * (pairGainTarget - pairGain);

    if (pairGainTarget == 0.0f && pairGain < 1.0e-6f)
        pairGain = 0.0f;

    auto earlyB = 0.0f;

    if (pairGainTarget == 0.0f && pairGain == 0.0f)
    {
        pairActive = false;
    }
    else
    {
        if (! pairActive)
        {
            startMic (mics[1]);
            pairActive = true;
        }

        earlyB = readMic (mics[1], ramps);
    }

    // The tail is the whole room, fed by everything the cabinet puts into it, front and back: the
    // back a little late, as `build` says why.
    tailFrontState += tailFrontLp * (front - tailFrontState);

    if (rearOpen)
        tailRearState += tailRearLp * (Dsp::readLinear (rearRing.data(), ringWrite, ringMask, tailRearDelay) - tailRearState);

    const auto feed = (rearOpen ? tailFrontState + tailRearState : tailFrontState) * lateGain;

    for (int i = 0; i < numLines; ++i)
    {
        auto& line = lines[(size_t) i];

        line.length += 0.002f * (line.targetLength - line.length);
        line.feedback += ramps.gain * (line.targetFeedback - line.feedback);
        line.lpCoefficient += ramps.gain * (line.targetLp - line.lpCoefficient);

        auto value = Dsp::readLinear (line.buffer.data(), line.write, line.mask, line.length);

        line.lpState += line.lpCoefficient * (value - line.lpState);
        value = line.lpState;

        // A leak in the loop: without it, a long tail accumulates whatever DC the filters
        // leave behind until the network is offset rather than silent.
        // y = x - x[n-1] + R.y[n-1].
        const auto blocked = value - line.dcInput + dcPole * line.dcState;
        line.dcInput = value;
        line.dcState = blocked;

        mix[(size_t) i] = blocked * line.feedback;
    }

    // Hadamard, in place: three butterfly stages, energy preserving with the 1/sqrt8 that
    // goes on afterwards.
    for (int step = 1; step < numLines; step <<= 1)
        for (int i = 0; i < numLines; i += step << 1)
            for (int j = 0; j < step; ++j)
            {
                const auto a = mix[(size_t) (i + j)];
                const auto b = mix[(size_t) (i + j + step)];
                mix[(size_t) (i + j)] = a + b;
                mix[(size_t) (i + j + step)] = a - b;
            }

    for (int i = 0; i < numLines; ++i)
    {
        auto& line = lines[(size_t) i];
        line.buffer[(size_t) (line.write & line.mask)] = mix[(size_t) i] * norm + feed * norm;
        line.write = (line.write + 1) & line.mask;
    }

    Output out;
    out.earlyLeft = earlyA;

    // Mono is the first microphone in both channels. A pair is the first in the left and the
    // second in the right, and the change between them is the second's share walking in.
    out.earlyRight = earlyA + pairGain * (earlyB - earlyA);

    out.lateLeft = diffuse * 0.5f * (mix[1] + mix[4]) * norm;
    out.lateRight = diffuse * 0.5f * (mix[2] + mix[6]) * norm;

    ringWrite = (ringWrite + 1) & ringMask;

    return out;
}

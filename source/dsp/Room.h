#pragma once

#include "DelayRead.h"
#include "DspMath.h"
#include "physics/Cabinets.h"
#include "physics/Rooms.h"

#include <array>
#include <atomic>
#include <vector>

/**
    The room, as a second microphone.

    Nobody close-mics a room, so the room is not fed from the close microphone's position:
    it is what a room microphone 1.2 to 2.5 metres out would hear, tied to the size
    control. That is

    - **image-source early reflections** -- up to 24 taps inside 120 ms, each with the
      wall's absorption, the extra path length, and the room microphone's polar response
      at that angle, so a cardioid in a corner is not an omni in a corner; then
    - **a diffuse tail** -- eight delay lines in a Hadamard feedback matrix, their lengths
      ramped rather than jumped when the size changes, damping that takes the top off as
      the tail decays, and a DC blocker so the feedback cannot walk. Its reverberation
      time is Sabine's, from the room's volume and the absorption the damping implies.

    It is fed what the close capsule hears, faded with the model: the room microphone and
    the close one are listening to the same cabinet.
*/
class Room
{
public:
    /** What the room is built from: the controls that shape it, where the cabinet stands
        in it and which way it faces, the footprint it stands with, and the primary close
        capsule's offset on the baffle and its pattern, which the room microphone shares. */
    struct Shape
    {
        float size = 0.45f;
        float damping = 0.4f;
        float cabX = 0.5f;
        float cabY = 0.0f;
        float cabAngleDegrees = 0.0f;
        float cabWidthM = 0.78f;
        float cabDepthM = 0.36f;
        Physics::Point2 micOffset;
        float micPolar = 0.5f;
    };

    struct Output
    {
        float early = 0.0f;
        float lateLeft = 0.0f;
        float lateRight = 0.0f;
    };

    /** Message thread: sizes the delay lines for `sampleRate`, then clears everything. */
    void prepare (double sampleRate);

    /** Everything back to an empty room, the next build landing rather than ramping. */
    void clear() noexcept;

    /** The tail's and the taps' running state, for a model change; the ring of what the
        capsule heard is left alone. */
    void resetState() noexcept;

    /** Rebuilds the reflections and the tail for `shape`. Cheap enough for the audio
        thread, and the one expensive thing the model does when a knob moves. */
    void build (const Shape&) noexcept;

    /** After a rebuild at silence: every gain, delay and filter lands on its target. */
    void snap() noexcept;

    /** One sample of what the capsule heard, already faded with the model. */
    inline Output process (float input, const Dsp::Ramps& ramps) noexcept;

    float reverbSeconds() const noexcept { return reverb.load (std::memory_order_relaxed); }
    int reflectionCount() const noexcept { return activeTaps.load (std::memory_order_relaxed); }
    float firstReflectionGain() const noexcept { return firstReflection.load (std::memory_order_relaxed); }

    /** How far out the room microphone stands for a given size control, metres. The
        picture places it with the same number. */
    static float microphoneDistance (float size) noexcept { return 1.2f + 1.3f * juce::jlimit (0.0f, 1.0f, size); }

    /** How high the cabinet's sound leaves from, metres off the floor: about where the
        middle of a cabinet standing on the floor is. */
    static constexpr float sourceHeightM = 0.38f;

    /** A point in the room, metres from the left wall, the back wall and the floor. */
    struct Point3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    /** Where the cabinet's sound leaves from in `room`: over the cabinet's centre, at
        `sourceHeightM`. The picture draws the cabinet's position from the same numbers. */
    static Point3 sourcePosition (const Physics::RoomSpec& room) noexcept;

    /** Where the room microphone stands for a cabinet placed as `room` says, with its
        close microphone at `micOffset` on the baffle and the room control at `size`. The
        model builds its reflections from this point, and the page draws the microphone
        at it, so the two cannot disagree. */
    static Point3 roomMicrophonePosition (const Physics::RoomSpec& room, Physics::Point2 micOffset,
                                          float size) noexcept;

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

    void buildReflections (const Physics::RoomSpec&, const Shape&, float absorption) noexcept;
    void buildTail (const Physics::RoomSpec&, float damping, float reverbSeconds) noexcept;

    double sampleRate = 48000.0;

    /** The loop's DC blocker pole, at about five hertz whatever the rate: low enough to
        leave a bass note's tail alone however many times it goes round. */
    float dcPole = 0.999f;

    // What the capsule heard, for the early taps to read behind.
    std::vector<float> ring;
    int ringMask = 0;
    int ringWrite = 0;

    std::array<EarlyTap, numTaps> taps {};
    std::array<Line, numLines> lines {};
    std::array<float, numLines> mix {};

    /** How hard the tail is fed: what keeps a long tail from being louder than a short
        one, from the lines' average feedback. */
    float lateGain = 0.0f;
    float lateGainTarget = 0.0f;

    /** False until the first build, which lands the lines' lengths instead of ramping. */
    bool built = false;

    // For the interface's readouts, so atomics: the room is rebuilt on the audio thread
    // while the page is reading them.
    std::atomic<float> reverb { 0.5f };
    std::atomic<int> activeTaps { 0 };
    std::atomic<float> firstReflection { 0.0f };
};

//==============================================================================
inline Room::Output Room::process (float input, const Dsp::Ramps& ramps) noexcept
{
    constexpr auto norm = 0.35355339f;   // 1 / sqrt 8, after the Hadamard

    lateGain += ramps.drive * (lateGainTarget - lateGain);

    // Written once; the early taps read behind the write pointer and the tail is fed from
    // the same sample.
    ring[(size_t) (ringWrite & ringMask)] = input;

    Output out;

    // Every tap is read, not only the active ones: the count changes as the room is
    // resized, and a tap dropped out of the loop would take its share of the output with
    // it in one sample. An inactive tap has a target gain of zero and fades out.
    for (auto& tap : taps)
    {
        tap.gain += ramps.gain * (tap.targetGain - tap.gain);
        tap.delaySamples += ramps.delay * (tap.targetDelay - tap.delaySamples);
        tap.lpCoefficient += ramps.gain * (tap.targetLp - tap.lpCoefficient);

        const auto delayed = Dsp::readLinear (ring.data(), ringWrite, ringMask, juce::jmax (1.0f, tap.delaySamples));

        tap.lpState += tap.lpCoefficient * (delayed - tap.lpState);
        out.early += tap.gain * tap.lpState;
    }

    const auto feed = input * lateGain;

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

    out.lateLeft = 0.5f * (mix[1] + mix[4]) * norm;
    out.lateRight = 0.5f * (mix[2] + mix[6]) * norm;

    ringWrite = (ringWrite + 1) & ringMask;

    return out;
}

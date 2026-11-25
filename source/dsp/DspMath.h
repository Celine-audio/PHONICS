#pragma once

#include <juce_core/juce_core.h>

#include <cmath>

/** The small pieces of arithmetic every part of the model shares, stated once so the
    motor, the walls, the capsule and the room cannot each round them differently. */
namespace Dsp
{
    inline constexpr float pi = juce::MathConstants<float>::pi;
    inline constexpr float twoPi = 2.0f * pi;

    /** A frequency a filter can actually be asked for: above ten hertz, below 0.45 of the
        rate, so a resonant setting can never land a section above Nyquist. */
    inline float clampFrequency (float hz, double rate) noexcept
    {
        return juce::jlimit (10.0f, (float) (rate * 0.45), hz);
    }

    /** The coefficient of a one-pole low-pass, `y += c * (x - y)`, with its corner at `hz`. */
    inline float onePoleCoefficient (float hz, double rate) noexcept
    {
        return 1.0f - std::exp (-twoPi * hz / (float) rate);
    }

    /** The per-sample coefficient that walks a value most of the way to its target in
        `seconds`: the same one-pole, specified by time rather than by corner. */
    inline float rampCoefficient (float seconds, double rate) noexcept
    {
        return 1.0f - std::exp (-1.0f / (seconds * (float) rate));
    }

    /** A delay line's length: a power of two, so a read can mask rather than divide, and
        never under 512. */
    inline int ringSizeFor (int samples) noexcept
    {
        auto result = 1;

        while (result < samples)
            result <<= 1;

        return juce::jmax (512, result);
    }

    /** How fast each kind of number in the sample loop is allowed to move, worked out once
        per block from the rate.

        Gains move in two milliseconds, which is fast enough to follow a knob and slow
        enough not to click; delays in ten, so a moving capsule glides rather than
        pitch-steps; the level makeup in twenty and the drive-like gains in fifteen. A
        model change fades over ten milliseconds each way. */
    struct Ramps
    {
        float gain = 0.0f;
        float delay = 0.0f;
        float level = 0.0f;
        float drive = 0.0f;
        float fadeStep = 0.0f;

        static Ramps forRate (double rate) noexcept
        {
            Ramps r;
            r.gain = rampCoefficient (0.002f, rate);
            r.delay = rampCoefficient (0.010f, rate);
            r.level = rampCoefficient (0.020f, rate);
            r.drive = rampCoefficient (0.015f, rate);
            r.fadeStep = 1.0f / juce::jmax (1.0f, 0.010f * (float) rate);
            return r;
        }
    };
} // namespace Dsp

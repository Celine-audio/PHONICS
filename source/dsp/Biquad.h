#pragma once

namespace Dsp
{
    /**
        A second-order section, in the transposed direct form the whole model uses.

        The designs are RBJ's cookbook, with every frequency clamped below Nyquist
        (`clampFrequency`) so a resonant setting can never ask a section for the impossible.
    */
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        inline float process (float x) noexcept
        {
            const auto y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }

        void reset() noexcept { z1 = z2 = 0.0f; }

        /** Takes another section's shape and leaves this one's state alone.

            Assigning a whole biquad from a freshly built one also assigns its state,
            which is zero -- so a filter whose coefficients are rebuilt while the signal
            is running (the capsule's, every time the distance knob moves) would be reset
            thirty times a second, and a reset filter is a click. */
        void setShape (const Biquad& other) noexcept
        {
            b0 = other.b0;
            b1 = other.b1;
            b2 = other.b2;
            a1 = other.a1;
            a2 = other.a2;
        }

        /** Scales the numerator, which is the section's gain at every frequency. */
        void scale (float gain) noexcept
        {
            b0 *= gain;
            b1 *= gain;
            b2 *= gain;
        }

        /** Magnitude at a frequency, for normalising a whole chain to unity. */
        float magnitudeAt (float hz, double rate) const noexcept;

        static Biquad lowShelf (float hz, float gainDb, float q, double rate) noexcept;
        static Biquad highPass (float hz, float q, double rate) noexcept;
        static Biquad lowPass (float hz, float q, double rate) noexcept;
        static Biquad peak (float hz, float gainDb, float q, double rate) noexcept;
        static Biquad onePoleLowPass (float hz, double rate) noexcept;

        /** Constant peak gain, unity at the centre, for ringing a plate. */
        static Biquad bandPass (float hz, float q, double rate) noexcept;
    };
} // namespace Dsp

#pragma once

#include <array>
#include <cmath>

/**
    Reading a ring buffer between two of its samples.

    Every delay in the model is fractional and every one of them moves -- a capsule being
    dragged, a room being resized -- and a delay that stepped from one whole sample to the
    next would be a click each time it did. So every read is interpolated, at one of two
    qualities:

    - **Four-point Lagrange** for the cones, where the top octave is the point. Linear
      interpolation of a fractional sample is a low-pass whose corner moves with the
      fraction, which would make the capsule's position change the cabinet's top end.
    - **Linear** for the room's taps, the walls and the rear of the cone. A reflection
      arriving through a wall is not a signal anyone listens to the top octave of, and
      twenty-four four-point reads a sample were, measured, more than half of the whole
      model's cost.

    Both take the index of the newest sample and a mask (the ring's size less one, the
    size a power of two), and read `delaySamples` behind it.
*/
namespace Dsp
{
    /** The four Lagrange weights for reading at `fraction` of the way from `s[n]` to `s[n + 1]`.

        `weights(f)[k]` multiplies `s[n - 1 + k]`, so the kernel reaches one sample
        before the pair and two after it. At a fraction of nothing it is exactly
        `{ 0, 1, 0, 0 }`: a read at a whole sample returns that sample untouched. */
    inline constexpr std::array<float, 4> lagrangeWeights (float fraction) noexcept
    {
        const auto f = fraction;

        return { -f * (f - 1.0f) * (f - 2.0f) / 6.0f,
                 (f + 1.0f) * (f - 1.0f) * (f - 2.0f) * 0.5f,
                 -(f + 1.0f) * f * (f - 2.0f) * 0.5f,
                 (f + 1.0f) * f * (f - 1.0f) / 6.0f };
    }

    inline float readLagrange (const float* ring, int newest, int mask, float delaySamples) noexcept
    {
        const auto position = (float) newest - delaySamples;
        const auto base = (int) std::floor (position);
        const auto weights = lagrangeWeights (position - (float) base);

        return weights[0] * ring[(base - 1) & mask]
             + weights[1] * ring[base & mask]
             + weights[2] * ring[(base + 1) & mask]
             + weights[3] * ring[(base + 2) & mask];
    }

    inline float readLinear (const float* ring, int newest, int mask, float delaySamples) noexcept
    {
        const auto position = (float) newest - delaySamples;
        const auto base = (int) std::floor (position);
        const auto fraction = position - (float) base;

        const auto a = ring[base & mask];
        const auto b = ring[(base + 1) & mask];

        return a + fraction * (b - a);
    }
} // namespace Dsp

#pragma once

#include <array>
#include <cmath>

/**
    Reading a ring buffer between two of its samples.

    Every delay in the model is fractional and every one of them moves -- a capsule being
    dragged, a room being resized -- and a delay that stepped from one whole sample to the
    next would be a click each time it did. So every read is interpolated, linearly: the cones'
    zones, the room's taps, the walls and the rear of the cone alike. Linear interpolation of a
    fractional sample is a low-pass whose corner moves with the fraction, which a four-point
    Lagrange read would avoid; the cones used one, until the cone became a surface read eighteen
    times a cone, and twenty-four four-point reads a sample in the room were, measured, more than
    half of the whole model's cost.

    It takes the index of the newest sample and a mask (the ring's size less one, the
    size a power of two), and read `delaySamples` behind it.
*/
namespace Dsp
{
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

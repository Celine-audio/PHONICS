#pragma once

#include <juce_core/juce_core.h>

/** The air, and the amplifier's swing: the three numbers every other file here is scaled by. */

namespace Physics
{
    inline constexpr float speedOfSound = 343.0f;
    inline constexpr float airDensity = 1.2f;

    /** The pressure a volt makes, which is what turns a plugin's -1..1 into a driver's
        excursion. A hundred-watt valve amp into an eight-ohm cabinet swings about
        fourteen volts, so full scale is twelve: loud, but not a rig nobody owns. */
    inline constexpr float voltsAtFullScale = 12.0f;
} // namespace Physics

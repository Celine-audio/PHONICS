#pragma once

#include "Biquad.h"
#include "DelayRead.h"
#include "physics/CabinetLayout.h"
#include "physics/Materials.h"

#include <array>

/**
    The box's walls, ringing.

    The chamber's pressure pushes on the baffle and on the side; each is a plate with its
    own fundamental and its own Q (`MaterialSpec::firstModeHz`, from the material's
    stiffness and density against this cabinet's dimensions), so each radiates a narrow
    band of the note the cone is playing -- an octave or so of the spectrum that is the
    material, not the speaker. On a 4x12 in birch it sits under 300 Hz; in MDF it is
    lower, broader and quieter.

    Two modes per box -- the fundamental of the baffle and of the side -- because a third
    would be a number nobody could hear over the first two.
*/
class CabinetWalls
{
public:
    void reset() noexcept;

    /** The panels' frequencies, Q and level for this material in this box.
        `boxCompliance` is the reference motor's share of the chamber, which is what sets
        how loud a ringing wall is next to the cone bolted to it. */
    void build (const Physics::MaterialSpec&, const Physics::CabinetLayout&,
                float boxCompliance, double sampleRate) noexcept;

    /** How far the capsule is from the baffle, which is how late and how quiet the
        walls arrive. Moves with the distance knob. */
    void setCapsuleDepth (float depthM, double sampleRate) noexcept;

    /** After a rebuild at silence: no ramp from the previous model's numbers. */
    void snap() noexcept;

    /** One sample of the chamber's pressure in; the walls' share of the capsule is added
        to `microphone`, which is returned. Added here rather than returned on its own so
        the product and the sum stay one expression, as they always were. */
    inline float addTo (float microphone, float chamberPressure) noexcept;

private:
    struct Panel
    {
        Dsp::Biquad filter;
        float gain = 0.0f;
        float targetGain = 0.0f;
    };

    std::array<Panel, 2> panels {};
    float panelScale = 1.0f;

    /** The chamber's pressure, held long enough to reach the capsule. Fixed and a power
        of two: the model allocates nothing once it is prepared, and a panel two
        centimetres from a cone and one half a metre away are the same code path. */
    static constexpr int ringSize = 512;
    static constexpr int ringMask = ringSize - 1;
    std::array<float, ringSize> ring {};
    int write = 0;

    float capsuleDepth = 0.05f;
    float delaySamples = 4.0f;
};

//==============================================================================
inline float CabinetWalls::addTo (float microphone, float chamberPressure) noexcept
{
    ring[(size_t) (write & ringMask)] = chamberPressure;

    const auto walls = Dsp::readLinear (ring.data(), write, ringMask, delaySamples);

    write = (write + 1) & ringMask;

    auto wallPressure = 0.0f;

    for (auto& panel : panels)
        wallPressure += panel.filter.process (walls) * panel.gain;

    return microphone + wallPressure * (panelScale / juce::jmax (0.005f, capsuleDepth));
}

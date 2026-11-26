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
    /** How loud the walls are at the capsule per unit of their pressure: one over their distance,
        as every path in the model is, softened by the size of the board -- a baffle is a surface
        the size of the cabinet's front, and a capsule two centimetres off one cone hears the
        wood around it from tens of centimetres away. The panels' level (`build`) is their ratio
        to the cone at the same distance; this is the distance. */
    void setHeardGain (float gain) noexcept { heardGain = juce::jmax (0.0f, gain); }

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


    float heardGain = 3.0f;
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

    // Subtracted: the chamber's pressure rises as the cone moves in, and a wall pushed out by it
    // radiates the opposite of the cone's front -- below its mode, where it moves with the
    // pressure, it takes from the cone; above, where its mass turns it round, it adds. The cone
    // is written with the input's polarity (`Motor::step`), so the wall's sign is the chamber's
    // turned over.
    return microphone - wallPressure * (panelScale * heardGain);
}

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

    Three modes per box -- the baffle's fundamental, its second bending mode (2,1 / 1,2), and the
    side's fundamental -- because a real wooden baffle rings as a low-mid cluster rather than one
    isolated note.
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
        walls arrive. Moves with the distance knob, and is walked to by `addTo`, as every other
        delay in the model is: a delay line read at a stepped position is a click. */
    void setCapsuleDepth (float depthM, double sampleRate) noexcept;

    /** After a rebuild at silence: no ramp from the previous model's numbers. */
    void snap() noexcept;

    /** How loud the walls are at the capsule per unit of their pressure: one over their distance,
        as every path in the model is, softened by the size of the board -- a baffle is a surface
        the size of the cabinet's front, and a capsule two centimetres off one cone hears the
        wood around it from tens of centimetres away. The panels' level (`build`) is their ratio
        to the cone at the same distance; this is the distance. */
    void setHeardGain (float gain) noexcept { targetHeardGain = juce::jmax (0.0f, gain); }

    /** One sample of the pressure on the baffle and on a side wall in (`Enclosure`); the walls'
        share of the capsule is added to `microphone`, which is returned. `ramp` walks the delay
        and the heard gain towards what was last set (`Dsp::Ramps`). */
    inline float addTo (float microphone, float bafflePressure, float sidePressure, float delayRamp, float gainRamp) noexcept;

private:
    struct Panel
    {
        Dsp::Biquad filter;
        float gain = 0.0f;
        float targetGain = 0.0f;
    };

    std::array<Panel, 3> panels {};
    float panelScale = 1.0f;

    /** The chamber's pressure, held long enough to reach the capsule. Fixed and a power
        of two: the model allocates nothing once it is prepared, and a panel two
        centimetres from a cone and one half a metre away are the same code path. */
    static constexpr int ringSize = 512;
    static constexpr int ringMask = ringSize - 1;
    std::array<float, ringSize> baffleRing {}, sideRing {};
    int write = 0;


    float heardGain = 3.0f, targetHeardGain = 3.0f;
    float delaySamples = 4.0f, targetDelay = 4.0f;
};

//==============================================================================
inline float CabinetWalls::addTo (float microphone, float bafflePressure, float sidePressure, float delayRamp, float gainRamp) noexcept
{
    delaySamples += delayRamp * (targetDelay - delaySamples);
    heardGain += gainRamp * (targetHeardGain - heardGain);

    baffleRing[(size_t) (write & ringMask)] = bafflePressure;
    sideRing[(size_t) (write & ringMask)] = sidePressure;

    const auto onBaffle = Dsp::readLinear (baffleRing.data(), write, ringMask, delaySamples);
    const auto onSide = Dsp::readLinear (sideRing.data(), write, ringMask, delaySamples);

    write = (write + 1) & ringMask;

    // Each wall moved by the air against it: the baffle (fundamental and second bending mode) by
    // the box's spring and its standing waves along the depth, a side by the spring and those
    // across the width.
    for (auto& panel : panels)
        panel.gain += gainRamp * (panel.targetGain - panel.gain);

    auto wallPressure = panels[0].filter.process (onBaffle) * panels[0].gain;
    wallPressure += panels[1].filter.process (onBaffle) * panels[1].gain;
    wallPressure += panels[2].filter.process (onSide) * panels[2].gain;

    // Subtracted: the chamber's pressure rises as the cone moves in, and a wall pushed out by it
    // radiates the opposite of the cone's front -- below its mode, where it moves with the
    // pressure, it takes from the cone; above, where its mass turns it round, it adds. The cone
    // is written with the input's polarity (`Motor::step`), so the wall's sign is the chamber's
    // turned over.
    return microphone - wallPressure * (panelScale * heardGain);
}

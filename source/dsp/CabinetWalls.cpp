#include "CabinetWalls.h"

#include "DspMath.h"

#include <algorithm>

void CabinetWalls::reset() noexcept
{
    for (auto& panel : panels)
    {
        panel.filter.reset();
        panel.gain = 0.0f;
    }

    baffleRing.fill (0.0f);
    sideRing.fill (0.0f);
    write = 0;
}

void CabinetWalls::snap() noexcept
{
    for (auto& panel : panels)
        panel.gain = panel.targetGain;

    delaySamples = targetDelay;
    heardGain = targetHeardGain;
}

void CabinetWalls::setCapsuleDepth (float depthM, double sampleRate) noexcept
{
    targetDelay = juce::jlimit (1.0f, (float) ringSize - 3.0f,
                                 depthM / Physics::speedOfSound * (float) sampleRate);
}

void CabinetWalls::build (const Physics::MaterialSpec& material, const Physics::CabinetLayout& layout,
                          float boxCompliance, double sampleRate) noexcept
{
    // Two plates: the baffle, which is the big face, and the side, which is deeper and
    // therefore higher. Both from the same material and the same cabinet, so a 8x10 made
    // of birch rings at a different frequency from a 1x12 made of it.
    const auto baffleHz = material.firstModeHz (layout.widthM, layout.heightM);
    const auto sideHz = material.firstModeHz (layout.depthM, layout.heightM) * 1.15f;

    // A panel is not a tuning fork: a cabinet's wall has its fundamental and a skirt of
    // half an octave either side, and it is that skirt that reads as a material rather
    // than as a whistle. So the Q is the loss factor's, capped well short of narrow.
    const auto q = juce::jlimit (1.5f, 5.0f, 0.12f / juce::jmax (0.005f, material.lossFactor));

    // What a plate driven by a pressure does, as its acceleration -- which is what radiates.
    // Below its first mode it is stiffness controlled: it moves with the pressure, and its
    // acceleration rises with the square of frequency, as the cone's does. At the mode it rings,
    // by its Q. Above it, it is mass controlled, and its acceleration follows the pressure. That
    // is a resonant second-order high-pass. It used to be a band-pass, which falls only 6 dB an
    // octave below the mode: against a cone falling twelve, the walls of a box rose to twenty or
    // forty decibels over the cone in the bottom octave -- loudest at a vented box's tuning, where
    // the cone barely moves and the chamber's pressure is greatest -- and were most of what a
    // close microphone heard down there.
    panels[0].filter.setShape (Dsp::Biquad::highPass (baffleHz, q, sampleRate));
    panels[1].filter.setShape (Dsp::Biquad::highPass (sideHz, q * 0.8f, sampleRate));

    const auto gain = std::pow (10.0f, material.gainDb / 20.0f);
    panels[0].targetGain = gain;
    panels[1].targetGain = gain * 0.6f;

    // How loud a ringing wall is, without a magic number.
    //
    // Both paths come from the same cone, so their ratio is one line of algebra. The
    // chamber's pressure for a displacement x is Sd.x/C, and the cone's own pressure is
    // Sd.x.w^2.rho/2pi -- so at the panel's frequency the wall is
    //
    //     ratio = C . w^2 . rho / 2pi . scale / gain
    //
    // of the direct sound, whatever the cabinet or the material. Seven decibels down is
    // what a baffle does next to the cone bolted to it: audible as a colour on the note
    // and as the difference between a birch box and an MDF one, never as a second source.
    const auto w0 = Dsp::twoPi * baffleHz;
    const auto ratio = std::pow (10.0f, -7.0f / 20.0f);

    // The high-pass peaks at its Q at the mode, where a band-pass peaked at one, so the scale is
    // divided by it to keep the ring at those seven decibels; below the mode the wall then sits at
    // a constant -7 dB less the Q under the cone, moving with it.
    panelScale = ratio * boxCompliance * w0 * w0 * Physics::airDensity
               / (Dsp::twoPi * juce::jmax (0.05f, panels[0].targetGain) * q);
}

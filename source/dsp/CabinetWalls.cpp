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
    // Two plates: the baffle (the big face) and the side (deeper, therefore higher).
    //
    // A real baffle is not an uncut slab: speaker cutouts remove wood area while steel speaker
    // frames add mass, and multi-speaker cabinets (4+ drivers) carry a centre soundpost or cleat
    // that stiffens the span. That shifts the baffle's effective fundamental slightly up on braced
    // multi-driver boxes and adds a second bending mode ((2,1)/(1,2) plate mode, ~2.1x higher).
    const auto uncutBaffleHz = material.firstModeHz (layout.widthM, layout.heightM);
    const auto bracingFactor = layout.count >= 4 ? 1.18f : (layout.count >= 2 ? 1.06f : 1.0f);
    const auto baffleHz = Dsp::clampFrequency (uncutBaffleHz * bracingFactor, sampleRate);
    const auto baffleSecondHz = Dsp::clampFrequency (baffleHz * 2.1f, sampleRate);
    const auto sideHz = Dsp::clampFrequency (material.firstModeHz (layout.depthM, layout.heightM) * 1.15f, sampleRate);

    // A panel is not a tuning fork: a cabinet's wall has its fundamental and a skirt of
    // half an octave either side, and it is that skirt that reads as a material rather
    // than as a whistle. So the Q is the loss factor's, capped well short of narrow.
    const auto q = juce::jlimit (1.5f, 5.0f, 0.12f / juce::jmax (0.005f, material.lossFactor));

    // What a plate driven by a pressure does, as its acceleration -- which is what radiates.
    // Below its first mode it is stiffness controlled: it moves with the pressure, and its
    // acceleration rises with the square of frequency, as the cone's does. At the mode it rings,
    // by its Q. Above it, it is mass controlled, and its acceleration follows the pressure. That
    // is a resonant second-order high-pass.
    panels[0].filter.setShape (Dsp::Biquad::highPass (baffleHz, q, sampleRate));
    panels[1].filter.setShape (Dsp::Biquad::highPass (baffleSecondHz, q * 0.7f, sampleRate));
    panels[2].filter.setShape (Dsp::Biquad::highPass (sideHz, q * 0.8f, sampleRate));

    const auto gain = std::pow (10.0f, material.gainDb / 20.0f);
    panels[0].targetGain = gain;
    panels[1].targetGain = gain * 0.50f;
    panels[2].targetGain = gain * 0.60f;

    // How loud a ringing wall is, calibrated against the reference 18 mm birch panel.
    //
    // Both paths come from the same cone, so their ratio is one line of algebra. The
    // chamber's pressure for a displacement x is Sd.x/C, and the cone's own pressure is
    // Sd.x.w^2.rho/2pi -- so at the panel's frequency the wall is
    //
    //     ratio = C . w^2 . rho / 2pi . scale / refGain
    //
    // of the direct sound. Referencing `materials[0].gainDb` (18 mm birch) rather than the
    // active material's own gain keeps material.gainDb effective: MDF (-9.5 dB) is genuinely
    // quieter than birch (-5.0 dB), and solid pine (-3.0 dB) is livelier.
    const auto w0 = Dsp::twoPi * baffleHz;
    const auto ratio = std::pow (10.0f, -7.0f / 20.0f);
    const auto refGain = std::pow (10.0f, Physics::materials[0].gainDb / 20.0f);

    // The high-pass peaks at its Q at the mode, where a band-pass peaked at one, so the scale is
    // divided by it to keep the reference birch ring at those seven decibels.
    panelScale = ratio * boxCompliance * w0 * w0 * Physics::airDensity
               / (Dsp::twoPi * juce::jmax (0.05f, refGain) * q);
}

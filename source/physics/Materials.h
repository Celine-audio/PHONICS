#pragma once

#include "Constants.h"

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

namespace Physics
{
    //==============================================================================
    /** What a cabinet's panels are made of, as the numbers a panel's resonance needs.

        A cabinet is not a rigid box. The cone pressurises the air inside it, that pressure
        pushes on the walls, and the walls push back -- in, and back out, at whatever
        frequency they happen to ring at. That is the difference between birch ply and MDF
        that everybody claims to hear, and it is not a colour: it is a plate's bending
        stiffness against its mass, with a loss factor for how fast the ring dies away.

        `firstModeHz` is the textbook clamped-plate fundamental, E and rho from the
        material, and the plate's dimensions from the cabinet -- so a 4x12 and a 1x12 made
        of the same ply ring at different frequencies, which is exactly what they do. */
    struct MaterialSpec
    {
        const char* name = "";

        float youngsGPa = 10.0f;
        float density = 680.0f;     // kg/m^3
        float lossFactor = 0.02f;   // eta: the ring's decay, 1/Q
        float gainDb = -6.0f;       // how loudly the panel re-radiates what drives it
        float thicknessM = 0.018f;

        float firstModeHz (float a, float b) const noexcept
        {
            const auto e = youngsGPa * 1.0e9f;
            const auto h = juce::jmax (0.004f, thicknessM);
            const auto bending = e * h * h * h / (12.0f * (1.0f - 0.3f * 0.3f));
            const auto speed = std::sqrt (bending / (juce::jmax (100.0f, density) * h));
            const auto aa = juce::jmax (0.15f, a);
            const auto bb = juce::jmax (0.15f, b);

            // Glued all round rather than simply supported, which is about 1.6 times
            // stiffer than the textbook case and is what a cabinet's baffle actually is.
            return 1.6f * (juce::MathConstants<float>::pi * 0.5f) * speed
                   * (1.0f / (aa * aa) + 1.0f / (bb * bb));
        }
    };

    // The panels. E and density are typical published figures for each board (the wood
    // handbooks' ranges for birch, spruce and poplar plywood, MDF and pine), the thickness is the
    // board's own, and the loss factor and re-radiation are ESTIMATES. A thinner panel of the same
    // wood rings lower -- its bending stiffness goes as the cube of its thickness -- and louder,
    // which is why the 12 mm birch of a hand-wired AC30 is a different box from an 18 mm 4x12.
    // New boards go at the end, so a session's material index keeps its meaning.
    inline constexpr std::array<MaterialSpec, 7> materials
    {{
        { "Birch ply, 18 mm", 10.0f, 680.0f, 0.020f, -5.0f },
        { "MDF, 18 mm", 4.0f, 750.0f, 0.032f, -9.5f },
        { "Spruce ply, 18 mm", 8.0f, 480.0f, 0.025f, -6.0f },
        { "Solid pine, 18 mm", 9.0f, 500.0f, 0.045f, -3.0f },

        // Vox's hand-wired AC30 and Zilla's Small Vintage: 12 mm birch.
        { "Birch ply, 12 mm", 10.0f, 680.0f, 0.020f, -4.0f, 0.012f },

        // Fender's '65 reissues: 5/8 inch birch ply.
        { "Birch ply, 15 mm", 10.0f, 680.0f, 0.020f, -4.5f, 0.015f },

        // Ampeg's Classic Series: 15 mm poplar ply (Ampeg's comparison chart). Lighter and less
        // stiff than birch.
        { "Poplar ply, 15 mm", 7.0f, 460.0f, 0.024f, -5.0f, 0.015f }
    }};

    inline constexpr int numMaterials = (int) materials.size();
} // namespace Physics

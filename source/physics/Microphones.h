#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

namespace Physics
{
    //==============================================================================
    /** The nine body shapes the interface knows how to draw.

        A microphone is a silhouette before it is a polar plot: the thing a player
        recognises across a room is the outline. Which one each entry wears lives in
        `MicSpec::outline`, so the drawing comes out of the same table the sound does --
        change a capsule's body radius and the outline it is drawn with moves with it. */
    enum class MicOutline
    {
        grille,         // a stubby dynamic: a barrel that narrows into a screw-on head
        ribbon,         // a slim rectangle on a yoke: the ribbon motor's long body
        pill,           // a fat side-address cylinder, rounded at both ends
        taper,          // a condenser whose body narrows towards the capsule
        flat,           // a wide, shallow side-address slab
        bezel,          // a flat head on a slimmer body, with a raised cage
        bottle,         // a long neck widening into a rounded body: the valve classic
        yoke,           // a rectangular grille on a slim body, held in a fork
        chunky          // short and wide, with a stubby cylindrical head
    };

    /** The sensitivity of any polar pattern to a diffuse field, for a polar value in 0..1.
        The root of the mean square of p(theta) over the sphere, for
        p = (1 - polar) + polar cos(theta). Shared by the close microphones and the room's. */
    inline float diffuseSensitivityOf (float polar) noexcept
    {
        const auto g = juce::jlimit (0.0f, 1.0f, polar);
        return std::sqrt ((1.0f - g) * (1.0f - g) + g * g / 3.0f);
    }

    //==============================================================================
    /** A microphone, as its capsule is built rather than as its brochure plots it.

        `polar` runs 0 (pressure -- omnidirectional) to 1 (pure pressure gradient --
        figure-of-eight), with a cardioid at 0.5. That single number is both the polar
        pattern and, through `proximity`, the low-frequency lift up close: they are the
        same mechanism, so they are the same parameter.

        `capsuleRadius` and `bodyRadius` are the two obstacles sound diffracts around.
        The capsule's is small; the body's is what puts a ripple in the top octaves and
        is why a large-diaphragm condenser sounds smooth next to a small dynamic.

        **The names are families, not badges.** A menu of trademarks is a menu that
        cannot be shipped, so each entry is called what it is -- Dynamic 1, Condenser 2 --
        and carries the microphone it was drawn from in `inspiredBy`. The numbers below
        are still that microphone's published geometry, which is what keeps the caption
        honest rather than decorative. */
    struct MicSpec
    {
        const char* name = "";
        const char* kind = "";

        /** The microphone this capsule's numbers were taken from, for the caption. */
        const char* inspiredBy = "";

        /** Which body shape the interface draws for it. */
        MicOutline outline = MicOutline::grille;

        float polar = 0.5f;

        /** How strongly this capsule's gradient port produces proximity lift. A
            pressure-gradient capsule at 2 cm is bass-heavy; the amount it is bass-heavy
            by is a property of the acoustic network behind the diaphragm rather than of
            the polar pattern alone, which is why it is here separately. */
        float proximity = 1.0f;
        float proximityCornerHz = 180.0f;

        float capsuleRadiusM = 0.012f;
        float bodyRadiusM = 0.017f;

        /** The diaphragm's own resonance and how sharp it is. Every one of these
            microphones has a lift somewhere between five and twelve kilohertz, and it is
            the biggest single difference between them. */
        float resonanceHz = 6000.0f;
        float resonanceQ = 2.6f;
        float resonanceDb = 4.0f;

        /** The acoustic mass of the diaphragm and its ports: a second-order high-pass.
            The bottom of an SM57, the bottom of a ribbon, the bottom of a condenser. */
        float lowCutHz = 90.0f;
        float lowCutQ = 0.7f;

        /** The top of the capsule: a second-order low-pass, Q and all. A ribbon has
            stopped by seven kilohertz; a modern condenser has not started. */
        float highCutHz = 11000.0f;
        float highCutQ = 0.65f;

        /** How much of the body's edge diffraction reaches the capsule, 0 to 1. */
        float diffraction = 0.18f;

        /** The pattern's sensitivity to sound arriving from everywhere at once,
            relative to on-axis. Used to sit the room's diffuse field correctly behind
            the direct sound -- a cardioid is about five decibels down in a diffuse
            field, and a microphone that ignores that makes its room too loud. */
        float diffuseSensitivity() const noexcept { return diffuseSensitivityOf (polar); }
    };

    //==============================================================================
    // The microphones.
    //
    // Polar patterns, capsule sizes and the three features each one is bought for. The
    // numbers below are the published geometry and the published shape of each
    // microphone's response; the code turns them into a capsule rather than drawing
    // them as a curve. The name is a family and the caption says what it was drawn
    // from, which is the only way a menu of six can be both legible and shippable.

    inline constexpr std::array<MicSpec, 9> mics
    {{
        // The one on every guitar cab. Small dynamic, cardioid, a hard presence lift
        // around six kilohertz and nothing below about ninety hertz.
        { "Dynamic 1", "Dynamic", "SM57", MicOutline::grille,
          0.5f, 1.00f, 190.0f, 0.011f, 0.016f,
          6000.0f, 3.0f, 4.5f, 95.0f, 0.7f, 11000.0f, 0.65f, 0.18f },

        // Ribbon, hypercardioid, and the strongest proximity effect here by a distance.
        // It has also stopped by six kilohertz, which is the whole reason to use one.
        { "Ribbon 1", "Ribbon", "M160", MicOutline::ribbon,
          0.65f, 1.70f, 170.0f, 0.010f, 0.014f,
          4500.0f, 1.8f, 2.5f, 38.0f, 1.1f, 7000.0f, 0.8f, 0.14f },

        // Large-diaphragm condenser: flat, quiet, and a lift high enough to read as air
        // rather than as presence. The smooth one.
        { "Condenser 1", "Condenser", "NT1", MicOutline::pill,
          0.5f, 0.45f, 150.0f, 0.0127f, 0.019f,
          11000.0f, 2.2f, 3.0f, 20.0f, 0.7f, 19000.0f, 0.6f, 0.22f },

        // The TLM's capsule is flatter still and its lift is lower, which reads as
        // body on a close cabinet rather than as sizzle.
        { "Condenser 2", "Condenser", "TLM-102", MicOutline::taper,
          0.5f, 0.48f, 155.0f, 0.0127f, 0.018f,
          9000.0f, 2.4f, 2.5f, 22.0f, 0.7f, 20000.0f, 0.6f, 0.20f },

        // Supercardioid dynamic, side-address in real life, with the steepest
        // presence rise of the dynamics.
        { "Dynamic 2", "Dynamic", "e609", MicOutline::flat,
          0.7f, 1.25f, 165.0f, 0.010f, 0.015f,
          5500.0f, 3.4f, 6.0f, 60.0f, 0.8f, 14000.0f, 0.7f, 0.16f },

        // Large-diaphragm condenser with the most extended top and the least colour
        // anywhere else.
        { "Condenser 3", "Condenser", "C414", MicOutline::bezel,
          0.5f, 0.40f, 145.0f, 0.0127f, 0.017f,
          9500.0f, 2.8f, 3.0f, 20.0f, 0.7f, 20000.0f, 0.6f, 0.20f },

        // The valve classic's transformer-coupled cousin: a big capsule, a fat body and
        // a low end that reaches further than anything else here.
        { "Condenser 4", "Condenser", "U47", MicOutline::bottle,
          0.5f, 1.10f, 150.0f, 0.0165f, 0.023f,
          8000.0f, 1.8f, 4.0f, 18.0f, 0.7f, 15000.0f, 0.6f, 0.24f },

        // The same body with a solid-state head amplifier: flatter, tighter, still large.
        { "Condenser 5", "Condenser", "FET 47", MicOutline::chunky,
          0.5f, 0.90f, 160.0f, 0.0165f, 0.023f,
          7000.0f, 2.0f, 3.0f, 22.0f, 0.7f, 16000.0f, 0.6f, 0.24f },

        // The studio workhorse: a lighter capsule, a flatter lift, a very extended top.
        { "Condenser 6", "Condenser", "U87", MicOutline::yoke,
          0.5f, 0.55f, 150.0f, 0.0120f, 0.020f,
          10000.0f, 2.2f, 3.5f, 20.0f, 0.7f, 18000.0f, 0.6f, 0.21f }
    }};

    /** The short names, for a menu. The full "what it was drawn from" line is in
        `MicSpec::inspiredBy`, and the interface shows both. */
    inline constexpr std::array<const char*, 9> micNames { "Dynamic 1", "Ribbon 1", "Condenser 1",
                                                           "Condenser 2", "Dynamic 2", "Condenser 3",
                                                           "Condenser 4", "Condenser 5", "Condenser 6" };

    inline constexpr int numMics = (int) mics.size();

    // The menu array is what a host shows and what the panel offers, so a table that
    // grew without it growing with it would leave a microphone nobody could select.
    static_assert ((int) micNames.size() == numMics, "one label per microphone");
} // namespace Physics

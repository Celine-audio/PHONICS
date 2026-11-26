#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

namespace Physics
{
    //==============================================================================
    /** The body shapes the interface knows a microphone by, one per microphone.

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
        chunky,         // short and wide, with a stubby cylindrical head
        longRibbon,     // a long slim tube with a long slotted head: the offset ribbon
        ballHead,       // a long handheld body under a big round grille: the large dynamic
        sideSlab        // a flat body with a rounded front, hung by its cable: the side-address dynamic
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

        /** How strongly this capsule's gradient port produced proximity lift, and where, when
            the proximity effect was a shelf set by the distance control. It is not read any
            more: the lift is the gradient part's near field, taken from each arc of the cone at
            its own distance and angle (`PhysicalCabinet::rebuildMicGeometry`), and its size
            follows from `polar` and the geometry. Kept so the table's columns keep their
            places. */
        float proximity = 1.0f;
        float proximityCornerHz = 180.0f;

        /** The diaphragm and the body: what the sound diffracts round, and -- halfway between
            the two -- the opening that cancels itself when the capsule is heard off its axis,
            which is how an angled microphone loses its top. */
        float capsuleRadiusM = 0.012f;
        float bodyRadiusM = 0.017f;

        /** The diaphragm's own resonance and how sharp it is. Nearly every one of these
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
    // code turns them into a capsule rather than drawing them as a curve. The name is a
    // family and the caption says what it was drawn from, which is the only way a menu of
    // ten can be both legible and shippable.
    //
    // Where the numbers come from. A microphone's maker publishes its pattern, its range,
    // its body's size and a response curve; it never publishes a diaphragm's Q or how much
    // of the body's diffraction reaches the capsule. So, per entry:
    //
    //   PUBLISHED  -- the pattern, the frequency range and the body's diameter, from the
    //                 maker's page as read on 2026-11-25.
    //   CURVE      -- the lift and the low and high corners, read off the maker's published
    //                 response curve: where it rises, by how much, and where it falls away.
    //   ESTIMATE   -- the lift's Q, the proximity strength and the diffraction share, chosen
    //                 so that the capsule's response matches the curve.
    //
    // A polar value is the pattern's own: a cardioid is 0.5, and a pattern whose maker gives
    // its rear null puts the value where that null falls -- p = (1 - g) + g cos(theta) is zero
    // at cos(theta) = -(1 - g) / g. Pages: shure.com (SM57), beyerdynamic.com (M 160),
    // rode.com (NT1), neumann.com (TLM 102, U 87 Ai, U 47 fet), sennheiser.com (e 609),
    // akg.com (C414), royerlabs.com (R-121).

    inline constexpr std::array<MicSpec, 12> mics
    {{
        // The one on every guitar cab. PUBLISHED: dynamic, cardioid, 40 Hz-15 kHz. CURVE: the
        // presence lift centred near six kilohertz, a bass roll-off from about 100 Hz at
        // distance (the 40 Hz bottom of the range is the proximity effect's), and a fall past
        // 12 kHz.
        { "Dynamic 1", "Dynamic", "SM57", MicOutline::grille,
          0.5f, 1.00f, 190.0f, 0.011f, 0.016f,
          6000.0f, 3.0f, 4.5f, 95.0f, 0.7f, 11000.0f, 0.65f, 0.18f },

        // Ribbon, hypercardioid, and the strongest proximity effect of the gradient mics.
        // PUBLISHED: 40 Hz-18 kHz, and 25 dB of rejection at 110 degrees, which is where its
        // null is -- a polar value of 0.745. CURVE: a soft top that is falling by ten kilohertz
        // rather than gone, which is why it is darker than a dynamic and not dull.
        { "Ribbon 1", "Ribbon", "M160", MicOutline::ribbon,
          0.745f, 1.70f, 170.0f, 0.010f, 0.014f,
          4500.0f, 1.8f, 2.5f, 38.0f, 1.1f, 10000.0f, 0.6f, 0.14f },

        // Large-diaphragm condenser: flat, quiet, and a lift high enough to read as air
        // rather than as presence. The smooth one. PUBLISHED: cardioid, a one-inch capsule
        // (the 12.7 mm radius), 20 Hz-20 kHz.
        { "Condenser 1", "Condenser", "NT1", MicOutline::pill,
          0.5f, 0.45f, 150.0f, 0.0127f, 0.019f,
          11000.0f, 2.2f, 3.0f, 20.0f, 0.7f, 19000.0f, 0.6f, 0.22f },

        // PUBLISHED: cardioid, 20 Hz-20 kHz, a body 52 mm across. CURVE: flat, with a gentle
        // lift of a couple of decibels round ten kilohertz.
        { "Condenser 2", "Condenser", "TLM-102", MicOutline::taper,
          0.5f, 0.48f, 155.0f, 0.0127f, 0.026f,
          10000.0f, 2.4f, 2.5f, 22.0f, 0.7f, 20000.0f, 0.6f, 0.20f },

        // Supercardioid dynamic, side-address in real life, with the steepest presence rise of
        // the dynamics. PUBLISHED: supercardioid, whose null is at 126 degrees -- a polar value
        // of 0.63.
        { "Dynamic 2", "Dynamic", "e609", MicOutline::flat,
          0.63f, 1.25f, 165.0f, 0.010f, 0.015f,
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
        // PUBLISHED: cardioid (of three patterns, the one used on a cabinet), 20 Hz-20 kHz, a
        // body 56 mm across.
        { "Condenser 6", "Condenser", "U87", MicOutline::yoke,
          0.5f, 0.55f, 150.0f, 0.0120f, 0.028f,
          10000.0f, 2.2f, 3.5f, 20.0f, 0.7f, 18000.0f, 0.6f, 0.21f },

        // The other ribbon on guitar cabinets, and the one paired with the SM57 more than
        // any other: a true figure-of-eight, so the strongest proximity lift of the lot up
        // close, a low end that goes on down, no presence peak at all -- the smallest
        // diaphragm lift here, low and broad -- and a top that rolls away gently above ten
        // kilohertz rather than stopping. PUBLISHED: figure-of-eight, 30 Hz-15 kHz within
        // 3 dB, so its top is down by no more than that at fifteen. Added last, so every saved
        // session's microphone indices still mean what they meant.
        { "Ribbon 2", "Ribbon", "R-121", MicOutline::longRibbon,
          1.0f, 1.55f, 150.0f, 0.012f, 0.0125f,
          3200.0f, 0.9f, 1.0f, 30.0f, 0.9f, 15000.0f, 0.55f, 0.12f },

        // The big dynamic: a deep, even low end and a top that keeps going. PUBLISHED
        // (beyerdynamic.com, the M 88 datasheet): dynamic, hypercardioid -- its null at 110
        // degrees, a polar value of 0.75 -- 30 Hz-20 kHz, the curve within about 2.5 dB.
        // CURVE: a broad, gentle presence lift round five kilohertz. ESTIMATE: the body's size
        // (Beyerdynamic publishes 320 g, not the diameter) and the proximity strength.
        { "Dynamic 3", "Dynamic", "M88", MicOutline::ballHead,
          0.75f, 1.30f, 175.0f, 0.012f, 0.023f,
          5000.0f, 1.6f, 2.5f, 30.0f, 0.7f, 18000.0f, 0.6f, 0.18f },

        // The flat one hung over the grille cloth. PUBLISHED (sennheiser.com, the e 906's
        // specification): dynamic, supercardioid -- its null at 126 degrees, 0.63 -- 40 Hz-18 kHz,
        // side-address, 55 x 34 x 134 mm (the body's 34 mm depth sets its radius), and a
        // three-position presence filter, modelled at its middle, "moderate", setting. CURVE: the
        // presence rise of that setting round 4.5 kHz. The "Vintage Gold" finish was not found as a
        // model of its own: these are the e 906's published figures, which a gold-plated unit shares.
        { "Dynamic 4", "Dynamic", "e906", MicOutline::sideSlab,
          0.63f, 1.15f, 170.0f, 0.010f, 0.017f,
          4500.0f, 2.4f, 3.5f, 45.0f, 0.8f, 15000.0f, 0.7f, 0.16f }
    }};

    /** The short names, for a menu. The full "what it was drawn from" line is in
        `MicSpec::inspiredBy`, and the interface shows both. */
    inline constexpr std::array<const char*, 12> micNames { "Dynamic 1", "Ribbon 1", "Condenser 1",
                                                            "Condenser 2", "Dynamic 2", "Condenser 3",
                                                            "Condenser 4", "Condenser 5", "Condenser 6",
                                                            "Ribbon 2", "Dynamic 3", "Dynamic 4" };

    inline constexpr int numMics = (int) mics.size();

    // The menu array is what a host shows and what the panel offers, so a table that
    // grew without it growing with it would leave a microphone nobody could select.
    static_assert ((int) micNames.size() == numMics, "one label per microphone");
} // namespace Physics

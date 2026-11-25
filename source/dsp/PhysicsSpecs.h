#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

/**
    The physics the rest of this plugin is built on: what a speaker actually is, and what
    a microphone actually is, as numbers rather than as a captured impulse response.

    **The point of the plugin is that none of this is a profile.** A cabinet loader knows a
    speaker only as a curve it was once measured as; this knows it as a motor with a
    magnet, a coil and a mass on a spring, sitting in a box of air with a hole in it,
    radiating into a room that reflects. Move the microphone a centimetre and the answer
    changes because the geometry changed, not because a different measurement was chosen.

    The four layers, and where each one lives:

    - **Driver** -- Thiele/Small lumped parameters (`DriverSpec`) integrate the coil's
      electrical circuit against the cone's mass-spring-damper, so the low end, the
      impedance-driven damping and the excursion limit all come out of the same handful
      of numbers a driver's datasheet quotes.
    - **Cone** -- above a few hundred hertz the cone stops behaving as a piston and
      breaks up. `DriverSpec::breakupHz` and the mode ladder in PhysicalCabinet model
      that as a bank of resonances instead of a filter someone drew by ear.
    - **Cabinet** -- the enclosed air is a compliance, and (for ported boxes) the port is
      a mass on that compliance: a Helmholtz resonator, tuned by `tuningHz`. Baffle
      dimensions decide where the cones sit, so where the microphone starts to hear
      individual cones rather than one cabinet, and the note the panels ring at. The
      baffle step -- radiation turning from all-round into half-space -- is not modelled.
    - **Microphone** -- `MicSpec` is a capsule, not a curve. Its polar pattern comes from
      how much of it is pressure and how much is pressure *gradient*; the gradient part
      is also what makes it loud-mouthed up close (the proximity effect) and what makes a
      ribbon do it far more than a small-diaphragm condenser. Its body is an obstacle the
      sound diffracts around, which is the ripple every real microphone has in its top
      two octaves.

    Everything is constexpr, so the tables below are also what the interface draws: the
    picture of the cabinet and the sound coming out of it are the same numbers, and
    cannot drift apart.
*/
namespace Physics
{
    inline constexpr float speedOfSound = 343.0f;
    inline constexpr float airDensity = 1.2f;

    /** The pressure a volt makes, which is what turns a plugin's -1..1 into a driver's
        excursion. A hundred-watt valve amp into an eight-ohm cabinet swings about
        fourteen volts, so full scale is twelve: loud, but not a rig nobody owns. */
    inline constexpr float voltsAtFullScale = 12.0f;

    //==============================================================================
    /** A driver, as its datasheet states it plus the two things a datasheet does not.

        `mms`, `fs` and `qts` are the whole of the low-frequency behaviour: from them the
        suspension's compliance and the losses are derived, here, rather than being three
        more numbers that can disagree with each other. `breakupHz` is where the cone
        stops being a piston; `hfRolloffHz` is where its moving mass -- dust cap, coil,
        former -- stops following the signal at all. */
    struct DriverSpec
    {
        const char* name = "";
        float diameterM = 0.305f;

        /** Effective piston area, square metres. A 12" cone radiates from a slightly
            smaller circle than the 305 mm that names it. */
        float sd = 0.046f;

        float mms = 0.042f;      // moving mass, kg
        float fs = 75.0f;        // free-air resonance, Hz
        float qts = 0.55f;       // total Q at resonance
        float re = 6.7f;         // voice-coil resistance, ohms
        float le = 0.00065f;     // voice-coil inductance, henries
        float bl = 14.5f;        // force factor, tesla-metres
        float xmax = 0.0012f;    // linear excursion, metres

        float breakupHz = 1850.0f;
        float breakupQ = 3.5f;
        float hfRolloffHz = 4800.0f;

        /** 1 W at 1 m, for the readouts only. Nothing in the signal path uses it. */
        float sensitivityDb = 100.0f;

        /** The speaker these numbers were taken from, for the caption. Empty for the
            generic bass drivers, which are families rather than models. */
        const char* inspiredBy = "";

        /** Suspension compliance, from fs and the moving mass: Cms = 1 / (Mms w0^2). */
        float compliance() const noexcept
        {
            const auto w0 = 2.0f * juce::MathConstants<float>::pi * fs;
            return 1.0f / (mms * w0 * w0);
        }

        /** Mechanical damping, N s/m.

            The datasheet's Qts includes the damping the coil's own back-EMF provides,
            which the model gets for free by integrating the circuit. So what belongs in
            the mechanical equation is only what is left: Rms = Mms w0 / Qts - Bl^2 / Re.
            Negative would mean a driver that cannot exist, so it is floored -- a
            loudspeaker near that edge is already dominated by its electrical damping. */
        float mechanicalResistance() const noexcept
        {
            const auto w0 = 2.0f * juce::MathConstants<float>::pi * fs;
            const auto total = mms * w0 / juce::jmax (0.05f, qts);
            return juce::jmax (0.15f, total - bl * bl / juce::jmax (0.1f, re));
        }
    };

    //==============================================================================
    /** Where a cone sits on the baffle, in metres from its centre, y upwards. */
    struct Point2
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    /** A cabinet: how many cones, where they are, and what the box of air behind them is. */
    struct CabinetSpec
    {
        const char* name = "";
        const char* description = "";

        int driverCount = 1;
        const DriverSpec* driver = nullptr;
        const Point2* positions = nullptr;

        float baffleWidthM = 0.60f;
        float baffleHeightM = 0.55f;
        float depthM = 0.30f;

        /** The air the cones push against, litres. Divided by the number of drivers when
            the model is built, because four cones compressing one box see a quarter of
            its compliance each. */
        float boxVolumeLitres = 50.0f;

        /** Helmholtz tuning of the port, Hz. Zero is a sealed box. */
        float tuningHz = 0.0f;

        /** Distance from the baffle plane to the grille cloth, metres. The microphone's
            distance control is measured from the cloth, because that is where it can
            physically be. */
        float grilleDepthM = 0.020f;

        /** How open the back is when it is off, 0 to 1: the fraction of the baffle's area
            the air can escape through. It is both a resistive loss on the box's
            compliance -- so an open box stops loading its cone -- and the fraction of the
            rear of the cone that reaches the room. A combo is nearly open; a 4x12 with a
            part back panel is not. The switch is the player's; this is the cabinet's. */
        float openBack = 0.0f;

        /** A trim so that changing cabinets does not change the level of the take.

            Nine cabinets of three driver sizes, at three sensitivities, with between
            one and eight cones in boxes between a hundred and two hundred and fifty
            litres, do not come out equally loud -- and a menu that changes the level by
            ten decibels when it changes the cabinet is a menu nobody uses to compare.
            These are measured off the model itself, not dialled in: each cabinet is
            played through pink noise with the capsule seven centimetres off its first
            cone, and the trim is what brings its RMS onto the same number as the 4x12
            (which is the reference and carries +2.2 dB of its own, because that is where
            the whole page is calibrated). Broadband rather than at a kilohertz, because
            the level of a take is broadband: matching on one tone would leave the 15s,
            whose top end stops earlier, three decibels out either way. Exposed here so
            the number and the reason sit together and the next cabinet can be given one
            the same way. */
        float levelTrimDb = 0.0f;

        /** Whether the player can load a different twelve-inch speaker into this box.
            A 4x12 is four holes the same size, so the answer is yes; a 1x15 is a fifteen,
            and the menu would be offering a speaker that does not fit. */
        bool speakerChoice = false;
    };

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
        float diffuseSensitivity() const noexcept
        {
            // sqrt of the mean of p(theta)^2 over the sphere, for p = (1 - polar) + polar cos(theta).
            const auto g = juce::jlimit (0.0f, 1.0f, polar);
            return std::sqrt ((1.0f - g) * (1.0f - g) + g * g / 3.0f);
        }
    };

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

    inline constexpr std::array<MaterialSpec, 4> materials
    {{
        { "Birch plywood", 10.0f, 680.0f, 0.020f, -5.0f },
        { "MDF", 4.0f, 750.0f, 0.032f, -9.5f },
        { "Spruce plywood", 8.0f, 480.0f, 0.025f, -6.0f },
        { "Solid pine", 9.0f, 500.0f, 0.045f, -3.0f }
    }};

    //==============================================================================
    // The drivers.
    //
    // Numbers from the kind of driver each cabinet is actually loaded with, rounded to
    // the two figures that matter. They are not measurements of one particular unit: the
    // twelve-inch ones are the six the menu offers -- a cabinet with `speakerChoice` takes
    // whichever is chosen -- and the 15" and 10" bass drivers are families. The model is
    // honest about being generic. Everything a listener hears -- where the low end sits,
    // where the cone breaks up, how much it compresses -- follows from them.

    /** The twelve-inch speakers a guitar cabinet can be loaded with.

        Six voices, each with its own moving mass, resonance, damping, excursion and
        breakup: a light cone that rings early, a heavy one that goes lower and stays
        cleaner, a low-damping American one with a bright top. The names are families and
        `inspiredBy` says which speaker the numbers were taken from, for the same reason
        the microphones are named that way. */
    inline constexpr std::array<DriverSpec, 6> speakers
    {{
        { "Vintage", 0.305f, 0.0455f,
          0.042f, 70.0f, 0.48f, 7.3f, 0.00075f, 15.8f, 0.0012f,
          1700.0f, 3.2f, 4500.0f, 100.0f, "Vintage 30" },

        { "Greenback", 0.305f, 0.0455f,
          0.038f, 75.0f, 0.52f, 6.7f, 0.00060f, 13.5f, 0.0010f,
          1950.0f, 3.6f, 4200.0f, 97.0f, "G12M Greenback" },

        { "Creamback", 0.305f, 0.0455f,
          0.040f, 72.0f, 0.50f, 6.9f, 0.00065f, 14.2f, 0.0011f,
          1850.0f, 3.4f, 4600.0f, 98.0f, "G12M-65 Creamback" },

        { "Stage", 0.305f, 0.0460f,
          0.044f, 68.0f, 0.55f, 6.5f, 0.00070f, 16.5f, 0.0016f,
          1600.0f, 3.0f, 5200.0f, 101.0f, "G12K-100" },

        { "American", 0.305f, 0.0440f,
          0.030f, 82.0f, 0.78f, 8.0f, 0.00050f, 11.0f, 0.0008f,
          2100.0f, 3.8f, 5500.0f, 96.0f, "C12N" },

        { "Smooth", 0.305f, 0.0450f,
          0.039f, 74.0f, 0.50f, 6.8f, 0.00060f, 14.0f, 0.0011f,
          1900.0f, 3.3f, 4800.0f, 98.0f, "ET65" }
    }};

    inline constexpr DriverSpec bass15
    {
        "15\" bass", 0.381f, 0.0855f,
        0.095f, 38.0f, 0.45f, 5.8f, 0.00090f, 15.0f, 0.0050f,
        1000.0f, 2.5f, 2400.0f, 97.0f
    };

    inline constexpr DriverSpec bass10
    {
        "10\" bass", 0.254f, 0.035f,
        0.038f, 58.0f, 0.46f, 6.2f, 0.00050f, 10.5f, 0.0040f,
        1600.0f, 3.0f, 3500.0f, 97.0f
    };

    /** An eight-inch guitar speaker, for the cab builder.

        PLACEHOLDER FIGURES. Every other driver here was taken from a published
        datasheet; these are textbook-typical numbers for a small guitar eight (light
        paper cone, modest magnet), chosen to be self-consistent -- Qes from Mms, Re and Bl
        comes out at 1.34, leaving a Qms of 2.7 for the 0.9 total -- and nothing more.
        Replace them with a measured unit's datasheet before this is trusted. */
    inline constexpr DriverSpec guitar8
    {
        "8\" guitar", 0.203f, 0.022f,
        0.009f, 110.0f, 0.90f, 6.5f, 0.00030f, 5.5f, 0.0010f,
        2500.0f, 3.0f, 6000.0f, 92.0f
    };

    //==============================================================================
    // The cabinets.

    inline constexpr std::array<Point2, 1> oneByTwelvePositions { Point2 { 0.0f, 0.0f } };
    inline constexpr std::array<Point2, 2> twoByTwelvePositions { Point2 { -0.185f, 0.0f },
                                                                  Point2 {  0.185f, 0.0f } };
    inline constexpr std::array<Point2, 2> twoByTwelveVerticalPositions { Point2 { 0.0f,  0.190f },
                                                                          Point2 { 0.0f, -0.190f } };
    inline constexpr std::array<Point2, 4> fourByTwelvePositions { Point2 { -0.185f,  0.185f },
                                                                   Point2 {  0.185f,  0.185f },
                                                                   Point2 { -0.185f, -0.185f },
                                                                   Point2 {  0.185f, -0.185f } };
    inline constexpr std::array<Point2, 1> oneByFifteenPositions { Point2 { 0.0f, 0.0f } };
    inline constexpr std::array<Point2, 2> twoByFifteenPositions { Point2 { -0.200f, 0.0f },
                                                                   Point2 {  0.200f, 0.0f } };
    inline constexpr std::array<Point2, 4> fourByTenPositions { Point2 { -0.145f,  0.150f },
                                                                Point2 {  0.145f,  0.150f },
                                                                Point2 { -0.145f, -0.150f },
                                                                Point2 {  0.145f, -0.150f } };
    inline constexpr std::array<Point2, 6> sixByTenPositions { Point2 { -0.145f,  0.280f },
                                                               Point2 {  0.145f,  0.280f },
                                                               Point2 { -0.145f,  0.000f },
                                                               Point2 {  0.145f,  0.000f },
                                                               Point2 { -0.145f, -0.280f },
                                                               Point2 {  0.145f, -0.280f } };
    inline constexpr std::array<Point2, 8> eightByTenPositions { Point2 { -0.145f,  0.470f },
                                                                 Point2 {  0.145f,  0.470f },
                                                                 Point2 { -0.145f,  0.157f },
                                                                 Point2 {  0.145f,  0.157f },
                                                                 Point2 { -0.145f, -0.157f },
                                                                 Point2 {  0.145f, -0.157f },
                                                                 Point2 { -0.145f, -0.470f },
                                                                 Point2 {  0.145f, -0.470f } };

    inline constexpr std::array<CabinetSpec, 9> cabinets
    {{
        { "1x12", "Combo, one twelve", 1, speakers.data(), oneByTwelvePositions.data(),
          0.60f, 0.55f, 0.28f, 50.0f, 0.0f, 0.020f, 0.80f, 0.1f, true },

        { "2x12", "Horizontal pair", 2, speakers.data(), twoByTwelvePositions.data(),
          0.78f, 0.48f, 0.30f, 90.0f, 0.0f, 0.020f, 0.55f, 0.4f, true },

        { "2x12 V", "Vertical pair", 2, speakers.data(), twoByTwelveVerticalPositions.data(),
          0.48f, 0.78f, 0.30f, 90.0f, 0.0f, 0.020f, 0.55f, 0.3f, true },

        { "4x12", "Straight front", 4, speakers.data(), fourByTwelvePositions.data(),
          0.78f, 0.78f, 0.36f, 130.0f, 0.0f, 0.020f, 0.40f, 2.2f, true },

        { "1x15", "Ported bass single", 1, &bass15, oneByFifteenPositions.data(),
          0.62f, 0.66f, 0.44f, 165.0f, 38.0f, 0.022f, 0.0f, -2.7f },

        { "2x15", "Ported bass pair", 2, &bass15, twoByFifteenPositions.data(),
          0.80f, 0.74f, 0.46f, 250.0f, 40.0f, 0.022f, 0.0f, -1.3f },

        { "4x10", "Ported bass square", 4, &bass10, fourByTenPositions.data(),
          0.60f, 0.62f, 0.40f, 110.0f, 58.0f, 0.022f, 0.0f, -0.3f },

        { "6x10", "Ported bass pair-of-three", 6, &bass10, sixByTenPositions.data(),
          0.60f, 0.84f, 0.42f, 150.0f, 55.0f, 0.022f, 0.0f, 1.5f },

        { "8x10", "Ported bass fridge", 8, &bass10, eightByTenPositions.data(),
          0.62f, 1.20f, 0.44f, 220.0f, 55.0f, 0.022f, 0.0f, 1.3f }
    }};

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

    inline constexpr std::array<const char*, 9> cabinetNames { "1x12", "2x12", "2x12 V",
                                                               "4x12", "1x15", "2x15",
                                                               "4x10", "6x10", "8x10" };

    /** The short names, for a menu. The full "what it was drawn from" line is in
        `MicSpec::inspiredBy`, and the interface shows both. */
    inline constexpr std::array<const char*, 9> micNames { "Dynamic 1", "Ribbon 1", "Condenser 1",
                                                           "Condenser 2", "Dynamic 2", "Condenser 3",
                                                           "Condenser 4", "Condenser 5", "Condenser 6" };

    inline constexpr int numCabinets = (int) cabinets.size();
    inline constexpr int numMics = (int) mics.size();
    inline constexpr int numSpeakers = (int) speakers.size();
    inline constexpr int numMaterials = (int) materials.size();

    // The menu arrays are what a host shows and what the panel offers, so a table that
    // grew without them growing with it would leave a cabinet nobody could select.
    static_assert ((int) cabinetNames.size() == numCabinets, "one label per cabinet");
    static_assert ((int) micNames.size() == numMics, "one label per microphone");

    //==============================================================================
    // The cab builder.
    //
    // A cabinet the model runs is a layout: a box of some size with up to eight speakers
    // at positions on its baffle, each of one of four sizes. The presets above are layouts
    // too -- `layoutFor` converts one exactly, volume, port and trim included -- so a
    // preset and the same box built by hand are the same model.

    inline constexpr int numSizes = 4;
    inline constexpr int size8 = 0, size10 = 1, size12 = 2, size15 = 3;
    inline constexpr std::array<const char*, numSizes> sizeNames { "8\"", "10\"", "12\"", "15\"" };
    inline constexpr std::array<float, numSizes> sizeDiametersM { 0.203f, 0.254f, 0.305f, 0.381f };

    /** The size class a driver belongs to, from its diameter. */
    inline int sizeOf (const DriverSpec& driver) noexcept
    {
        auto best = size12;
        auto bestError = 1.0e9f;

        for (int s = 0; s < numSizes; ++s)
        {
            const auto error = std::abs (driver.diameterM - sizeDiametersM[(size_t) s]);

            if (error < bestError)
            {
                bestError = error;
                best = s;
            }
        }

        return best;
    }

    /** How many models a size offers. Only the twelve has a choice today; the others are
        the one driver the model has for that size. */
    inline int modelsForSize (int size) noexcept { return size == size12 ? numSpeakers : 1; }

    /** The driver a size class runs: the chosen twelve-inch, or the one model there is. */
    inline const DriverSpec& driverForSize (int size, int twelveInchChoice) noexcept
    {
        switch (size)
        {
            case size8:  return guitar8;
            case size10: return bass10;
            case size15: return bass15;
            default:     return speakers[(size_t) juce::jlimit (0, numSpeakers - 1, twelveInchChoice)];
        }
    }

    inline constexpr int maxLayoutDrivers = 8;

    struct LayoutDriver
    {
        int size = size12;
        float x = 0.0f;   // metres from the baffle's centre, right positive
        float y = 0.0f;   // metres from the baffle's centre, up positive

        bool operator== (const LayoutDriver& o) const noexcept { return size == o.size && x == o.x && y == o.y; }
    };

    /** The limits a built cabinet is held to. The width and height are what the
        microphone's offset parameters can reach (+-40 cm across, +-60 cm up), so the
        capsule can always be put over any cone. */
    inline constexpr float minWidthM = 0.25f, maxWidthM = 0.80f;
    inline constexpr float minHeightM = 0.25f, maxHeightM = 1.20f;
    inline constexpr float minDepthM = 0.20f, maxDepthM = 0.60f;

    /** The air inside a box of these outside dimensions, in litres, for 18 mm panels. */
    inline float internalLitres (float widthM, float heightM, float depthM) noexcept
    {
        constexpr auto panel = 0.018f;
        const auto w = juce::jmax (0.05f, widthM - 2.0f * panel);
        const auto h = juce::jmax (0.05f, heightM - 2.0f * panel);
        const auto d = juce::jmax (0.05f, depthM - 2.0f * panel);
        return w * h * d * 1000.0f;
    }

    struct CabinetLayout
    {
        float widthM = 0.78f, heightM = 0.78f, depthM = 0.36f;

        /** The air the cones push against. A preset carries its measured volume; a box
            whose dimensions have been edited carries `internalLitres` of them. */
        float boxLitres = 130.0f;

        /** Port tuning, Hz; zero is sealed. Only a ported preset sets it -- building a port
            yourself is not available yet. */
        float tuningHz = 0.0f;

        float grilleDepthM = 0.020f;

        /** How open the back is when it is taken off -- see CabinetSpec::openBack. */
        float openBack = 0.40f;

        /** The measured level trim of the preset this was built from. */
        float levelTrimDb = 0.0f;

        int count = 0;
        std::array<LayoutDriver, maxLayoutDrivers> drivers {};

        int conesOfSize (int size) const noexcept
        {
            auto n = 0;

            for (int i = 0; i < count; ++i)
                n += drivers[(size_t) i].size == size ? 1 : 0;

            return n;
        }

        bool operator== (const CabinetLayout& o) const noexcept
        {
            if (widthM != o.widthM || heightM != o.heightM || depthM != o.depthM
                || boxLitres != o.boxLitres || tuningHz != o.tuningHz
                || grilleDepthM != o.grilleDepthM || openBack != o.openBack
                || levelTrimDb != o.levelTrimDb || count != o.count)
                return false;

            for (int i = 0; i < count; ++i)
                if (! (drivers[(size_t) i] == o.drivers[(size_t) i]))
                    return false;

            return true;
        }

        bool operator!= (const CabinetLayout& o) const noexcept { return ! (*this == o); }
    };

    /** A preset as a layout: exactly the box it was, so building from it changes nothing
        until something is changed. */
    inline CabinetLayout layoutFor (const CabinetSpec& cabinet) noexcept
    {
        CabinetLayout layout;
        layout.widthM = cabinet.baffleWidthM;
        layout.heightM = cabinet.baffleHeightM;
        layout.depthM = cabinet.depthM;
        layout.boxLitres = cabinet.boxVolumeLitres;
        layout.tuningHz = cabinet.tuningHz;
        layout.grilleDepthM = cabinet.grilleDepthM;
        layout.openBack = cabinet.openBack > 0.0f ? cabinet.openBack : 0.25f;
        layout.levelTrimDb = cabinet.levelTrimDb;
        layout.count = juce::jlimit (0, maxLayoutDrivers, cabinet.driverCount);

        const auto size = sizeOf (*cabinet.driver);

        for (int i = 0; i < layout.count; ++i)
            layout.drivers[(size_t) i] = { size, cabinet.positions[i].x, cabinet.positions[i].y };

        return layout;
    }

    inline CabinetLayout layoutFor (int cabinetIndex) noexcept
    {
        return layoutFor (cabinets[(size_t) juce::jlimit (0, numCabinets - 1, cabinetIndex)]);
    }

    inline constexpr int numPlacements = 3;
    inline constexpr std::array<const char*, 3> placementNames { "Corner", "Wall", "Free" };

    /** The room the cabinet stands in. Sizes are metres; the interface gives three
        choices, and each is this box. A studio's live room, not a concert hall. */
    struct RoomSpec
    {
        float width = 4.4f;
        float depth = 5.2f;
        float height = 2.7f;
        float positionX = 1.0f;
        float positionY = 0.9f;
        float surfaceArea() const noexcept { return 2.0f * (width * depth + width * height + depth * height); }
        float volume() const noexcept { return width * depth * height; }
    };

    /** The three placements, as a fraction of the wall from the corner. */
    inline RoomSpec roomFor (float size, int placement) noexcept
    {
        RoomSpec room;

        room.width = 3.3f + 2.9f * juce::jlimit (0.0f, 1.0f, size);
        room.depth = 3.9f + 3.2f * juce::jlimit (0.0f, 1.0f, size);
        room.height = 2.45f + 0.75f * juce::jlimit (0.0f, 1.0f, size);

        switch (placement)
        {
            case 0:  // jammed into a corner: loudest, most coloured
                room.positionX = 0.22f;
                room.positionY = 0.22f;
                break;

            case 2:  // out in the middle of the floor
                room.positionX = 0.50f * room.width;
                room.positionY = 0.55f * room.depth;
                break;

            default: // against a wall
                room.positionX = 0.50f * room.width;
                room.positionY = 0.16f;
                break;
        }

        return room;
    }

    /** Sabine's reverberation time from the room and how absorbent it is. */
    inline float reverberationTime (const RoomSpec& room, float absorption) noexcept
    {
        const auto alpha = juce::jlimit (0.05f, 0.9f, absorption);
        return 0.161f * room.volume() / juce::jmax (1.0f, room.surfaceArea() * alpha);
    }

    /** What the model can say about itself without processing a sample: the alignment
        numbers a speaker designer would put on the drawing. The interface reads these,
        so the panel and the sound are the same model. */
    struct Alignment
    {
        float freeAirResonanceHz = 0.0f;
        float boxResonanceHz = 0.0f;   // fc for a sealed box, fb for a ported one
        float qtc = 0.0f;
        float complianceEquivalentLitres = 0.0f;
        float f3Hz = 0.0f;
        float portLengthMm = 0.0f;
    };

    /** For the driver actually in the box: the chosen twelve-inch for a cabinet that
        takes one, which is not the cabinet's table entry. */
    inline Alignment alignmentFor (const CabinetLayout& cabinet, const DriverSpec& driver) noexcept
    {
        Alignment result;

        // The driver's suspension and the box's air are two springs in series, and the
        // box is shared between however many cones are pushing on it.
        const auto cms = driver.compliance();
        const auto perDriverLitres = cabinet.boxLitres / (float) juce::jmax (1, cabinet.count);
        const auto cab = perDriverLitres * 0.001f / (airDensity * speedOfSound * speedOfSound);

        // The box is an acoustic compliance -- cubic metres per pascal -- and the
        // suspension is a mechanical one, newtons per metre. To put them in series they
        // have to be in the same domain, so the box is referred through the cone's area:
        // a box of Cab looks, from the cone, like Cab / Sd^2.
        const auto boxReferred = cab / (driver.sd * driver.sd);

        result.freeAirResonanceHz = driver.fs;
        result.complianceEquivalentLitres = cab * airDensity * speedOfSound * speedOfSound * 1000.0f;

        const auto totalR = driver.mechanicalResistance() + driver.bl * driver.bl / driver.re;

        if (cabinet.tuningHz > 0.0f)
        {
            result.boxResonanceHz = cabinet.tuningHz;

            // The port's air mass against the box's compliance. Reported as the length
            // a duct of the obvious diameter would need.
            const auto wb = 2.0f * juce::MathConstants<float>::pi * cabinet.tuningHz;
            const auto map = 1.0f / (wb * wb * cab);
            const auto diameter = 0.075f;
            const auto area = juce::MathConstants<float>::pi * diameter * diameter * 0.25f;
            const auto length = juce::jmax (0.02f, map * area / airDensity);

            result.portLengthMm = length * 1000.0f;
            result.qtc = 0.0f;
            result.f3Hz = cabinet.tuningHz * 0.85f;
        }
        else
        {
            const auto ct = (cms * boxReferred) / (cms + boxReferred);
            const auto wc = 1.0f / std::sqrt (driver.mms * ct);

            result.boxResonanceHz = wc / (2.0f * juce::MathConstants<float>::pi);

            // Q of a series resonance is sqrt(M / C) / R. This used to be R sqrt(C / M),
            // which is its reciprocal: a tight 4x12 read as an overdamped one.
            result.qtc = std::sqrt (driver.mms / ct) / juce::jmax (1.0e-6f, totalR);

            // The -3 dB point of a second-order high-pass with that Q: fc itself at
            // Q = 0.707, below it when the box peaks and above it when it is overdamped.
            const auto k = 1.0f / (2.0f * result.qtc * result.qtc) - 1.0f;
            result.f3Hz = result.boxResonanceHz * std::sqrt (k + std::sqrt (k * k + 1.0f));
        }

        return result;
    }

    inline Alignment alignmentFor (const CabinetSpec& cabinet, const DriverSpec& driver) noexcept
    {
        return alignmentFor (layoutFor (cabinet), driver);
    }
} // namespace Physics

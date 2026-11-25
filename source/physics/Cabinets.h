#pragma once

#include "Drivers.h"

namespace Physics
{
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

    inline constexpr std::array<const char*, 9> cabinetNames { "1x12", "2x12", "2x12 V",
                                                               "4x12", "1x15", "2x15",
                                                               "4x10", "6x10", "8x10" };

    inline constexpr int numCabinets = (int) cabinets.size();

    // The menu array is what a host shows and what the panel offers, so a table that
    // grew without it growing with it would leave a cabinet nobody could select.
    static_assert ((int) cabinetNames.size() == numCabinets, "one label per cabinet");
} // namespace Physics

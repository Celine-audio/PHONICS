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

            Seventeen cabinets of three driver sizes and seven speakers, open and closed,
            with between one and eight cones in boxes between fifty and three hundred
            litres, do not come out equally loud -- and a menu that changes the level by
            ten decibels when it changes the cabinet is a menu nobody uses to compare.
            These are measured off the model itself, not dialled in: each cabinet is
            played as it comes -- its own speaker, board and back -- through pink noise with
            the capsule seven centimetres off its first cone, and the trim is what brings
            its RMS onto the same number as the straight Traditional 4x12 (which is the
            reference and carries +2.2 dB of its own, because that is where the whole page
            is calibrated). Broadband rather than at a kilohertz, because
            the level of a take is broadband: matching on one tone would leave the 15s,
            whose top end stops earlier, three decibels out either way. Exposed here so
            the number and the reason sit together and the next cabinet can be given one
            the same way. */
        float levelTrimDb = 0.0f;

        /** Whether the player can load a different twelve-inch speaker into this box.
            A 4x12 is four holes the same size, so the answer is yes; a 1x15 is a fifteen,
            and the menu would be offering a speaker that does not fit. */
        bool speakerChoice = false;

        /** A ported preset's ports, as built: how many round tubes, their bore, whether they
            are in the back, and where on that panel. The tube's length is not stored --
            `layoutFor` solves it from the bore and `tuningHz`, so the tuning above is the one
            number that says what the box is and the ports are what it takes to get there. */
        int portCount = 0;
        float portDiameterM = 0.0f;
        bool portsRear = false;
        const Point2* portPositions = nullptr;

        /** How far the top half of the front leans back, degrees: zero is a straight front. */
        float slantDegrees = 0.0f;

        /** What the box is made of, as an index into `materials`, and whether the cabinet it is
            drawn from has its back off as it comes -- a combo does. Choosing the preset on the page
            sets both, with the speaker its `driver` is; a host moving the cabinet parameter on its
            own changes the box and leaves them as they are. */
        int material = 0;
        bool backOff = false;

        /** The cabinet these numbers were taken from, for the menu and the title row. */
        const char* inspiredBy = "";
    };

    //==============================================================================
    // The cabinets.
    //
    // Each is a real cabinet, measured from what its maker publishes, and every figure says which
    // kind it is, as the drivers do: PUBLISHED (the maker's page, manual or chart), DERIVED (worked
    // out from published figures -- every internal volume is the outside size less the panels, the
    // slant's wedge and a combo's chassis) or ESTIMATE. RESEARCH.md, "Cabinets", has the sources.
    //
    // The name is a family and `inspiredBy` says which cabinet it was drawn from, as the
    // microphones and the speakers are named. The table's order is the menu's: guitar, then bass,
    // smallest first. Its indices are what a session stores, so a cabinet added later goes at the
    // end -- and a session from before this table is mapped onto it (`legacyCabinetIndex`).
    //
    // Positions, ports and a slant's angle are ESTIMATES wherever a maker does not publish them,
    // which is nearly everywhere: a cone's place on the baffle is read from the cabinet's
    // photograph, a port's bore from its size against the cones, and its length is solved from the
    // tuning (`layoutFor`), itself an ESTIMATE from the published low end. The trims are measured
    // (see below), not set.

    // 1x12s: the speaker centred; in a combo, a little below the middle, under the chassis.
    inline constexpr std::array<Point2, 1> centredOne { Point2 { 0.0f, 0.0f } };
    inline constexpr std::array<Point2, 1> comboOne { Point2 { 0.0f, -0.02f } };

    inline constexpr std::array<Point2, 2> ac30Pair { Point2 { -0.165f, -0.03f }, Point2 { 0.165f, -0.03f } };
    inline constexpr std::array<Point2, 2> twinPair { Point2 { -0.163f, -0.02f }, Point2 { 0.163f, -0.02f } };
    inline constexpr std::array<Point2, 2> verticalPair { Point2 { 0.0f, 0.17f }, Point2 { 0.0f, -0.17f } };
    inline constexpr std::array<Point2, 2> widePair { Point2 { -0.19f, 0.0f }, Point2 { 0.19f, 0.0f } };

    inline constexpr std::array<Point2, 4> tradFour { Point2 { -0.185f, 0.185f }, Point2 { 0.185f, 0.185f },
                                                      Point2 { -0.185f, -0.185f }, Point2 { 0.185f, -0.185f } };
    inline constexpr std::array<Point2, 4> oversizedFour { Point2 { -0.185f, 0.20f }, Point2 { 0.185f, 0.20f },
                                                           Point2 { -0.185f, -0.20f }, Point2 { 0.185f, -0.20f } };

    inline constexpr std::array<Point2, 1> dbsOne { Point2 { 0.0f, 0.06f } };
    inline constexpr std::array<Point2, 2> dbsTwo { Point2 { 0.0f, 0.22f }, Point2 { 0.0f, -0.22f } };
    inline constexpr std::array<Point2, 4> dbsFour { Point2 { -0.15f, 0.14f }, Point2 { 0.15f, 0.14f },
                                                     Point2 { -0.15f, -0.14f }, Point2 { 0.15f, -0.14f } };

    // The Ampegs: the tens in pairs, the three-hole port across the bottom under them.
    inline constexpr std::array<Point2, 4> svtFour { Point2 { -0.145f, 0.22f }, Point2 { 0.145f, 0.22f },
                                                     Point2 { -0.145f, -0.06f }, Point2 { 0.145f, -0.06f } };
    inline constexpr std::array<Point2, 6> svtSix { Point2 { -0.145f, 0.34f }, Point2 { 0.145f, 0.34f },
                                                    Point2 { -0.145f, 0.06f }, Point2 { 0.145f, 0.06f },
                                                    Point2 { -0.145f, -0.22f }, Point2 { 0.145f, -0.22f } };
    inline constexpr std::array<Point2, 8> svtEight { Point2 { -0.15f, 0.45f }, Point2 { 0.15f, 0.45f },
                                                      Point2 { -0.15f, 0.15f }, Point2 { 0.15f, 0.15f },
                                                      Point2 { -0.15f, -0.15f }, Point2 { 0.15f, -0.15f },
                                                      Point2 { -0.15f, -0.45f }, Point2 { 0.15f, -0.45f } };

    // The ports.
    inline constexpr std::array<Point2, 1> markOnePort { Point2 { 0.0f, -0.20f } };
    inline constexpr std::array<Point2, 2> dbsOnePorts { Point2 { -0.21f, -0.22f }, Point2 { 0.21f, -0.22f } };
    inline constexpr std::array<Point2, 2> dbsTwoPorts { Point2 { -0.25f, -0.43f }, Point2 { 0.25f, -0.43f } };
    inline constexpr std::array<Point2, 2> dbsFourPorts { Point2 { -0.29f, -0.30f }, Point2 { 0.29f, -0.30f } };
    inline constexpr std::array<Point2, 3> svtFourPorts { Point2 { -0.17f, -0.30f }, Point2 { 0.0f, -0.30f }, Point2 { 0.17f, -0.30f } };
    inline constexpr std::array<Point2, 3> svtSixPorts { Point2 { -0.17f, -0.42f }, Point2 { 0.0f, -0.42f }, Point2 { 0.17f, -0.42f } };

    // The boards, as `materials` indexes them.
    inline constexpr int birch18 = 0, birch12 = 4, birch15 = 5, poplar15 = 6;

    // The speakers each comes with: the twelve or the ten its maker fits.
    inline constexpr const DriverSpec& v30 = speakers[0];
    inline constexpr const DriverSpec& alnicoBlue = speakers[5];
    inline constexpr const DriverSpec& c12k = speakers[6];
    inline constexpr const DriverSpec& legendB102 = tens[0];
    inline constexpr const DriverSpec& legendBP102 = tens[1];

    inline constexpr std::array<CabinetSpec, 17> cabinets
    {{
        //----------------------------------------------------------------------------
        // Guitar.

        // Orange PPC112. PUBLISHED: 550 W x 450 H x 290 D mm, 18 mm birch ply (13-ply), closed
        // back, one Celestion Vintage 30. DERIVED: 54 L.
        { .name = "Lemon", .description = "1x12 closed back", .driverCount = 1, .driver = &v30, .positions = centredOne.data(),
          .baffleWidthM = 0.55f, .baffleHeightM = 0.45f, .depthM = 0.29f, .boxVolumeLitres = 54.1f, .grilleDepthM = 0.020f,
          .openBack = 0.6f, .levelTrimDb = 0.1f, .speakerChoice = true, .material = birch18, .inspiredBy = "Orange PPC112" },

        // Fender '65 Deluxe Reverb. PUBLISHED: 24.5 W x 17.5 H x 9.5 D in, birch plywood, one Jensen
        // C12K, open back. DERIVED: 47 L, less 5 L for the chassis and the reverb tank (ESTIMATE).
        // The board's thickness is the Twin's 5/8 in (ESTIMATE), and how open the back is (two
        // panels round a gap) is an ESTIMATE.
        { .name = "US Deluxe", .description = "1x12 open back combo", .driverCount = 1, .driver = &c12k, .positions = comboOne.data(),
          .baffleWidthM = 0.622f, .baffleHeightM = 0.445f, .depthM = 0.241f, .boxVolumeLitres = 46.8f, .grilleDepthM = 0.015f,
          .openBack = 0.45f, .levelTrimDb = -0.2f, .speakerChoice = true, .material = birch15, .backOff = true,
          .inspiredBy = "Fender '65 Deluxe Reverb" },

        // Vox AC30 (hand-wired). PUBLISHED: 702 W x 556 H x 265 D mm (the C2X; 705 x 567 x 263 for
        // the hand-wired), 12 mm birch ply, two Celestion Alnico Blues, open back. DERIVED: 77 L,
        // less 10 L for the chassis on the top (ESTIMATE).
        { .name = "UK Combo", .description = "2x12 open back combo", .driverCount = 2, .driver = &alnicoBlue, .positions = ac30Pair.data(),
          .baffleWidthM = 0.702f, .baffleHeightM = 0.556f, .depthM = 0.265f, .boxVolumeLitres = 76.9f, .grilleDepthM = 0.015f,
          .openBack = 0.5f, .levelTrimDb = 1.1f, .speakerChoice = true, .material = birch12, .backOff = true,
          .inspiredBy = "Vox AC30" },

        // Fender '65 Twin Reverb. PUBLISHED: 26.5 W x 19.87 H x 10.5 D in, 7-ply 5/8 in birch ply,
        // two Jensen C12K, open back. DERIVED: 64 L, less 8 L for the chassis (ESTIMATE).
        { .name = "US Twin", .description = "2x12 open back combo", .driverCount = 2, .driver = &c12k, .positions = twinPair.data(),
          .baffleWidthM = 0.673f, .baffleHeightM = 0.505f, .depthM = 0.267f, .boxVolumeLitres = 64.4f, .grilleDepthM = 0.015f,
          .openBack = 0.45f, .levelTrimDb = 1.4f, .speakerChoice = true, .material = birch15, .backOff = true,
          .inspiredBy = "Fender '65 Twin Reverb" },

        // Zilla's vertical angled 2x12 (the Big Block). PUBLISHED: 620 W x 700 H x 360 D mm, 280 mm
        // deep at the top -- so the upper half leans back 80 mm over 350, 12.9 degrees (DERIVED),
        // closed back. Zilla builds only its Panhead in 18 mm birch, so the board is 15 mm birch
        // (ESTIMATE); Zilla loads to order, and the Vintage 30 is the common choice (ESTIMATE).
        { .name = "ZLA VS", .description = "2x12 vertical, slanted", .driverCount = 2, .driver = &v30, .positions = verticalPair.data(),
          .baffleWidthM = 0.62f, .baffleHeightM = 0.70f, .depthM = 0.36f, .boxVolumeLitres = 122.8f, .grilleDepthM = 0.020f,
          .openBack = 0.4f, .levelTrimDb = 1.2f, .speakerChoice = true, .slantDegrees = 12.9f, .material = birch15,
          .inspiredBy = "Zilla vertical angled" },

        // Zilla Fatboy 2x12. PUBLISHED: 760 W x 470 H x 360 D mm, closed back. Board and speakers as
        // the VS (ESTIMATE). DERIVED: 106 L.
        { .name = "ZLA Fat", .description = "2x12 closed back, deep", .driverCount = 2, .driver = &v30, .positions = widePair.data(),
          .baffleWidthM = 0.76f, .baffleHeightM = 0.47f, .depthM = 0.36f, .boxVolumeLitres = 106.0f, .grilleDepthM = 0.020f,
          .openBack = 0.4f, .levelTrimDb = 1.6f, .speakerChoice = true, .material = birch15, .inspiredBy = "Zilla Fatboy" },

        // Mesa Rectifier 4x12 Traditional. PUBLISHED (the slant): 29 7/8 W x 30 1/4 H x 14 1/4 D in,
        // marine grade Baltic birch, four Celestion Vintage 30s -- UK made, for Mesa (store.mesaboogie.com)
        // -- closed back; the straight is the
        // same box with a straight front (Mesa: "three inches shorter than the Standard", same width
        // and depth). The slant's angle is not published: 12 degrees, a 4x12 slant's usual (ESTIMATE).
        { .name = "US Trad", .description = "4x12 straight", .driverCount = 4, .driver = &v30, .positions = tradFour.data(),
          .baffleWidthM = 0.759f, .baffleHeightM = 0.768f, .depthM = 0.362f, .boxVolumeLitres = 172.5f, .grilleDepthM = 0.022f,
          .openBack = 0.4f, .levelTrimDb = 2.2f, .speakerChoice = true, .material = birch18,
          .inspiredBy = "Mesa Traditional straight" },

        { .name = "US Trad Slant", .description = "4x12 slanted", .driverCount = 4, .driver = &v30, .positions = tradFour.data(),
          .baffleWidthM = 0.759f, .baffleHeightM = 0.768f, .depthM = 0.362f, .boxVolumeLitres = 162.2f, .grilleDepthM = 0.022f,
          .openBack = 0.4f, .levelTrimDb = 2.5f, .speakerChoice = true, .slantDegrees = 12.0f, .material = birch18,
          .inspiredBy = "Mesa Traditional slant" },

        // Mesa Rectifier 4x12 Standard, the oversized one. PUBLISHED (the slant): 30 1/8 W x 32 7/8 H
        // x 14 1/4 D in, the rest as the Traditional.
        { .name = "US OS", .description = "4x12 oversized, straight", .driverCount = 4, .driver = &v30, .positions = oversizedFour.data(),
          .baffleWidthM = 0.765f, .baffleHeightM = 0.835f, .depthM = 0.362f, .boxVolumeLitres = 189.9f, .grilleDepthM = 0.022f,
          .openBack = 0.4f, .levelTrimDb = 2.0f, .speakerChoice = true, .material = birch18,
          .inspiredBy = "Mesa Standard straight" },

        { .name = "US OS Slant", .description = "4x12 oversized, slanted", .driverCount = 4, .driver = &v30, .positions = oversizedFour.data(),
          .baffleWidthM = 0.765f, .baffleHeightM = 0.835f, .depthM = 0.362f, .boxVolumeLitres = 177.5f, .grilleDepthM = 0.022f,
          .openBack = 0.4f, .levelTrimDb = 2.3f, .speakerChoice = true, .slantDegrees = 12.0f, .material = birch18,
          .inspiredBy = "Mesa Standard slant" },

        //----------------------------------------------------------------------------
        // Bass.

        // Marshall DBS 7115. PUBLISHED (Marshall's DBS handbooks): 300 W, 8 ohm, ported, "the
        // highest grade birch ply". Its size is not in the handbooks read; the DBS 1x15 of the
        // 7200 handbook (the 7015) is 606 x 606 x 370 mm, used here (ESTIMATE). Marshall's drivers
        // were custom and unnamed: the Legend B15 stands in (ESTIMATE), tuned 45 Hz through two
        // three-inch front ports (ESTIMATE).
        { .name = "Brit DBS", .description = "1x15 ported", .driverCount = 1, .driver = &bass15, .positions = dbsOne.data(),
          .baffleWidthM = 0.606f, .baffleHeightM = 0.606f, .depthM = 0.37f, .boxVolumeLitres = 108.5f, .tuningHz = 45.0f,
          .grilleDepthM = 0.022f, .levelTrimDb = -1.9f, .portCount = 2, .portDiameterM = 0.076f, .portPositions = dbsOnePorts.data(),
          .material = birch18, .inspiredBy = "Marshall DBS 7115" },

        // Markbass Standard 151HR. PUBLISHED: 593 W x 598 H x 483 D mm, 400 W, 8 ohm, 40 Hz-20 kHz,
        // 100 dB, rear ported, a 1 in tweeter (not modelled); 18 mm plywood and a custom 15 in
        // neodymium woofer made by B&C (retailers). B&C's custom unit is unpublished: the Legend B15
        // stands in (ESTIMATE), as does birch for the plywood. One four-inch port in the back, tuned
        // 40 Hz from the published bottom (ESTIMATE). DERIVED: 140 L.
        { .name = "MB", .description = "1x15 rear ported", .driverCount = 1, .driver = &bass15, .positions = centredOne.data(),
          .baffleWidthM = 0.593f, .baffleHeightM = 0.598f, .depthM = 0.483f, .boxVolumeLitres = 139.9f, .tuningHz = 40.0f,
          .grilleDepthM = 0.022f, .levelTrimDb = -1.6f, .portCount = 1, .portDiameterM = 0.10f, .portsRear = true,
          .portPositions = markOnePort.data(), .material = birch18, .inspiredBy = "Markbass Standard 151HR" },

        // Marshall DBS 7215. PUBLISHED: 1000 H x 698 W x 489 D mm, 600 W, 4 ohm, ported. Drivers and
        // ports as the 7115, four-inch ports, tuned 40 Hz (ESTIMATE). DERIVED: 289 L.
        { .name = "Brit DBS", .description = "2x15 ported", .driverCount = 2, .driver = &bass15, .positions = dbsTwo.data(),
          .baffleWidthM = 0.698f, .baffleHeightM = 1.0f, .depthM = 0.489f, .boxVolumeLitres = 289.1f, .tuningHz = 40.0f,
          .grilleDepthM = 0.022f, .levelTrimDb = -0.5f, .portCount = 2, .portDiameterM = 0.102f, .portPositions = dbsTwoPorts.data(),
          .material = birch18, .inspiredBy = "Marshall DBS 7215" },

        // Marshall DBS 7410. PUBLISHED: 698 H x 698 W x 380 D mm, 800 W, 4 ohm, ported, with a horn
        // (not modelled). The Legend B102 stands in for Marshall's tens (ESTIMATE), tuned 50 Hz
        // through two 9 cm front ports (ESTIMATE). DERIVED: 151 L.
        { .name = "Brit DBS", .description = "4x10 ported", .driverCount = 4, .driver = &legendB102, .positions = dbsFour.data(),
          .baffleWidthM = 0.698f, .baffleHeightM = 0.698f, .depthM = 0.38f, .boxVolumeLitres = 150.8f, .tuningHz = 50.0f,
          .grilleDepthM = 0.022f, .levelTrimDb = 2.0f, .portCount = 2, .portDiameterM = 0.09f, .portPositions = dbsFourPorts.data(),
          .material = birch18, .inspiredBy = "Marshall DBS 7410" },

        // Ampeg SVT-410HLF. PUBLISHED: 24 W x 30 H x 19 D in (retailers), 15 mm poplar ply, four
        // custom Eminence tens and a 1 in horn (not modelled), "3-hole front port", 500 W, 4 ohm
        // (Ampeg's Classic Series chart). Ampeg's tens are unnamed; Eminence's Legend BP102 stands
        // in (ESTIMATE). Tuned 45 Hz (ESTIMATE, from the Heritage 410HLF's published 48 Hz bottom),
        // the three ports 8 cm across (ESTIMATE). DERIVED: 192 L.
        { .name = "US SV", .description = "4x10 ported", .driverCount = 4, .driver = &legendBP102, .positions = svtFour.data(),
          .baffleWidthM = 0.61f, .baffleHeightM = 0.762f, .depthM = 0.483f, .boxVolumeLitres = 192.3f, .tuningHz = 45.0f,
          .grilleDepthM = 0.022f, .levelTrimDb = 0.1f, .portCount = 3, .portDiameterM = 0.08f, .portPositions = svtFourPorts.data(),
          .material = poplar15, .inspiredBy = "Ampeg SVT-410HLF" },

        // Ampeg SVT-610HLF. PUBLISHED: 24 W x 40 H x 16 D in (retailers), 15 mm poplar ply, six custom
        // Eminence tens and a horn, 3-hole front port, 600 W, 4 ohm, 53 Hz-18 kHz within 3 dB (the
        // manual). Tuned 50 Hz from that bottom (ESTIMATE). DERIVED: 215 L.
        { .name = "US SV", .description = "6x10 ported", .driverCount = 6, .driver = &legendBP102, .positions = svtSix.data(),
          .baffleWidthM = 0.61f, .baffleHeightM = 1.016f, .depthM = 0.406f, .boxVolumeLitres = 215.0f, .tuningHz = 50.0f,
          .grilleDepthM = 0.022f, .levelTrimDb = 0.3f, .portCount = 3, .portDiameterM = 0.08f, .portPositions = svtSixPorts.data(),
          .material = poplar15, .inspiredBy = "Ampeg SVT-610HLF" },

        // Ampeg SVT-810E. PUBLISHED: 26 W x 48 H x 16 D in (retailers), 15 mm poplar ply, eight
        // custom Eminence tens, sealed -- "each pair of 10" drivers sealed in its own chamber", which
        // gives each cone an eighth of the box, as the model shares one chamber among its cones. The
        // Legend BP102 is Eminence's named replacement for these drivers. DERIVED: 282 L.
        { .name = "US SV", .description = "8x10 sealed", .driverCount = 8, .driver = &legendBP102, .positions = svtEight.data(),
          .baffleWidthM = 0.66f, .baffleHeightM = 1.219f, .depthM = 0.406f, .boxVolumeLitres = 281.7f,
          .grilleDepthM = 0.022f, .levelTrimDb = 1.1f, .material = poplar15, .inspiredBy = "Ampeg SVT-810E" }
    }};

    /** The menu's labels and the host's: the size, then the family, so the sizes line up. */
    inline constexpr std::array<const char*, 17> cabinetNames {
        "1x12 Lemon", "1x12 US Deluxe", "2x12 UK Combo", "2x12 US Twin", "2x12 ZLA VS", "2x12 ZLA Fat",
        "4x12 US Trad", "4x12 US Trad Slant", "4x12 US OS", "4x12 US OS Slant",
        "1x15 Brit DBS", "1x15 MB", "2x15 Brit DBS", "4x10 Brit DBS", "4x10 US SV", "6x10 US SV", "8x10 US SV"
    };

    inline constexpr int numCabinets = (int) cabinets.size();

    // The menu array is what a host shows and what the panel offers, so a table that
    // grew without it growing with it would leave a cabinet nobody could select.
    static_assert ((int) cabinetNames.size() == numCabinets, "one label per cabinet");

    /** The cabinets by name, for the code and the tests that mean one in particular. */
    namespace Preset
    {
        inline constexpr int lemon = 0, usDeluxe = 1, ukCombo = 2, usTwin = 3, zlaVS = 4, zlaFat = 5,
                             usTrad = 6, usTradSlant = 7, usOS = 8, usOSSlant = 9,
                             britDbs115 = 10, mb115 = 11, britDbs215 = 12, britDbs410 = 13,
                             usSv410 = 14, usSv610 = 15, usSv810 = 16;
    }

    /** Where the first bass cabinet is: the menu's second section starts there. */
    inline constexpr int firstBassCabinet = Preset::britDbs115;

    /** A session saved before this table stored an index into the old one -- 1x12, 2x12, 2x12 V,
        4x12, 1x15, 2x15, 4x10, 6x10, 8x10 -- and is brought to the nearest cabinet here. */
    inline int legacyCabinetIndex (int old) noexcept
    {
        constexpr std::array<int, 9> map { 0, 3, 4, 6, 10, 12, 14, 15, 16 };
        return map[(size_t) juce::jlimit (0, (int) map.size() - 1, old)];
    }
} // namespace Physics

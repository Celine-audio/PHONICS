#pragma once

#include "Constants.h"

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

namespace Physics
{
    //==============================================================================
    /** A driver, as its datasheet states it plus the two things a datasheet does not.

        `mms`, `fs` and `qts` are the whole of the low-frequency behaviour: from them the
        suspension's compliance and the losses are derived, here, rather than being three
        more numbers that can disagree with each other. `breakupHz` is where the cone
        stops being a piston: the first of eight breakup modes the model rings on top of it
        (`Motor`), the rest above it in the ratios a paper cone's are; `presenceDb` is how far
        they lift the response. `hfRolloffHz` is where its moving mass -- dust cap, coil,
        former -- stops following the signal at all, and the top falls at 24 dB an octave,
        as a guitar speaker's published curve does past its last peak. `le` is the coil's
        inductance at 1 kHz; the model makes it lossy (`Motor`), so it rises with frequency
        more slowly than a pure inductance does. */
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

        /** The speaker these numbers were taken from, for the caption and the model menus. */
        const char* inspiredBy = "";

        /** How far the cone's breakup lifts the presence region over the piston's level, dB: the
            rise a guitar speaker's response curve has from its midrange to its peak, before the
            top falls away. Read off the published curve where there is one (CURVE), estimated
            otherwise. It is what a close microphone on the cap hears as bite. */
        float presenceDb = 4.0f;

        /** What the maker rates it to take, watts: what the coil's heating and the cone's breakup
            running out of travel are scaled by. A 15 W Blue is cooked by a drive a 100 W G12K
            shrugs off, which is the difference people buy them for. */
        float ratedPowerW = 50.0f;

        /** The surround's dip: where the cone's rim, its roll of cloth or paper, moves against the
            cone and takes from it, and by how much. Zero puts it at 0.8 of the first breakup mode,
            two decibels deep (ESTIMATE). */
        float surroundDipHz = 0.0f;
        float surroundDipDb = -2.0f;

        /** The dust cap's notch: where the cap and the cone round it come apart and cancel, the
            cliff at the top of a guitar speaker's curve. Zero puts it at 1.15 times the roll-off,
            ten decibels deep (ESTIMATE). */
        float capNotchHz = 0.0f;
        float capNotchDb = -10.0f;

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
    // The drivers.
    //
    // Where each number comes from, because a model is only as honest as its table. Three
    // kinds of figure are in it, and every entry says which it has:
    //
    //   PUBLISHED  -- on the manufacturer's own datasheet or product page, as printed.
    //   DERIVED    -- worked out from published figures (Cms from Fs and Mms, Rms from Qts).
    //   ESTIMATE   -- not published; chosen to sit with the published figures, and to be
    //                 replaced when a measured value is found.
    //
    // The breakup and roll-off frequencies are never published as such. Where the maker
    // prints a response curve they are read off it (the first breakup peak, and where the
    // top falls away); where it does not they are estimates.
    //
    // Sources, as read on 2026-11-25:
    //   Mesa: store.mesaboogie.com, "Speaker 12" Celestion Vintage 30 UK Made" -- the UK unit.
    //   Celestion: celestion.com/products/vintage-30, /product/g12m-greenback/,
    //     /product/g12m-65-creamback/, /products/g12k-100 -- Fs, Re, sensitivity and the
    //     frequency range only. Celestion does not publish Mms, Qts, Bl, Le or Xmax.
    //   Celestion Blue (the Alnico Blue fitted to the AC30): celestion.com/product/celestion-blue
    //     -- Fs, Re, sensitivity and range, as for the other Celestions.
    //   Jensen: jensentone.com/vintage-ceramic/c12n, /c12k and /c8r -- full Thiele-Small sets.
    //   Eminence: the Legend B102 datasheet (rev. 2005), the Legend BP102 datasheet and the
    //     Legend B15 datasheet (form 96180) -- full Thiele-Small sets and response curves.
    //
    // Sd is a datasheet's where one is published; elsewhere it is the usual effective area
    // of a cone of that size.

    /** The twelve-inch speakers a guitar cabinet can be loaded with.

        Six voices, each with its own moving mass, resonance, damping, excursion and
        breakup: a light cone that rings early, a heavy one that goes lower and stays
        cleaner, a low-damping American one with a bright top. The names are families and
        `inspiredBy` says which speaker the numbers were taken from, for the same reason
        the microphones are named that way. */
    inline constexpr std::array<DriverSpec, 7> speakers
    {{
        // Celestion Vintage 30, UK made (Ipswich), 8 ohm -- the one Mesa fits to its Rectifier
        // cabinets. Celestion also builds the V30 elsewhere; this is the English one. PUBLISHED, and
        // the same on Celestion's page and on Mesa's for the UK unit: Fs 75 Hz, Re 7.3 ohm, 100 dB,
        // 70 Hz-5 kHz, 60 W, a 50 oz ceramic magnet. Breakup and roll-off read off Celestion's 8 ohm
        // curve: a peak at 2-3 kHz and a cliff past 5 kHz. ESTIMATE: Mms, Qts, Le, Bl, Xmax.
        { "Vintage", 0.305f, 0.0455f,
          0.042f, 75.0f, 0.48f, 7.3f, 0.00075f, 15.8f, 0.0012f,
          1700.0f, 3.2f, 5700.0f, 100.0f, "Vintage 30 UK", 8.0f, 60.0f,
          1450.0f, -3.0f, 6000.0f, -18.0f },

        // Celestion G12M Greenback, 8 ohm. PUBLISHED: Fs 75 Hz, Re 6.7 ohm, 98 dB,
        // 75 Hz-5 kHz. ESTIMATE: everything else.
        { "Greenback", 0.305f, 0.0455f,
          0.038f, 75.0f, 0.52f, 6.7f, 0.00060f, 13.5f, 0.0010f,
          1950.0f, 3.6f, 4800.0f, 98.0f, "G12M Greenback", 4.0f, 25.0f },

        // Celestion G12M-65 Creamback, 8 ohm. PUBLISHED: Fs 75 Hz, Re 6.7 ohm, 97 dB,
        // 75 Hz-5 kHz. ESTIMATE: everything else.
        { "Creamback", 0.305f, 0.0455f,
          0.040f, 75.0f, 0.50f, 6.7f, 0.00065f, 14.2f, 0.0011f,
          1850.0f, 3.4f, 5000.0f, 97.0f, "G12M-65 Creamback", 4.0f, 65.0f },

        // Celestion G12K-100, 8 ohm. PUBLISHED: Fs 85 Hz, Re 7.0 ohm, 99 dB. ESTIMATE:
        // everything else.
        { "Stage", 0.305f, 0.0460f,
          0.044f, 85.0f, 0.55f, 7.0f, 0.00070f, 16.5f, 0.0016f,
          1600.0f, 3.0f, 5500.0f, 99.0f, "G12K-100", 3.0f, 100.0f },

        // Jensen C12N, 8 ohm. PUBLISHED, all of it: Fs 113 Hz, Re 6.05 ohm, Le 0.9 mH,
        // Qts 1.02 (Qms 7.52, Qes 1.25), Mms 29.9 g, Sd 490.9 cm2, Bl 10.46 Tm, Xmax 1 mm,
        // 97.7 dB. A Qts over one is a lightly damped cone, and it is why this one rings.
        // ESTIMATE: breakup and roll-off.
        { "American", 0.305f, 0.04909f,
          0.0299f, 113.0f, 1.02f, 6.05f, 0.0009f, 10.46f, 0.0010f,
          2100.0f, 3.8f, 5800.0f, 97.7f, "C12N", 5.0f, 50.0f },

        // Celestion Blue -- the Alnico Blue, "T.530", fitted as standard to the Vox AC30 -- 8 ohm.
        // PUBLISHED: Fs 75 Hz, Re 6.4 ohm, 100 dB, 75 Hz-5 kHz, 15 W. ESTIMATE: Mms, Qts, Le, Bl,
        // Xmax, chosen for what a 15 W alnico twelve is: a light cone, a small excursion, and a
        // breakup bright and early -- the chime is a cone, not an amplifier. Qts 0.50 makes its Qms
        // 3.6, a paper cone's, and an AC30's open-back peak the 45 ohms or so such a cabinet shows;
        // it was 0.62, over the 0.58 its own Mms, Bl and Re give for Qes, which no speaker can be
        // (its suspension's losses came out below nothing, floored, and its peak at a kilohm).
        { "Blue", 0.305f, 0.0455f,
          0.030f, 75.0f, 0.50f, 6.4f, 0.00055f, 12.5f, 0.0008f,
          2300.0f, 3.8f, 5500.0f, 100.0f, "Alnico Blue", 6.0f, 15.0f },

        // Jensen C12K, 8 ohm: the ceramic twelve in Fender's '65 Deluxe Reverb and Twin Reverb
        // reissues. PUBLISHED, all of it: Fs 115 Hz, Re 6.75 ohm, Le 0.84 mH, Qms 16.4, Qes 0.90,
        // Qts 0.82, Mms 33.4 g, Cms 57 um/N, Sd 490.9 cm2, Vas 19.6 L, Bl 13.7 Tm, Xmax 1 mm, 99 dB.
        // ESTIMATE: breakup and roll-off.
        { "Blackface", 0.305f, 0.04909f,
          0.0334f, 115.0f, 0.82f, 6.75f, 0.00084f, 13.7f, 0.0010f,
          2400.0f, 3.6f, 6000.0f, 99.0f, "C12K", 4.0f, 100.0f }
    }};

    /** Eminence Legend B15, 8 ohm, from its datasheet (form 96180). PUBLISHED: Fs 40 Hz,
        Re 6.55 ohm, Le 0.51 mH, Qts 0.45 (Qms 11.44, Qes 0.47), Mms 74 g, Sd 856.34 cm2,
        Bl 16.2 Tm, 102 dB, 48 Hz-4 kHz. The sheet's own figures agree with each other: Fs from
        its Mms and Cms is 40.4 Hz, and Qes from its Mms, Re and Bl is 0.46.

        Xmax is the exception. The sheet prints 0.3 mm (and a Vd of 27 cc worked from it),
        which would put the cone past its linear range at a whisper; the B102, the same series
        on the same sheet layout, prints 3.0 mm. The model takes 3 mm and says so here.

        Breakup and roll-off read off its curve: rising from 1 kHz to a peak at about 3.5 kHz,
        and a cliff just above 4 kHz. */
    inline constexpr DriverSpec bass15
    {
        "Bass 15", 0.381f, 0.085634f,
        0.074f, 40.0f, 0.45f, 6.55f, 0.00051f, 16.2f, 0.0030f,
        1200.0f, 2.5f, 4200.0f, 102.0f, "Legend B15", 8.0f, 300.0f
    };

    /** The ten-inch bass speakers: a cabinet of tens takes whichever is chosen (`physSpeaker10`).

        Eminence Legend B102, 8 ohm, from its datasheet (rev. 2005). PUBLISHED, all of it:
        Fs 48 Hz, Re 6.89 ohm, Le 0.67 mH, Qts 0.39 (Qms 5.31, Qes 0.42), Mms 28 g,
        Sd 344.9 cm2, Bl 11.8 Tm, Xmax 3.0 mm, 93 dB, 44 Hz-4 kHz. Its whizzer cone carries
        the top past the usable range the sheet quotes: the curve dips at 2.5 kHz and holds
        to about 8 kHz before it falls, which is where the breakup and roll-off are read.

        Eminence Legend BP102, 8 ohm, from its datasheet. PUBLISHED, all of it: Fs 35 Hz,
        Re 5.59 ohm, Le 0.83 mH, Qts 0.43 (Qms 5.36, Qes 0.47), Mms 38 g, Sd 334.5 cm2,
        Bl 10 Tm, Xmax 6.2 mm, 91.8 dB, 40 Hz-2 kHz. No whizzer: its curve peaks at 1.6 kHz and
        falls from 2 kHz, 17 dB down by 3 kHz, read as the roll-off. A dark ten.

        Eminence Legend B810, 32 ohm, from eminence.com (read 2026-11-27). PUBLISHED, all of it:
        Fs 52 Hz, Re 27.5 ohm, Le 2.72 mH, Qts 0.65 (Qms 13.91, Qes 0.68), Mms 24 g, Cms 0.39 mm/N,
        Sd 350.1 cm2, Bl 17.7 Tm, Xmax 4.7 mm, 92.7 dB, 49 Hz-5.1 kHz, 150 W, a 2 in coil, paper
        cone, cloth surround. Its own figures agree: Fs from Mms and Cms is 52.0 Hz, Qes from Mms, Re
        and Bl 0.69. Eminence sells it as "a perfect replacement for your 8x10 cabinet": an SVT-810E
        is 4 ohms, or two halves of 8, which is eight 32 ohm tens in parallel, and Ampeg gives the
        cabinet 58 Hz-5 kHz within 3 dB and a 2 in coil, which this is and the BP102 is not.
        CURVE, read off Eminence's plot: flat from 150 Hz to 1.5 kHz, a dip of 4 dB at 2 kHz (the
        surround's), the first breakup a sharp peak at 2.5 kHz, 6 dB over the midrange, a plateau to
        5 kHz and a cliff from 5.6 kHz, 23 dB down by 7 kHz (the roll-off and the cap's notch). */
    inline constexpr std::array<DriverSpec, 3> tens
    {{
        { "Bass 10", 0.254f, 0.03449f,
          0.028f, 48.0f, 0.39f, 6.89f, 0.00067f, 11.8f, 0.0030f,
          2200.0f, 3.0f, 8000.0f, 93.0f, "Legend B102", 1.0f, 200.0f },

        { "Deep 10", 0.254f, 0.03345f,
          0.038f, 35.0f, 0.43f, 5.59f, 0.00083f, 10.0f, 0.0062f,
          1500.0f, 2.6f, 2800.0f, 91.8f, "Legend BP102", 1.0f, 200.0f },

        { "Classic 10", 0.254f, 0.03501f,
          0.024f, 52.0f, 0.65f, 27.5f, 0.00272f, 17.7f, 0.0047f,
          2500.0f, 5.0f, 4800.0f, 92.7f, "Legend B810", 7.0f, 150.0f,
          1950.0f, -8.0f, 6500.0f, -20.0f }
    }};

    inline constexpr int numTens = (int) tens.size();

    /** Jensen C8R, 8 ohm, from jensentone.com. PUBLISHED, all of it: Fs 126 Hz, Re 6.73 ohm,
        Le 0.43 mH, Qts 1.8 (Qms 10.29, Qes 2.18), Mms 9 g, Sd 213.8 cm2, Bl 4.7 Tm,
        Xmax 1 mm, 93 dB. A small, light, barely damped cone: the practice-amp eight. ESTIMATE:
        breakup and roll-off, which Jensen does not plot. */
    inline constexpr DriverSpec guitar8
    {
        "Vintage 8", 0.203f, 0.02138f,
        0.009f, 126.0f, 1.80f, 6.73f, 0.00043f, 4.7f, 0.0010f,
        2500.0f, 3.0f, 6500.0f, 93.0f, "C8R", 3.0f, 25.0f
    };

    inline constexpr int numSpeakers = (int) speakers.size();

    //==============================================================================
    // Speaker sizes, which is what the cab builder lays out.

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

    /** How many models a size offers: the twelve and the ten have a choice, the eight and the
        fifteen are the one driver the model has for that size. */
    inline int modelsForSize (int size) noexcept
    {
        return size == size12 ? numSpeakers : size == size10 ? numTens : 1;
    }

    /** The driver a size class runs: the chosen twelve-inch, the chosen ten, or the one model there is. */
    inline const DriverSpec& driverForSize (int size, int twelveInchChoice, int tenInchChoice = 0) noexcept
    {
        switch (size)
        {
            case size8:  return guitar8;
            case size10: return tens[(size_t) juce::jlimit (0, numTens - 1, tenInchChoice)];
            case size15: return bass15;
            default:     return speakers[(size_t) juce::jlimit (0, numSpeakers - 1, twelveInchChoice)];
        }
    }

    /** Which entry of its size's table a driver is: the index a preset sets the size's model to. */
    inline int modelIndexOf (const DriverSpec& driver) noexcept
    {
        for (int i = 0; i < numSpeakers; ++i)
            if (&speakers[(size_t) i] == &driver)
                return i;

        for (int i = 0; i < numTens; ++i)
            if (&tens[(size_t) i] == &driver)
                return i;

        return 0;
    }

    //==============================================================================
    /** No two speakers off a line are the same. Four Vintage 30s in a 4x12 differ by a few percent
        in their sensitivity and in where and how hard their cones break up -- which is why an
        engineer goes looking for the best speaker in a cabinet, and why a cabinet of four has
        narrower, messier dips than one speaker four times over. Each place in a cabinet has its
        speaker's own differences, taken from its driver's figures:

        - `sensitivityDb`: its level against the others';
        - `features`: three places in its breakup region, each a share of the driver's first breakup
          mode, where its cone's paper, glue and surround make it a little hotter or a little duller
          than its neighbours, by a decibel or two over a third of an octave -- its own fingerprint,
          so two speakers of the same model summed at a microphone are not one speaker twice;
        - `nodalDegrees`: which way across the cone its modes that go round it sit (`Motor`), since a
          real cone is never perfectly even and they settle where it is least so.

        ESTIMATES, of the spread a guitar speaker's production has: half a decibel of sensitivity,
        two or three decibels peak to peak in narrow bands above breakup, where production-line
        measurements of one model scatter the most. A size with one cone in the cabinet takes none
        of it -- that one speaker is the published curve -- and a size with several has the spread
        taken about its own mean, so the cabinet as a whole is still that curve. */
    struct ConeFeature
    {
        float ratio = 1.5f;
        float db = 0.0f;
    };

    struct ConeSpread
    {
        float sensitivityDb = 0.0f;
        std::array<ConeFeature, 3> features {};
        float nodalDegrees = 0.0f;
    };

    /** The width of each speaker's own features, as a filter's Q: about a third of an octave. */
    inline constexpr float coneFeatureQ = 4.0f;

    inline constexpr std::array<ConeSpread, 8> coneSpread {{
        {  0.3f, {{ { 0.85f,  1.2f }, { 1.60f, -1.8f }, { 2.90f,  1.6f } }},  20.0f },
        { -0.4f, {{ { 1.05f, -1.0f }, { 2.10f,  1.9f }, { 3.40f, -1.5f } }}, 110.0f },
        {  0.1f, {{ { 0.95f,  0.8f }, { 1.30f, -1.4f }, { 2.50f,  2.0f } }},  65.0f },
        { -0.2f, {{ { 1.20f, -1.6f }, { 2.60f,  1.3f }, { 3.10f, -1.1f } }}, 160.0f },
        {  0.4f, {{ { 0.80f, -0.9f }, { 1.80f,  1.7f }, { 2.25f, -1.9f } }},  35.0f },
        { -0.1f, {{ { 1.10f,  1.5f }, { 1.45f, -1.2f }, { 3.60f,  1.4f } }}, 135.0f },
        { -0.3f, {{ { 0.90f, -1.3f }, { 2.30f, -1.6f }, { 2.75f,  1.8f } }},  80.0f },
        {  0.2f, {{ { 1.35f,  1.1f }, { 1.70f,  1.5f }, { 3.25f, -1.7f } }},   5.0f }
    }};
} // namespace Physics

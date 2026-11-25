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
} // namespace Physics

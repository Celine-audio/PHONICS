#pragma once

#include "Cabinets.h"

namespace Physics
{
    //==============================================================================
    // The cab builder.
    //
    // A cabinet the model runs is a layout: a box of some size with up to eight speakers
    // at positions on its baffle, each of one of four sizes. The presets above are layouts
    // too -- `layoutFor` converts one exactly, volume, port and trim included -- so a
    // preset and the same box built by hand are the same model.


    inline constexpr int maxLayoutDrivers = 8;

    struct LayoutDriver
    {
        int size = size12;
        float x = 0.0f;   // metres from the baffle's centre, right positive
        float y = 0.0f;   // metres from the baffle's centre, up positive

        bool operator== (const LayoutDriver& o) const noexcept { return size == o.size && juce::exactlyEqual (x, o.x) && juce::exactlyEqual (y, o.y); }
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
            using juce::exactlyEqual;

            if (! exactlyEqual (widthM, o.widthM) || ! exactlyEqual (heightM, o.heightM) || ! exactlyEqual (depthM, o.depthM)
                || ! exactlyEqual (boxLitres, o.boxLitres) || ! exactlyEqual (tuningHz, o.tuningHz)
                || ! exactlyEqual (grilleDepthM, o.grilleDepthM) || ! exactlyEqual (openBack, o.openBack)
                || ! exactlyEqual (levelTrimDb, o.levelTrimDb) || count != o.count)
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

    /** The cab builder's rules: sizes in range, the box inside its limits, every cone on
        the baffle, and nothing non-finite. A pure function, so the tests can hold any
        layout to it and a session read from disk can be trusted after it. */
    inline CabinetLayout constrain (CabinetLayout layout) noexcept
    {
        const auto finite = [] (float v, float fallback) { return std::isfinite (v) ? v : fallback; };

        layout.widthM = juce::jlimit (minWidthM, maxWidthM, finite (layout.widthM, 0.60f));
        layout.heightM = juce::jlimit (minHeightM, maxHeightM, finite (layout.heightM, 0.55f));
        layout.depthM = juce::jlimit (minDepthM, maxDepthM, finite (layout.depthM, 0.30f));
        layout.boxLitres = juce::jlimit (5.0f, 600.0f,
                                         finite (layout.boxLitres, internalLitres (layout.widthM, layout.heightM, layout.depthM)));
        layout.tuningHz = juce::jlimit (0.0f, 120.0f, finite (layout.tuningHz, 0.0f));
        layout.grilleDepthM = juce::jlimit (0.005f, 0.04f, finite (layout.grilleDepthM, 0.02f));
        layout.openBack = juce::jlimit (0.05f, 1.0f, finite (layout.openBack, 0.4f));
        layout.levelTrimDb = juce::jlimit (-12.0f, 12.0f, finite (layout.levelTrimDb, 0.0f));
        layout.count = juce::jlimit (0, maxLayoutDrivers, layout.count);

        for (int i = 0; i < layout.count; ++i)
        {
            auto& d = layout.drivers[(size_t) i];
            d.size = juce::jlimit (0, numSizes - 1, d.size);

            // On the baffle: a cone hanging off the edge is not a cone in this box.
            const auto radius = 0.5f * sizeDiametersM[(size_t) d.size];
            const auto halfW = juce::jmax (0.0f, 0.5f * layout.widthM - radius);
            const auto halfH = juce::jmax (0.0f, 0.5f * layout.heightM - radius);
            d.x = juce::jlimit (-halfW, halfW, finite (d.x, 0.0f));
            d.y = juce::jlimit (-halfH, halfH, finite (d.y, 0.0f));
        }

        for (int i = layout.count; i < maxLayoutDrivers; ++i)
            layout.drivers[(size_t) i] = {};

        return layout;
    }
} // namespace Physics

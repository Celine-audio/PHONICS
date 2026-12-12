#pragma once

#include "Cabinets.h"

#include <complex>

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

        /** Whether this speaker is bolted to the back of the baffle (true: recessed behind the
            board's cutout tunnel) or front-loaded flush on the baffle (false). */
        bool rearMounted = true;

        bool operator== (const LayoutDriver& o) const noexcept
        {
            return size == o.size && juce::exactlyEqual (x, o.x) && juce::exactlyEqual (y, o.y)
                && rearMounted == o.rearMounted;
        }
    };

    /** The limits a built cabinet is held to. The width and height are what the
        microphone's offset parameters can reach (+-40 cm across, +-60 cm up), so the
        capsule can always be put over any cone. */
    inline constexpr float minWidthM = 0.25f, maxWidthM = 0.80f;
    inline constexpr float minHeightM = 0.25f, maxHeightM = 1.20f;
    inline constexpr float minDepthM = 0.20f, maxDepthM = 0.60f;

    /** The air inside a box of these outside dimensions, in litres, for 18 mm panels. A slanted
        front takes a wedge out of the top half: the baffle above the middle leans back by
        `slantDegrees`, so the box loses a triangle of its depth over that half's height. */
    inline float internalLitres (float widthM, float heightM, float depthM, float slantDegrees = 0.0f) noexcept
    {
        constexpr auto panel = 0.018f;
        const auto w = juce::jmax (0.05f, widthM - 2.0f * panel);
        const auto h = juce::jmax (0.05f, heightM - 2.0f * panel);
        const auto d = juce::jmax (0.05f, depthM - 2.0f * panel);
        const auto half = 0.5f * h;
        const auto wedge = 0.5f * half * juce::jmin (d, half * std::tan (juce::degreesToRadians (slantDegrees)));
        return w * (h * d - wedge) * 1000.0f;
    }

    //==============================================================================
    /** A port: a tube or a slot through the box's front or back, which makes the box a
        Helmholtz resonator. Its mouth is at `x`, `y` on the panel it goes through (metres from
        the panel's centre, as a speaker's is), so a microphone hears it from where it is. */
    inline constexpr int maxLayoutPorts = 4;

    struct LayoutPort
    {
        /** 0 a round tube, `widthM` across; 1 a slot `widthM` by `heightM`. */
        int shape = 0;
        float widthM = 0.10f;
        float heightM = 0.05f;
        float lengthM = 0.12f;
        float x = 0.0f;
        float y = 0.0f;

        /** Through the back rather than the front: heard by the room, not by a close microphone. */
        bool rear = false;

        float areaM2() const noexcept
        {
            return shape == 0 ? juce::MathConstants<float>::pi * 0.25f * widthM * widthM : widthM * heightM;
        }

        /** Half its extent across and up the panel, for keeping it on the panel and off the cones. */
        float halfWidth() const noexcept { return 0.5f * widthM; }
        float halfHeight() const noexcept { return shape == 0 ? 0.5f * widthM : 0.5f * heightM; }

        bool operator== (const LayoutPort& o) const noexcept
        {
            using juce::exactlyEqual;
            return shape == o.shape && exactlyEqual (widthM, o.widthM) && exactlyEqual (heightM, o.heightM)
                && exactlyEqual (lengthM, o.lengthM) && exactlyEqual (x, o.x) && exactlyEqual (y, o.y) && rear == o.rear;
        }
    };

    /** The air a port's mouth drags with it beyond the tube's own length, metres: an end
        correction of 0.85 of the equivalent radius for the flanged outer end and 0.61 for the
        free inner one (Beranek, *Acoustics*; Kinsler et al., *Fundamentals of Acoustics*). A slot
        is taken at the radius of the circle with its area. */
    inline float portEffectiveLength (const LayoutPort& port) noexcept
    {
        const auto radius = std::sqrt (port.areaM2() / juce::MathConstants<float>::pi);
        return port.lengthM + 1.46f * radius;
    }

    /** An open back's hole, as the air the cone breathes through: how much of the back it is,
        and the air in it that moves as one -- the board's thickness and its end corrections.

        The hole is a short, wide tube. Its air is a mass, and against the box's spring it makes a
        Helmholtz resonance of its own, at 150 to 250 Hz on a combo: below it the hole shorts the
        spring and the cone sees almost free air -- an open-back cabinet's resonance is near the
        speaker's own -- and above it the air in the hole is too heavy to follow and the box loads
        the cone as a closed one would, until its standing waves and the hole's own radiation take
        over. Neither a resistance across the spring nor a box with no spring at all does that.

        The air that moves with it (ESTIMATES, Ingard's corrections for an orifice): inside, the
        board's thickness and 0.82 of the hole's radius, shrinking to nothing as the hole becomes
        the whole back (`1 - 1.33 sqrt(share)`), since a box open across its whole back is a tube
        that simply goes on; outside, the mouth's radiation -- a mass of 0.71 of the radius in
        parallel with the plane wave's resistance, rho c / A, which below ka of one is a piston's
        `rho c / A (ka)^2 / 2` and above it all of the plane wave's: the hole lets its top out. */
    struct OpenBackHole
    {
        float areaM2 = 0.0f;
        float radiusM = 0.0f;
        float innerLengthM = 0.0f;
        float outerLengthM = 0.0f;

        /** The hole's acoustic impedance at `w` radians a second, Pa s / m^3: the inner mass in
            series with the mouth's radiation. */
        std::complex<float> impedance (float w) const noexcept
        {
            using C = std::complex<float>;
            const auto jw = C (0.0f, w);
            const auto planeWave = airDensity * speedOfSound / areaM2;
            const auto outerMass = jw * (airDensity * outerLengthM / areaM2);
            return jw * (airDensity * innerLengthM / areaM2) + planeWave * outerMass / (planeWave + outerMass);
        }
    };

    inline OpenBackHole openBackHole (float widthM, float heightM, float openBack, float boardM) noexcept
    {
        const auto board = juce::jmax (0.006f, boardM);
        const auto backArea = juce::jmax (0.08f, widthM - 2.0f * board) * juce::jmax (0.08f, heightM - 2.0f * board);
        const auto share = juce::jlimit (0.05f, 1.0f, openBack);

        OpenBackHole hole;
        hole.areaM2 = share * backArea;
        hole.radiusM = std::sqrt (hole.areaM2 / juce::MathConstants<float>::pi);
        hole.innerLengthM = board + 0.82f * hole.radiusM * juce::jmax (0.0f, 1.0f - 1.33f * std::sqrt (share));
        hole.outerLengthM = 0.71f * hole.radiusM;
        return hole;
    }

    /** The Helmholtz tuning of a box of `litres` with these ports, Hz: c / 2pi times the root
        of the ports' summed area-over-length on the volume. Zero ports is a sealed box. */
    inline float portTuningHz (const std::array<LayoutPort, maxLayoutPorts>& ports, int count, float litres) noexcept
    {
        if (count <= 0 || litres <= 0.0f)
            return 0.0f;

        auto conductance = 0.0f;

        for (int i = 0; i < count; ++i)
            conductance += ports[(size_t) i].areaM2() / juce::jmax (0.005f, portEffectiveLength (ports[(size_t) i]));

        return speedOfSound / (2.0f * juce::MathConstants<float>::pi) * std::sqrt (conductance / (litres * 0.001f));
    }

    /** The length of tube that tunes `count` round ports of `diameter` to `hz` in a box of
        `litres`: the tuning solved for the tube, less the ports' end corrections. */
    inline float portLengthFor (float hz, int count, float diameter, float litres) noexcept
    {
        LayoutPort probe;
        probe.widthM = diameter;
        probe.lengthM = 0.0f;

        const auto k = speedOfSound / (2.0f * juce::MathConstants<float>::pi * hz);
        const auto effective = k * k * (float) count * probe.areaM2() / (litres * 0.001f);
        return juce::jmax (0.01f, effective - portEffectiveLength (probe));
    }

    struct CabinetLayout
    {
        float widthM = 0.78f, heightM = 0.78f, depthM = 0.36f;

        /** The air the cones push against. A preset carries its measured volume; a box
            whose dimensions have been edited carries `internalLitres` of them. */
        float boxLitres = 130.0f;

        /** Port tuning, Hz; zero is sealed. Derived from the ports and the volume by
            `constrain` (`portTuningHz`), never set on its own: a tuning is what ports of a size
            in a box of a volume come out to. */
        float tuningHz = 0.0f;

        float grilleDepthM = 0.020f;

        /** How open the back is when it is taken off -- see CabinetSpec::openBack. */
        float openBack = 0.40f;


        int count = 0;
        std::array<LayoutDriver, maxLayoutDrivers> drivers {};

        /** How far the top half of the baffle leans back, degrees: zero is a straight front. The
            slant starts at the baffle's middle, so a speaker above it sits further back and is
            turned up, as on a slanted 4x12. */
        float slantDegrees = 0.0f;

        int portCount = 0;
        std::array<LayoutPort, maxLayoutPorts> ports {};

        /** How high the cabinet's sound leaves from when it stands on the floor, metres: the middle
            of its cones, which is half its height plus their mean place up the baffle. An 8x10's is
            twice a 1x12's, and every reflection and the room microphones' aim are judged from it. */
        float soundHeightM() const noexcept
        {
            auto up = 0.0f;

            for (int i = 0; i < count; ++i)
                up += drivers[(size_t) i].y;

            return 0.5f * heightM + (count > 0 ? up / (float) count : 0.0f);
        }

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
                || count != o.count
                || ! exactlyEqual (slantDegrees, o.slantDegrees) || portCount != o.portCount)
                return false;

            for (int i = 0; i < count; ++i)
                if (! (drivers[(size_t) i] == o.drivers[(size_t) i]))
                    return false;

            for (int i = 0; i < portCount; ++i)
                if (! (ports[(size_t) i] == o.ports[(size_t) i]))
                    return false;

            return true;
        }

        bool operator!= (const CabinetLayout& o) const noexcept { return ! (*this == o); }
    };

    /** Whether two cabinets are made of the same things -- the same number of speakers, each the
        same size, and the same ports, each the same shape on the same panel -- and differ only in
        numbers: sizes, places, lengths, the slant, how open the back is. The model walks between
        two such cabinets as it walks a knob; between any others it fades and rebuilds. */
    inline bool sameMakeUp (const CabinetLayout& a, const CabinetLayout& b) noexcept
    {
        if (a.count != b.count || a.portCount != b.portCount || (a.tuningHz > 0.0f) != (b.tuningHz > 0.0f))
            return false;

        for (int i = 0; i < a.count; ++i)
            if (a.drivers[(size_t) i].size != b.drivers[(size_t) i].size)
                return false;

        for (int i = 0; i < a.portCount; ++i)
            if (a.ports[(size_t) i].shape != b.ports[(size_t) i].shape || a.ports[(size_t) i].rear != b.ports[(size_t) i].rear)
                return false;

        return true;
    }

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
        layout.count = juce::jlimit (0, maxLayoutDrivers, cabinet.driverCount);
        layout.slantDegrees = cabinet.slantDegrees;

        const auto size = sizeOf (*cabinet.driver);

        for (int i = 0; i < layout.count; ++i)
            layout.drivers[(size_t) i] = { size, cabinet.positions[i].x, cabinet.positions[i].y, cabinet.rearMounted };

        // The ports, at the length that tunes this box to the preset's tuning.
        if (cabinet.tuningHz > 0.0f && cabinet.portCount > 0 && cabinet.portPositions != nullptr)
        {
            layout.portCount = juce::jmin (maxLayoutPorts, cabinet.portCount);
            const auto length = portLengthFor (cabinet.tuningHz, layout.portCount, cabinet.portDiameterM, cabinet.boxVolumeLitres);

            for (int i = 0; i < layout.portCount; ++i)
            {
                auto& port = layout.ports[(size_t) i];
                port.shape = 0;
                port.widthM = cabinet.portDiameterM;
                port.lengthM = length;
                port.x = cabinet.portPositions[i].x;
                port.y = cabinet.portPositions[i].y;
                port.rear = cabinet.portsRear;
            }

            // What those ports come out to, as `constrain` would say it, so a preset held to the
            // builder's rules is the preset.
            layout.tuningHz = portTuningHz (layout.ports, layout.portCount, layout.boxLitres);
        }

        return layout;
    }

    inline CabinetLayout layoutFor (int cabinetIndex) noexcept
    {
        return layoutFor (cabinets[(size_t) juce::jlimit (0, numCabinets - 1, cabinetIndex)]);
    }

    /** The limits a port is held to: a bore or slot a cabinet maker would cut, and a tube no
        shorter than the panel it goes through. */
    inline constexpr float minPortWidthM = 0.03f, maxPortWidthM = 0.30f;
    inline constexpr float minPortHeightM = 0.01f, maxPortHeightM = 0.15f;
    inline constexpr float minPortLengthM = 0.018f, maxPortLengthM = 0.50f;

    /** The gap kept between a cone's rim and anything else on the baffle, metres. */
    inline constexpr float baffleClearanceM = 0.01f;

    /** Whether this port can be where it is in this layout, ignoring port `except`: on its
        panel, clear of the other ports on that panel, and -- in the front -- clear of every
        cone. */
    inline bool portFits (const CabinetLayout& layout, const LayoutPort& port, int except) noexcept
    {
        constexpr auto slack = 1.0e-4f;

        if (std::abs (port.x) + port.halfWidth() > 0.5f * layout.widthM + slack
            || std::abs (port.y) + port.halfHeight() > 0.5f * layout.heightM + slack)
            return false;

        // Rectangles against rectangles and circles: a round port is taken as its square, which
        // keeps a little more clearance at the corners and never less.
        for (int i = 0; i < layout.portCount; ++i)
        {
            const auto& other = layout.ports[(size_t) i];

            if (i == except || other.rear != port.rear)
                continue;

            if (std::abs (port.x - other.x) < port.halfWidth() + other.halfWidth() + baffleClearanceM - slack
                && std::abs (port.y - other.y) < port.halfHeight() + other.halfHeight() + baffleClearanceM - slack)
                return false;
        }

        if (! port.rear)
        {
            for (int i = 0; i < layout.count; ++i)
            {
                const auto& cone = layout.drivers[(size_t) i];
                const auto r = 0.5f * sizeDiametersM[(size_t) cone.size] + baffleClearanceM;
                const auto nearestX = juce::jlimit (port.x - port.halfWidth(), port.x + port.halfWidth(), cone.x);
                const auto nearestY = juce::jlimit (port.y - port.halfHeight(), port.y + port.halfHeight(), cone.y);

                if (std::hypot (cone.x - nearestX, cone.y - nearestY) < r - slack)
                    return false;
            }
        }

        return true;
    }

    /** Whether a cone of `size` at `x`, `y` clears the front ports. */
    inline bool clearOfPorts (const CabinetLayout& layout, int size, float x, float y) noexcept
    {
        const auto r = 0.5f * sizeDiametersM[(size_t) juce::jlimit (0, numSizes - 1, size)] + baffleClearanceM;

        for (int i = 0; i < layout.portCount; ++i)
        {
            const auto& port = layout.ports[(size_t) i];

            if (port.rear)
                continue;

            const auto nearestX = juce::jlimit (port.x - port.halfWidth(), port.x + port.halfWidth(), x);
            const auto nearestY = juce::jlimit (port.y - port.halfHeight(), port.y + port.halfHeight(), y);

            if (std::hypot (x - nearestX, y - nearestY) < r - 1.0e-4f)
                return false;
        }

        return true;
    }

    /** The steepest slanted front the builder makes, degrees. */
    inline constexpr float maxSlantDegrees = 20.0f;

    /** How far back a point of the baffle `y` metres from its middle is set by the slant, and
        the slant's angle in radians, for a speaker or a port on the front. Below the middle
        the front is straight and the answer is exactly zero. */
    inline float slantSetbackM (const CabinetLayout& layout, float y) noexcept
    {
        if (layout.slantDegrees <= 0.0f || y <= 0.0f)
            return 0.0f;

        return y * std::tan (juce::degreesToRadians (layout.slantDegrees));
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
        layout.slantDegrees = juce::jlimit (0.0f, maxSlantDegrees, finite (layout.slantDegrees, 0.0f));
        layout.boxLitres = juce::jlimit (5.0f, 600.0f,
                                         finite (layout.boxLitres, internalLitres (layout.widthM, layout.heightM, layout.depthM,
                                                                                   layout.slantDegrees)));
        layout.grilleDepthM = juce::jlimit (0.005f, 0.04f, finite (layout.grilleDepthM, 0.02f));
        layout.openBack = juce::jlimit (0.05f, 1.0f, finite (layout.openBack, 0.4f));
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

        // The ports: each a legal size, on its panel. One that overlaps a cone or another port is
        // dropped rather than moved, because there is no telling where it was meant to go.
        const auto requested = layout.ports;
        const auto requestedCount = juce::jlimit (0, maxLayoutPorts, layout.portCount);
        layout.portCount = 0;
        layout.ports = {};

        for (int i = 0; i < requestedCount; ++i)
        {
            auto port = requested[(size_t) i];
            port.shape = juce::jlimit (0, 1, port.shape);
            port.widthM = juce::jlimit (minPortWidthM, juce::jmin (maxPortWidthM, layout.widthM - 0.04f), finite (port.widthM, 0.10f));
            port.heightM = juce::jlimit (minPortHeightM, maxPortHeightM, finite (port.heightM, 0.05f));
            port.lengthM = juce::jlimit (minPortLengthM, juce::jmax (minPortLengthM, juce::jmin (maxPortLengthM, layout.depthM - 0.04f)),
                                         finite (port.lengthM, 0.10f));

            const auto halfW = juce::jmax (0.0f, 0.5f * layout.widthM - port.halfWidth());
            const auto halfH = juce::jmax (0.0f, 0.5f * layout.heightM - port.halfHeight());
            port.x = juce::jlimit (-halfW, halfW, finite (port.x, 0.0f));
            port.y = juce::jlimit (-halfH, halfH, finite (port.y, 0.0f));

            if (portFits (layout, port, -1))
                layout.ports[(size_t) layout.portCount++] = port;
        }

        // The tuning is what the ports come out to in this box: never a number of its own.
        layout.tuningHz = juce::jlimit (0.0f, 200.0f, portTuningHz (layout.ports, layout.portCount, layout.boxLitres));

        return layout;
    }
} // namespace Physics

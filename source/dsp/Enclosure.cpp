#include "Enclosure.h"

#include <algorithm>
#include <cmath>

namespace
{
    /** J1 by its series, enough terms for the arguments a cone and a box's modes make (under ten). */
    float besselJ1 (float x) noexcept
    {
        const auto half = 0.5 * (double) x;
        auto term = half;
        auto sum = term;

        for (int k = 1; k < 24; ++k)
        {
            term *= -(half * half) / ((double) k * (double) (k + 1));
            sum += term;
        }

        return (float) sum;
    }

    /** The mean of a plane wave's cosine over a disc of radius `radius`, for a wavenumber `k`
        across it: 2 J1(ka) / ka. One for a disc small against the wave. */
    float discAverage (float k, float radius) noexcept
    {
        const auto u = k * radius;
        return u < 1.0e-3f ? 1.0f : 2.0f * besselJ1 (u) / u;
    }

    /** The modes are kept under this: above it a cabinet's are dense, damped by the cones and the
        corners, and the cone's own breakup is what is heard. */
    constexpr float highestModeHz = 1500.0f;

    /** A closed box's modes ring with this Q: hard wooden walls and no lining, damped mostly by the
        cones (ESTIMATE). An open back's hole damps them further by what it lets out. */
    constexpr float closedModeQ = 30.0f;
}

void Enclosure::prepare (double sampleRate)
{
    rate = (float) sampleRate;
    dt = 1.0f / rate;

    // A port's tube and its end corrections: under two metres at any rate the plugin runs at.
    auto size = 1;

    while (size < (int) std::ceil (2.0 / Physics::speedOfSound * sampleRate) + 8)
        size <<= 1;

    for (auto& port : ports)
    {
        port.forward.assign ((size_t) size, 0.0f);
        port.backward.assign ((size_t) size, 0.0f);
    }

    ringMask = size - 1;
    reset();
}

void Enclosure::reset() noexcept
{
    springPressure = 0.0f;
    baffle = side = 0.0f;
    hole.flow = hole.outerFlow = hole.lastFlow = hole.radiation = 0.0f;

    for (auto& mode : modes)
        mode.pressure = mode.auxiliary = 0.0f;

    for (auto& port : ports)
    {
        std::fill (port.forward.begin(), port.forward.end(), 0.0f);
        std::fill (port.backward.begin(), port.backward.end(), 0.0f);
        port.write = 0;
        port.lossState = port.innerState = port.lastOut = port.lastFlow = port.inflow = port.radiation = 0.0f;
        port.noiseState = 0.0f;
        port.noiseSeed = 0x9e3779b9u + (juce::uint32) (&port - ports.data());
        port.delay = port.targetDelay;
    }
}

void Enclosure::build (const Physics::CabinetLayout& layout, const Physics::MaterialSpec& material,
                       const std::array<const Physics::DriverSpec*, numSizes>& driverOfSize,
                       bool backOff, double sampleRate) noexcept
{
    derive (layout, material, driverOfSize, backOff, sampleRate, true);
    reset();
}

void Enclosure::retune (const Physics::CabinetLayout& layout, const Physics::MaterialSpec& material,
                        const std::array<const Physics::DriverSpec*, numSizes>& driverOfSize,
                        bool backOff, double sampleRate) noexcept
{
    // The same modes, moved: the air carries on, and a changed frequency is a changed spring under
    // a moving mass, not a restart. Which modes there are is chosen again at the next build.
    derive (layout, material, driverOfSize, backOff, sampleRate, false);
}

void Enclosure::derive (const Physics::CabinetLayout& layout, const Physics::MaterialSpec& material,
                        const std::array<const Physics::DriverSpec*, numSizes>& driverOfSize,
                        bool backOff, double sampleRate, bool chooseModes) noexcept
{
    rate = (float) sampleRate;
    dt = 1.0f / rate;

    const auto volume = juce::jmax (1.0e-3f, layout.boxLitres * 0.001f);
    const auto rhoC2 = Physics::airDensity * Physics::speedOfSound * Physics::speedOfSound;
    compliance = volume / rhoC2;

    cones = 0;

    for (int s = 0; s < numSizes; ++s)
    {
        conesOfSize[(size_t) s] = driverOfSize[(size_t) s] != nullptr ? layout.conesOfSize (s) : 0;
        cones += conesOfSize[(size_t) s];
    }

    // The inside: the outside less a board each side.
    const auto board = juce::jmax (0.006f, material.thicknessM);
    const auto width = juce::jmax (0.08f, layout.widthM - 2.0f * board);
    const auto height = juce::jmax (0.08f, layout.heightM - 2.0f * board);
    const auto depth = juce::jmax (0.06f, layout.depthM - 2.0f * board);

    struct Candidate { int l, m, n; float hz; };

    // The box's own standing waves are a closed box's, the back a wall, whether or not part of it is
    // missing: the hole is not a change of the box's shape but an opening in it, which draws on the
    // modes where it is as a port does -- the pressure at the back is let out, so the modes along the
    // depth are pulled down towards the quarter-waves of a box with no back, and damped by what the
    // hole radiates, in proportion to how much of the back it is. Building them as quarter-waves
    // outright, as this did, was a box with no back at any openness, with the spring kept as well.
    const auto frequencyOf = [&] (int l, int m, int n)
    {
        const auto kx = (float) l / width, ky = (float) m / height, kz = (float) n / depth;
        return 0.5f * Physics::speedOfSound * std::sqrt (kx * kx + ky * ky + kz * kz);
    };

    // A build takes the lowest modes under the limit, by frequency; a retune keeps those it has.
    std::array<Candidate, 343> candidates {};
    auto found = 0;

    if (chooseModes)
    {
        for (int l = 0; l < 7; ++l)
            for (int m = 0; m < 7; ++m)
                for (int n = 0; n < 7; ++n)
                {
                    const auto hz = frequencyOf (l, m, n);

                    if (l + m + n > 0 && hz < highestModeHz)
                        candidates[(size_t) found++] = { l, m, n, hz };
                }

        std::sort (candidates.begin(), candidates.begin() + found, [] (const Candidate& a, const Candidate& b) { return a.hz < b.hz; });
        modeCount = juce::jmin (maxModes, found);
    }
    else
    {
        for (int i = 0; i < modeCount; ++i)
        {
            const auto& mode = modes[(size_t) i];
            // Held where the integrator is stable and the build would have kept it: a box shrunk to
            // a third while it plays would otherwise take its modes to 4.5 kHz.
            candidates[(size_t) i] = { mode.l, mode.m, mode.n,
                                       juce::jmin (frequencyOf (mode.l, mode.m, mode.n), juce::jmin (2.0f * highestModeHz, 0.15f * rate)) };
        }
    }

    // The openings the box breathes through: its ports, or with the back off the hole and nothing
    // else (a port is the air in a tube against the air the box holds, and with the back off the
    // hole is most of what lets it out). Each is an area, the air in it that moves as one, and where
    // its inner mouth is; the hole is wide, so the modes are averaged over its face.
    struct Opening { float area = 0.0f, effective = 0.0f, x = 0.0f, y = 0.0f, inside = 0.0f, radius = 0.0f; };
    std::array<Opening, maxPorts> openings {};
    portCount = backOff ? 1 : juce::jlimit (0, maxPorts, layout.portCount);

    holeOpen = backOff;
    const auto opening = Physics::openBackHole (layout.widthM, layout.heightM, layout.openBack, material.thicknessM);

    if (backOff)
        openings[0] = { opening.areaM2, opening.innerLengthM + opening.outerLengthM, 0.0f, 0.0f, depth, opening.radiusM };
    else
    {
        for (int p = 0; p < portCount; ++p)
        {
            const auto& port = layout.ports[(size_t) p];
            openings[(size_t) p] = { port.areaM2(), Physics::portEffectiveLength (port), port.x, port.y,
                                     juce::jlimit (0.0f, depth, port.rear ? depth - port.lengthM : port.lengthM), 0.0f };
        }
    }

    // Where each cone's back is: on the baffle's plane, a little inside it.
    const auto coneShape = [&] (const Candidate& c, float x, float y, float z, float radius)
    {
        const auto kx = juce::MathConstants<float>::pi * (float) c.l / width;
        const auto ky = juce::MathConstants<float>::pi * (float) c.m / height;
        const auto kz = juce::MathConstants<float>::pi * (float) c.n / depth;
        const auto across = std::sqrt (kx * kx + ky * ky);
        return std::cos (kx * (x + 0.5f * width)) * std::cos (ky * (y + 0.5f * height)) * std::cos (kz * z)
             * discAverage (across, radius);
    };

    for (int i = 0; i < modeCount; ++i)
    {
        const auto& c = candidates[(size_t) i];
        auto& mode = modes[(size_t) i];

        mode.l = c.l;
        mode.m = c.m;
        mode.n = c.n;
        mode.hz = c.hz;
        const auto omega = Dsp::twoPi * c.hz;
        mode.omegaSquared = omega * omega;
        mode.damping = omega / closedModeQ;

        const auto norm = (c.l > 0 ? 0.5f : 1.0f) * (c.m > 0 ? 0.5f : 1.0f) * (c.n > 0 ? 0.5f : 1.0f);
        mode.coupling = rhoC2 / (volume * norm);

        mode.shapeOnSize = {};
        mode.meanOnSize = {};

        for (int d = 0; d < layout.count; ++d)
        {
            const auto& cone = layout.drivers[(size_t) d];
            const auto size = juce::jlimit (0, numSizes - 1, cone.size);
            const auto* spec = driverOfSize[(size_t) size];

            if (spec == nullptr)
                continue;

            const auto radius = std::sqrt (spec->sd / juce::MathConstants<float>::pi);
            const auto z = Physics::slantSetbackM (layout, cone.y) + 0.065f * spec->diameterM;
            mode.shapeOnSize[(size_t) size] += coneShape (c, cone.x, cone.y, z, radius);
        }

        for (int s = 0; s < numSizes; ++s)
            if (conesOfSize[(size_t) s] > 0)
                mode.meanOnSize[(size_t) s] = mode.shapeOnSize[(size_t) s] / (float) conesOfSize[(size_t) s];

        // The baffle (z = 0) averages to nothing but for the modes along the depth; a side (x = 0)
        // to nothing but for those with no half-wave up it or along it.
        mode.onBaffle = (c.l == 0 && c.m == 0) ? 1.0f : 0.0f;
        mode.onSide = (c.m == 0 && c.n == 0) ? 1.0f : 0.0f;

        for (int p = 0; p < maxPorts; ++p)
        {
            const auto& at = openings[(size_t) p];
            mode.shapeAtPort[(size_t) p] = p < portCount ? coneShape (c, at.x, at.y, at.inside, at.radius) : 0.0f;
        }
    }

    // The chuff's noise: a rush, its top let go above a couple of kilohertz.
    chuffLowPass = Dsp::onePoleCoefficient (2500.0f, sampleRate);

    // The openings, as tubes: their delay is their effective length, the tube and its end corrections.

    for (int p = 0; p < maxPorts; ++p)
    {
        auto& port = ports[(size_t) p];

        if (p >= portCount || backOff)
        {
            port.area = 0.0f;
            continue;
        }

        port.area = openings[(size_t) p].area;

        // The air just inside the inner mouth that moves with the port is in its end correction
        // (`portEffectiveLength`), and the modes, below their frequencies, are a mass on the mouth
        // too -- part of that same air, which a few modes give a share of. Counted twice it tuned
        // the box 15 to 20% low; their share comes off the tube, so the tuning is the builder's.
        //
        // Every port moves its air at the Helmholtz tuning, each in proportion to its conductance, so
        // the mass a port's mouth feels is the modes' share from all of them, not its own alone.
        const auto conductanceOf = [&openings] (int q)
        {
            const auto& other = openings[(size_t) q];
            return other.area / juce::jmax (0.005f, other.effective);
        };

        auto modalMass = 0.0f;

        for (int m = 0; m < modeCount; ++m)
        {
            auto together = 0.0f;

            for (int q = 0; q < portCount; ++q)
                together += modes[(size_t) m].shapeAtPort[(size_t) q] * conductanceOf (q) / conductanceOf (p);

            modalMass += modes[(size_t) m].coupling * modes[(size_t) m].shapeAtPort[(size_t) p] * together
                       / modes[(size_t) m].omegaSquared;
        }

        const auto effective = openings[(size_t) p].effective;
        const auto length = juce::jmax (0.5f * effective, effective - modalMass * port.area / Physics::airDensity);

        // The mouths' corners: ka of 0.7 for the flanged outer one, of one for the inner one in the box.
        const auto mouth = std::sqrt (port.area / juce::MathConstants<float>::pi);
        const auto kaOneHz = Physics::speedOfSound / (Dsp::twoPi * mouth);
        port.endLowPass = Dsp::onePoleCoefficient (juce::jlimit (300.0f, 20000.0f, 0.7071f * kaOneHz), sampleRate);
        port.innerLowPass = Dsp::onePoleCoefficient (juce::jlimit (300.0f, 20000.0f, kaOneHz), sampleRate);

        // The tube's delay each way is its length, less what the line adds of its own: a sample (a
        // read is of what was written before this one) and half of each mouth's low-pass's delay,
        // (1 - a) / a samples, which a round trip crosses once each. Left in, the tube was a sixth
        // longer than it is, and a longer tube is more air to move: the tuning came out 10% low.
        const auto delayOf = [] (float a) { return (1.0f - a) / juce::jmax (1.0e-3f, a); };
        const auto endDelay = delayOf (port.endLowPass) + delayOf (port.innerLowPass);
        port.targetDelay = juce::jlimit (1.0f, (float) ringMask - 4.0f,
                                         length / Physics::speedOfSound * rate - 1.0f - 0.5f * endDelay);
    }

    // The hole, when the back is off. The modes are a mass at its inner mouth too, below their
    // frequencies, as they are at a port's: their share comes off the inner air, which is that same
    // air, so the hole's resonance against the spring is where its geometry puts it.
    if (backOff)
    {
        auto modalMass = 0.0f;

        for (int m = 0; m < modeCount; ++m)
            modalMass += modes[(size_t) m].coupling * modes[(size_t) m].shapeAtPort[0] * modes[(size_t) m].shapeAtPort[0]
                       / modes[(size_t) m].omegaSquared;

        const auto inner = juce::jmax (juce::jmax (0.006f, material.thicknessM),
                                       opening.innerLengthM - modalMass * opening.areaM2 / Physics::airDensity);
        hole.mass = Physics::airDensity * inner / opening.areaM2;
        hole.resistance = Physics::airDensity * Physics::speedOfSound / opening.areaM2;
        hole.outerRate = dt * Physics::speedOfSound / juce::jmax (1.0e-3f, opening.outerLengthM);
    }
}

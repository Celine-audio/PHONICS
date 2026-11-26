#pragma once

#include "Biquad.h"
#include "DelayRead.h"
#include "DspMath.h"
#include "physics/CabinetLayout.h"

#include <array>
#include <vector>

/**
    One speaker size's motor: the coil, the cone, the air in the box and the port.

    Every cone of a size is the same driver driven by the same voltage, so it has the same
    motion and differs only in where it is. A size is therefore integrated once, here, and
    its pressure written into a ring that every cone of that size reads at its own delay.
    A cabinet that mixes sizes runs one of these per size present; a 4x12 runs one.

    `step` is the whole per-sample cost: the coil's circuit against the back-EMF, the
    mechanical system with Klippel's two non-linear curves, the box and the port, the
    five breakup modes and the cone's mass roll-off.
*/
class Motor
{
public:
    /** The cone as a surface, in three zones: the cap, an inner ring and an outer ring, by radius
        out to 30%, 70% and the whole of it -- 9%, 40% and 51% of its area -- each set back from
        the rim by its share of the cone's depth. Each zone moves in two ways.

        **As a piston**, which above breakup the cone stops being: the outer ring stops following
        the coil at the first mode, the inner one two octaves above it, and the middle carries
        what they no longer do.

        **In its breakup modes**, each a radial standing wave across the cone with its own nodal
        circles (`modeShape`): one zone of the cone moving out while the next moves in, by
        different amounts for each mode. Summed over the cone, area for area, a mode's shape is
        exactly its piston share, so the far field -- the speaker's published curve -- is
        untouched; close up, a capsule over the outer ring hears the modes that ring moves in,
        with their own signs, and the cap no longer carries the whole of the top. */
    struct Zones
    {
        static constexpr int count = 3;
        static constexpr int cap = 0, inner = 1, outer = 2;

        static constexpr std::array<float, count> share { 0.09f, 0.40f, 0.51f };
        static constexpr std::array<float, count> innerRadius { 0.0f, 0.3f, 0.7f };
        static constexpr std::array<float, count> outerRadius { 0.3f, 0.7f, 1.0f };

        /** How far behind the rim each zone sits, as a share of the cone's depth. */
        static constexpr std::array<float, count> recess { 0.8f, 0.5f, 0.15f };

        /** Where the two rings stop following the coil, as multiples of the first breakup mode. */
        static constexpr std::array<float, 2> corner { 4.0f, 1.0f };

        /** A cone's rim-to-cap depth, as a share of its size (ESTIMATE: a guitar or bass cone's is
            about an eighth). */
        static constexpr float depthOfDiameter = 0.13f;

        /** The breakup modes' radial shapes: a free-edged disc's axisymmetric modes, J0(beta r / a)
            with beta at J1's zeros (3.83, 7.02, 10.17, 13.32, 16.47), each averaged over the three
            zones, its area-weighted mean taken out and scaled to an RMS of one -- so they sum to
            nothing across the cone. `modeSpread` says how much of a mode's motion is this shape
            rather than the piston's (ESTIMATE, set against Celestion's own close-miked Vintage 30
            IRs across the cone). */
        static constexpr std::array<std::array<float, count>, 5> radialShape {{
            {{ 2.292f, 0.594f, -0.870f }},
            {{ 2.113f, -1.093f, 0.485f }},
            {{ 3.118f, -0.540f, -0.126f }},
            {{ -0.677f, 1.224f, -0.840f }},
            {{ -2.639f, -0.399f, 0.779f }}
        }};

        static constexpr float modeSpread = 0.5f;

        static constexpr float modeShape (int mode, int zone) noexcept
        {
            return modeSpread * radialShape[(size_t) mode][(size_t) zone];
        }
    };

    /** A zone's velocity and its integral, `delaySamples` ago, both in the ring's scale. */
    struct ZoneRead
    {
        float velocity = 0.0f;
        float displacement = 0.0f;
    };

    /** Message thread: sizes the ring. Every size gets one, whether or not the cabinet
        has a cone of it, because the cabinet is changed on the audio thread. */
    void prepare (int ringSize);

    /** The motion and the ring, cleared; the constants `build` derived are kept. */
    void reset() noexcept;

    /** Derives the constants for `spec` in this box: its share of the chamber (the box
        divided by every cone in it, whatever their size), the port, and the leak an open
        back is. Zeroes the motion, so it is for a model change, at silence. */
    void build (const Physics::DriverSpec& spec, int conesOfThisSize, int totalCones,
                const Physics::CabinetLayout& layout, bool backOff, double sampleRate) noexcept;

    /** The same box made a little different -- its size, its ports' size, how open its back is --
        with the same speaker and the same number of cones: the constants re-derived, and the
        motion, the cone's filters and the ring kept. For a cabinet being edited while it plays,
        walked a step at a time, so the speaker carries on moving rather than starting again. */
    void retune (const Physics::CabinetLayout& layout, int totalCones, bool backOff, double sampleRate) noexcept;

    /** One sample: drives the cone with `voltage`, writes the pressure it radiates into
        the ring, and raises `peak` to the excursion if it is the highest yet. */
    inline void step (float voltage, float& peak) noexcept;

    /** The pressure one cone of this size radiated on the last sample, at a metre: what the
        room hears of the cabinet, read straight from the ring rather than from any microphone. */
    float radiatedPressure() const noexcept { return ring[(size_t) newest()]; }

    /** The pressure this size's share of the ports radiated on the last sample, at a metre, per
        cone: the air the port pushes out, which is not where the cone is. Zero in a sealed box. */
    float portPressure() const noexcept { return state.portRadiation; }

    /** A cone of this size, `delaySamples` from the capsule. */
    float readCone (float delaySamples) const noexcept
    {
        return Dsp::readLagrange (ring.data(), newest(), ringMask, delaySamples);
    }

    /** A zone's velocity, `delaySamples` ago, scaled as the ring's pressure is -- rho Sd v / 2 pi --
        so that the difference of two reads, times c / Sd, is the pressure a stretch of the zone
        radiates (`PhysicalCabinet::readCones`, the Rayleigh integral); and its integral, which is
        what a pressure-gradient capsule's near field is made of. One read for both: they are
        interleaved in the ring, a pair a sample. */
    ZoneRead readZone (int zone, float delaySamples) const noexcept
    {
        const auto* pairs = zoneRings[(size_t) zone].data();
        const auto position = (float) newest() - delaySamples;
        const auto base = (int) std::floor (position);
        const auto fraction = position - (float) base;
        const auto a = (size_t) (base & ringMask) * 2;
        const auto b = (size_t) ((base + 1) & ringMask) * 2;

        return { pairs[a] + fraction * (pairs[b] - pairs[a]),
                 pairs[a + 1] + fraction * (pairs[b + 1] - pairs[a + 1]) };
    }

    /** The same pressure, read for the rear of the cone, where the top octave is gone. */
    float readRear (float delaySamples) const noexcept
    {
        return Dsp::readLinear (ring.data(), newest(), ringMask, delaySamples);
    }

    int cones() const noexcept { return coneCount; }
    const Physics::DriverSpec* spec() const noexcept { return driverSpec; }
    int ringSize() const noexcept { return (int) ring.size(); }

    /** The chamber's pressure as this motor's cone sees it, pascals. */
    float boxPressure() const noexcept { return state.boxPressure; }

    /** This motor's share of the box, as an acoustic compliance. */
    float boxCompliance() const noexcept { return constants.boxCompliance; }

private:
    int newest() const noexcept { return (write - 1) & ringMask; }

    /** The box's and the port's share of the constants, from the layout: what `retune` changes. */
    void deriveBox (const Physics::DriverSpec& spec, int totalCones, const Physics::CabinetLayout& layout,
                    bool backOff, double sampleRate) noexcept;

    /** What moves, sample to sample. */
    struct State
    {
        float current = 0.0f;
        float velocity = 0.0f;
        float displacement = 0.0f;
        float boxPressure = 0.0f;
        float portVelocity = 0.0f;
        float lastPortVelocity = 0.0f;
        float portRadiation = 0.0f;

        /** The current in the coil's eddy-loss branch (L2, of the L2R2 model). */
        float eddyCurrent = 0.0f;

        /** The coil's plain inductance times its current on the last sample: its flux, which is
            what the circuit carries across a sample when the inductance moves with the coil. */
        float flux = 0.0f;

        /** How far the coil is above the magnet's temperature, kelvin. */
        float coilHeat = 0.0f;

        /** The cone's acceleration low-passed at the inner and the outer ring's corners: the
            piston motion those rings still follow. */
        std::array<float, 2> pistonLow {};

        /** Each zone's pressure, integrated once (its velocity) and twice, and the last sample of
            each, for the trapezoids. */
        std::array<float, 3> zoneVelocity {};
        std::array<float, 3> zoneDisplacement {};
        std::array<float, 3> lastZonePressure {};
        std::array<float, 3> lastZoneVelocity {};
    };

    /** What `build` derives, folded so the sample loop only multiplies. */
    struct Constants
    {
        float dt = 1.0f / 48000.0f;
        float bl = 0.0f;
        float sd = 0.0f;
        float stiffness = 0.0f;
        float resistance = 0.0f;
        float invMassPlusDamping = 0.0f;
        float massOverDt = 0.0f;
        float invDt = 0.0f;

        float boxCompliance = 0.0f;
        float portMass = 0.0f;
        float portResistance = 0.0f;
        float portLeak = 0.0f;       // acoustic conductance of an open back
        float xmax = 0.0012f;

        /** The coil, heating: its cold resistance, how many kelvin a watt holds it above the
            magnet's temperature, how fast it gets there, and copper's coefficient. */
        float coldResistance = 6.7f;
        float kelvinPerWatt = 2.5f;
        float heatCoefficient = 0.0f;

        /** The coil's inductance as it moves (`leSlope`, a share of itself per xmax), the plain
            part's and the eddy branch's inductances, and R2, so both can be re-derived a sample
            at a time. */
        float plainInductance = 0.0f;
        float eddyInductance = 0.0f;
        float eddyResistance = 0.0f;

        /** The cone's flexing running out of room: the breakup's acceleration at which it starts
            to saturate, from the speaker's rated power. */
        float breakupLimit = 1.0e6f;

        /** The integral's step and its leak: a trapezoid, let go below the speaker's range so a
            sample of rounding cannot sit in it for ever. */
        float halfDt = 0.0f;
        float integralLeak = 1.0f;

        /** One-pole coefficients for the inner and the outer ring's corners. */
        std::array<float, 2> zoneCoefficient { 1.0f, 1.0f };
    };

    static constexpr int numModes = 5;

    /** How far the coil's inductance moves, as a share of itself, per xmax of travel into the motor
        (ESTIMATE: a guitar speaker's Le(x) is a fifth or so down at the outward end of its travel,
        and up by as much going in). */
    static constexpr float leSlope = 0.2f;

    /** Copper's resistance, per kelvin, and the most a coil is let rise over its magnet. */
    static constexpr float copperCoefficient = 0.00393f;
    static constexpr float maxCoilHeat = 250.0f;

    /** A smooth limit with a slope of one at nought, saturating towards one: a rational
        approximation of tanh, cheap enough for every sample. */
    static float softLimit (float x) noexcept
    {
        const auto clamped = juce::jlimit (-3.0f, 3.0f, x);
        const auto squared = clamped * clamped;
        return clamped * (27.0f + squared) / (27.0f + 9.0f * squared);
    }

    State state;
    Constants constants;
    /** The top of the cone: a fourth-order low-pass, two sections, so it falls off a cliff above the
        last breakup mode as a real cone does, rather than sloping away. */
    std::array<Dsp::Biquad, 2> coneMassFilter {};

    /** The breakup modes: resonances added to the piston, each a band-pass scaled to its share of
        the presence lift. */
    std::array<Dsp::Biquad, numModes> modes {};
    std::array<float, numModes> modeGains {};

    // Sized in prepare, at a power of two so the read can mask rather than divide.
    std::vector<float> ring;
    /** Each zone's velocity and its integral, interleaved, a pair a sample. */
    std::array<std::vector<float>, Zones::count> zoneRings;

    /** The top of the cone, per zone: the same fourth-order low-pass `coneMassFilter` is. */
    std::array<std::array<Dsp::Biquad, 2>, Zones::count> zoneMassFilter {};
    int ringMask = 0;
    int write = 0;

    int coneCount = 0;
    const Physics::DriverSpec* driverSpec = nullptr;

};

//==============================================================================
inline void Motor::step (float voltage, float& peak) noexcept
{
    auto& s = state;
    const auto& c = constants;

    // Where the coil is in the gap, as a share of its linear travel: the curves below all read it.
    auto normalised = s.displacement / c.xmax;
    normalised = juce::jlimit (-3.0f, 3.0f, normalised);
    const auto squared = normalised * normalised;

    // The coil's inductance moves with it: pushed into the motor it is wrapped in more iron and
    // rises, pulled out it falls (`leSlope`, an ESTIMATE of the usual guitar-speaker curve). Its
    // resistance follows its temperature. Both are re-derived each sample, and the circuit carries
    // the plain inductance's flux, not its current, across the step, so a moving inductance
    // neither makes nor loses energy it should not.
    const auto inductance = juce::jmax (0.3f, 1.0f + leSlope * normalised);
    const auto plain = c.plainInductance * inductance;
    const auto l2 = c.eddyInductance * inductance;
    const auto eddyGain = c.eddyResistance / (1.0f + c.eddyResistance * c.dt / l2);
    const auto resistance = c.coldResistance * (1.0f + copperCoefficient * s.coilHeat);

    // The coil: Re, the plain part of its inductance, and the eddy branch, solved implicitly together
    // against the back-EMF. The branch's voltage then advances its own current.
    const auto backEmf = c.bl * s.velocity;
    const auto coilCurrent = (voltage + s.flux * c.invDt + eddyGain * s.eddyCurrent - backEmf)
                           / (resistance + plain * c.invDt + eddyGain);
    s.current = coilCurrent;
    s.flux = plain * coilCurrent;
    s.eddyCurrent += (c.dt / l2) * (eddyGain * (coilCurrent - s.eddyCurrent));

    // The heat the current leaves in the coil, and the coil warming towards what that much power
    // holds it at -- a few seconds, as a voice coil does. A hot coil is a higher resistance, so the
    // same voltage drives less current: the compression a cranked cabinet has, which is a speaker's
    // and not an amplifier's.
    // Held at 250 K over the magnet, where a real coil's adhesive gives up: past it there is no
    // speaker left to model.
    s.coilHeat += c.heatCoefficient * (juce::jmin (maxCoilHeat, c.kelvinPerWatt * coilCurrent * coilCurrent * resistance) - s.coilHeat);

    // Klippel's two curves, as two terms: the motor weakens and the suspension stiffens as
    // the coil leaves the gap. This is what a loud speaker does, and it is why it gets
    // louder more slowly than the amp driving it.

    const auto blEffective = c.bl * (1.0f - 0.35f * juce::jmin (1.1f, squared));
    const auto stiffnessEffective = c.stiffness * (1.0f + 1.2f * juce::jmin (3.0f, squared));

    // And the inductance moving with the coil pulls it towards where the inductance is higher --
    // into the motor -- by half the current squared times its slope: the reluctance force, which is
    // what makes a speaker driven hard creep off its centre.
    const auto reluctance = 0.5f * coilCurrent * coilCurrent * (c.plainInductance + c.eddyInductance) * leSlope / c.xmax;

    const auto force = blEffective * coilCurrent - stiffnessEffective * s.displacement
                     - c.sd * s.boxPressure + reluctance;

    const auto velocity = (c.massOverDt * s.velocity + force) * c.invMassPlusDamping;
    const auto acceleration = (velocity - s.velocity) * c.invDt;

    s.velocity = velocity;
    s.displacement += c.dt * velocity;

    if (std::abs (s.displacement) > c.xmax * 6.0f)
        s.displacement = juce::jlimit (-c.xmax * 6.0f, c.xmax * 6.0f, s.displacement);

    peak = juce::jmax (peak, std::abs (s.displacement) / c.xmax);

    //----------------------------------------------------------------------
    // The box: the air the cone compresses, and -- if it is ported -- the slug of air in
    // the port, which is a mass on that compliance and radiates on its own.
    const auto volumeVelocity = c.sd * velocity;

    if (c.boxCompliance > 0.0f)
    {
        const auto net = volumeVelocity - s.portVelocity - s.boxPressure * c.portLeak;
        s.boxPressure += c.dt * net / c.boxCompliance;
    }

    if (c.portMass > 0.0f)
        s.portVelocity += c.dt * (s.boxPressure - c.portResistance * s.portVelocity) / c.portMass;
    else
        s.portVelocity = 0.0f;

    const auto portAcceleration = (s.portVelocity - s.lastPortVelocity) * c.invDt;
    s.lastPortVelocity = s.portVelocity;

    //----------------------------------------------------------------------
    // What radiates is acceleration, times the area doing the accelerating. The cone's
    // modes are added on top of the piston: each one is a piece of the cone moving on its
    // own, and each radiates from the same area.
    //
    // A cone flexes only so far: driven past its rating, each mode stops growing with the drive
    // and turns into grit -- the cone's paper, not a circuit. A soft limit at `breakupLimit`, which
    // a quiet note never comes near.
    std::array<float, numModes> mode {};
    auto modal = 0.0f;

    for (size_t i = 0; i < (size_t) numModes; ++i)
    {
        mode[i] = c.breakupLimit * softLimit (modeGains[i] * modes[i].process (acceleration) / c.breakupLimit);
        modal += mode[i];
    }

    // The port radiates from its own mouth, so it is kept apart from the cone: the cone's
    // pressure goes in the ring, read at each cone's distance, and the port's is handed to the
    // conductor, which reads it at each port's. It is negated. Positive velocity here is the
    // cone moving *into* the box -- it is what raises the box's pressure -- so the cone's front
    // radiates the opposite of the air the port pushes out. Summed with the same sign, the two
    // added below tuning where they have to cancel, and a vented box had a shelf where its
    // 24 dB an octave belongs. The cone keeps its sign so the output's polarity is the input's.
    s.portRadiation = -portAcceleration * (Physics::airDensity / Dsp::twoPi);

    // `held` is zero, and is there for the expression's shape: the port's term used to sit
    // between the cone's two, and Clang contracts `a * b - c + d * e` into fused multiply-adds
    // differently from `a * b + d * e`. Without it a sealed box -- whose port term was always
    // zero -- comes out a last bit different, which the feedback carries for ever (CLAUDE.md,
    // "The hot loop"). A multiply by zero cannot be folded away, because zero times an
    // infinity is not zero, so the shape survives the optimiser.
    const auto held = 0.0f * portAcceleration;
    auto pressure = (c.sd * acceleration - held + c.sd * modal) * (Physics::airDensity / Dsp::twoPi);

    const auto radiated = coneMassFilter[1].process (coneMassFilter[0].process (pressure));
    ring[(size_t) write] = radiated;

    // The cone's surface, for the microphones close enough to hear it rather than a point. Each
    // zone's own acceleration: its piston share -- the rings low-passed where they stop following
    // the coil, the cap the rest, per unit of its own area -- and each mode in that zone's shape.
    // Summed over the zones by area it is the acceleration above, so the far field is the ring's.
    // Then the cone's top, as the ring has it, and two integrals: the velocity the Rayleigh
    // integral reads, and its integral, which a gradient capsule's near field reads. None of it
    // feeds back into the motor.
    const auto whole = acceleration + modal;
    s.pistonLow[0] += c.zoneCoefficient[0] * (whole - s.pistonLow[0]);
    s.pistonLow[1] += c.zoneCoefficient[1] * (whole - s.pistonLow[1]);

    const std::array<float, Zones::count> piston {
        (whole - Zones::share[1] * s.pistonLow[0] - Zones::share[2] * s.pistonLow[1]) * (1.0f / Zones::share[0]),
        s.pistonLow[0],
        s.pistonLow[1]
    };

    for (size_t z = 0; z < (size_t) Zones::count; ++z)
    {
        auto zoneAcceleration = piston[z];

        for (int i = 0; i < numModes; ++i)
            zoneAcceleration += Zones::modeShape (i, (int) z) * mode[(size_t) i];

        const auto zonePressure = zoneMassFilter[z][1].process (zoneMassFilter[z][0].process (
            zoneAcceleration * c.sd * (Physics::airDensity / Dsp::twoPi)));

        s.zoneVelocity[z] = c.integralLeak * s.zoneVelocity[z] + c.halfDt * (zonePressure + s.lastZonePressure[z]);
        s.lastZonePressure[z] = zonePressure;
        s.zoneDisplacement[z] = c.integralLeak * s.zoneDisplacement[z] + c.halfDt * (s.zoneVelocity[z] + s.lastZoneVelocity[z]);
        s.lastZoneVelocity[z] = s.zoneVelocity[z];

        auto& pairs = zoneRings[z];
        pairs[(size_t) write * 2] = s.zoneVelocity[z];
        pairs[(size_t) write * 2 + 1] = s.zoneDisplacement[z];
    }

    write = (write + 1) & ringMask;
}

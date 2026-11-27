#pragma once

#include "Biquad.h"
#include "DelayRead.h"
#include "DspMath.h"
#include "physics/Amplifiers.h"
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
    mechanical system with Klippel's two non-linear curves against the pressure behind the
    cone, the eight breakup modes, the surround's dip and the cap's notch, and the cone's mass
    roll-off. The box is not here: the air behind the cone is the cabinet's (`Enclosure`).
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
            with beta at J1's zeros (3.83, 7.02, 10.17, 13.32, 16.47, 19.62, 22.76, 25.90), each averaged over the three
            zones, its area-weighted mean taken out and scaled to an RMS of one -- so they sum to
            nothing across the cone. `modeSpread` says how much of a mode's motion is this shape
            rather than the piston's (ESTIMATE, set against Celestion's own close-miked Vintage 30
            IRs across the cone). */
        static constexpr std::array<std::array<float, count>, 8> radialShape {{
            {{ 2.292f, 0.594f, -0.870f }},
            {{ 2.113f, -1.093f, 0.485f }},
            {{ 3.118f, -0.540f, -0.126f }},
            {{ -0.677f, 1.224f, -0.840f }},
            {{ -2.639f, -0.399f, 0.779f }},
            {{ -2.553f, 0.958f, -0.301f }},
            {{ -1.041f, 1.221f, -0.774f }},
            {{ 1.624f, -1.178f, 0.638f }}
        }};

        static constexpr float modeSpread = 0.5f;

        static constexpr float modeShape (int mode, int zone) noexcept
        {
            return modeSpread * radialShape[(size_t) mode][(size_t) zone];
        }

        /** The modes that go round the cone (`Motor::numAzimuthal`): one nodal diameter, `cos(phi)`
            across it, one flank moving out as the other moves in. Their size by zone, out from the
            cap: the cap barely rocks, the rim most (ESTIMATE, a free-edged disc's m = 1 modes'
            J1, which is nothing at the centre and greatest towards the edge, scaled as `modeSpread`
            scales the radial ones). Summed over the cone each is nothing in any direction, so the
            far field -- the published curve, and the room -- never hears them; a capsule over one
            flank does, with that flank's sign, and one on the cap does not. */
        static constexpr std::array<float, count> azimuthalShape { 0.1f, 0.6f, 1.2f };

        /** **Above breakup a cone does not move as one.** Its paper carries bending waves whose
            length shrinks as the frequency rises, so patches a few centimetres apart move on their
            own, and their sound adds in power rather than in step. Far off that changes nothing --
            the published curve is what it is -- but it means each patch moves more than a zone
            moving as one would, by the square root of how many patches there are, and a capsule
            close to the cone hears the patch under it at that strength. Summed in power over the
            zone, patch by patch, the pressure above breakup is `rho a / 2 pi` times
            `sqrt(A * integral of dA / R^2)`, A the zone's area: whatever the patches' size, and
            `A / R` -- the zone moving as one -- once the capsule is far off. So each zone's motion
            above `incoherenceCorner` times the first breakup (`ZoneRead::high`, `highPressure`) is
            taken out of the Rayleigh integral and heard that way instead, at the distance its
            power comes from (`PhysicalCabinet::rebuildMicGeometry`). The corner is an ESTIMATE:
            breakup, where the cone stops following the coil as a piston. */
        static constexpr float incoherenceCorner = 1.0f;

        /** How much of a ring's motion above the corner stays in step across it, as an amplitude:
            the standing part of its bending waves. The rest goes patch by patch (ESTIMATE). */
        static constexpr float coherentShare = 0.5f;
    };

    /** A zone's velocity and its integral, `delaySamples` ago, both in the ring's scale; and the
        same of the modes that go round the cone (`Zones::azimuthalShape`), which a capsule weighs
        by where round the cone it is. */
    struct ZoneRead
    {
        float velocity = 0.0f;
        float displacement = 0.0f;
        float oddVelocity = 0.0f;
        float oddDisplacement = 0.0f;

        /** The velocity's part above breakup, and the pressure's (the zone's acceleration, in the
            ring's scale), where the zone's patches move on their own (`Zones::incoherenceCorner`). */
        float high = 0.0f;
        float highPressure = 0.0f;
    };

    /** Message thread: sizes the ring. Every size gets one, whether or not the cabinet
        has a cone of it, because the cabinet is changed on the audio thread. */
    void prepare (int ringSize);

    /** The motion and the ring, cleared; the constants `build` derived are kept. */
    void reset() noexcept;

    /** Derives the constants for `spec`, driving `conesOfThisSize` cones. Zeroes the motion, so
        it is for a model change, at silence. The box is not here: the air behind the cone is the
        cabinet's (`Enclosure`), and reaches the motor as the pressure on its back. */
    void build (const Physics::DriverSpec& spec, int conesOfThisSize, double sampleRate) noexcept;

    /** The amplifier driving the coil (`Physics::AmplifierShape`): its output impedance, flat in the
        midband and raised below the resonance corner and above the presence corner, each a share of
        the speaker's nominal impedance. The coil is fed through it, so the speaker's own impedance
        curve -- its resonance, its rising inductance -- shapes what the cone is given. The source is
        raised by `(Re + Zmid) / Re` so a note in the speaker's midrange, where its impedance is about
        its resistance, keeps its level: an amp's volume knob, not a second drive. Re-derived as the
        controls are walked; the motion carries on.

        An amp's resonance and presence controls take its feedback away in their band, which raises
        its gain there by as much as its output impedance: so the source is raised by
        `(Re + Zout(f)) / Re` at every frequency, not only in the midband. Into a resistor of the
        speaker's `Re` the amp is flat whatever the three are; only where the speaker's own
        impedance rises above that -- its resonance, its top -- does the shape come through. */
    void setAmplifier (const Physics::AmplifierShape&) noexcept;

    /** How the speaker has been changed from its table (`Physics::SpeakerShape`): its suspension's
        stiffness, its suspension's losses and its coil's inductance, each scaled. The impedance
        curve the page draws is these same three. Kept across a build like the amplifier, and
        re-derived as the controls are walked; the motion carries on. At its default every
        constant is the one the table gives, bit for bit. */
    void setSpeakerShape (const Physics::SpeakerShape&) noexcept;

    /** One sample: drives the cone with `voltage` against `backPressure`, the box's pressure on
        the back of the cone (`Enclosure::pressureOn`), writes the pressure it radiates into the
        ring, and raises `peak` to the excursion if it is the highest yet. */
    inline void step (float voltage, float backPressure, float& peak) noexcept;

    /** The air one cone of this size pushed into the box on the last sample, m^3/s: what the
        enclosure is driven by. */
    float volumeVelocity() const noexcept { return constants.sd * state.velocity; }

    /** The pressure one cone of this size radiated on the last sample, at a metre: what the
        room hears of the cabinet, read straight from the ring rather than from any microphone. */
    float radiatedPressure() const noexcept { return ring[(size_t) newest()]; }

    /** A zone's velocity, `delaySamples` ago, scaled as the ring's pressure is -- rho Sd v / 2 pi --
        so that the difference of two reads, times c / Sd, is the pressure a stretch of the zone
        radiates (`PhysicalCabinet::readCones`, the Rayleigh integral); and its integral, which is
        what a pressure-gradient capsule's near field is made of. One read for both: they are
        interleaved in the ring, a pair a sample. */
    ZoneRead readZone (int zone, float delaySamples) const noexcept
    {
        const auto* frames = zoneRings[(size_t) zone].data();
        const auto position = (float) newest() - delaySamples;
        const auto base = (int) std::floor (position);
        const auto fraction = position - (float) base;
        const auto a = (size_t) (base & ringMask) * zoneFrame;
        const auto b = (size_t) ((base + 1) & ringMask) * zoneFrame;

        return { frames[a] + fraction * (frames[b] - frames[a]),
                 frames[a + 1] + fraction * (frames[b + 1] - frames[a + 1]),
                 frames[a + 2] + fraction * (frames[b + 2] - frames[a + 2]),
                 frames[a + 3] + fraction * (frames[b + 3] - frames[a + 3]),
                 frames[a + 4] + fraction * (frames[b + 4] - frames[a + 4]),
                 frames[a + 5] + fraction * (frames[b + 5] - frames[a + 5]) };
    }

    /** The same pressure, read for the rear of the cone, where the top octave is gone. */
    float readRear (float delaySamples) const noexcept
    {
        return Dsp::readLinear (ring.data(), newest(), ringMask, delaySamples);
    }

    int cones() const noexcept { return coneCount; }
    const Physics::DriverSpec* spec() const noexcept { return driverSpec; }
    int ringSize() const noexcept { return (int) ring.size(); }

private:
    int newest() const noexcept { return (write - 1) & ringMask; }

    /** What moves, sample to sample. */
    struct State
    {
        float current = 0.0f;
        float velocity = 0.0f;
        float displacement = 0.0f;

        /** The current in the coil's eddy-loss branch (L2, of the L2R2 model). */
        float eddyCurrent = 0.0f;

        /** The coil's plain inductance times its current on the last sample: its flux, which is
            what the circuit carries across a sample when the inductance moves with the coil. */
        float flux = 0.0f;

        /** How far the coil is above the magnet's temperature, kelvin: seconds to warm and cool. */
        float coilHeat = 0.0f;

        /** How far the magnet and its plates are above the room, kelvin: minutes to warm and cool,
            so a cabinet played loud for a set comes back slowly. A double: a step a sample on a pole
            this long is under a float's resolution at these temperatures. */
        double magnetHeat = 0.0;

        /** The coil's current low-passed at the amplifier's resonance corner and at its presence
            corner: what the output impedance's two shaped parts are made of. And the amplifier's
            input the same, for its gain, which rises with them (`setAmplifier`). */
        float resonanceCurrent = 0.0f, presenceCurrent = 0.0f;
        float resonanceVoltage = 0.0f, presenceVoltage = 0.0f;

        /** The cone's acceleration low-passed at the inner and the outer ring's corners: the
            piston motion those rings still follow. */
        std::array<float, 2> pistonLow {};

        /** Each zone's pressure, integrated once (its velocity) and twice, and the last sample of
            each, for the trapezoids. */
        std::array<float, 3> zoneVelocity {};
        std::array<float, 3> zoneDisplacement {};
        std::array<float, 3> lastZonePressure {};
        std::array<float, 3> lastZoneVelocity {};

        /** Each zone's velocity low-passed at the incoherence corner: what is left above it is the
            part a capsule hears patch by patch. */
        std::array<float, 3> zoneLow {};
        std::array<float, 3> zonePressureLow {};

        /** The modes that go round the cone, summed, integrated once and twice, as the zones are. */
        float oddVelocity = 0.0f, oddDisplacement = 0.0f;
        float lastOddPressure = 0.0f, lastOddVelocity = 0.0f;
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

        float xmax = 0.0012f;

        /** The coil, heating: its cold resistance, how many kelvin a watt holds it above the
            magnet's temperature, how fast it gets there, and copper's coefficient. */
        float coldResistance = 6.7f;
        float kelvinPerWatt = 2.5f;
        float heatCoefficient = 0.0f;
        double magnetKelvinPerWatt = 0.0;
        double magnetCoefficient = 0.0;

        /** The amplifier (`setAmplifier`): what of its output impedance the implicit solve takes on
            this sample's current -- the midband's, and this sample's share of the low-passed and the
            high-passed parts -- what the two filters' states add, their coefficients, and the gain
            on its source that keeps the midrange's level. */
        float sourceResistance = 0.0f;
        float resonanceFeed = 0.0f, presenceFeed = 0.0f;
        float resonanceCoefficient = 1.0f, presenceCoefficient = 1.0f;
        float sourceGain = 1.0f;
        float resonanceGain = 0.0f, presenceGain = 0.0f;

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

        /** The one-pole that splits a zone's velocity at the incoherence corner. */
        float incoherentCoefficient = 1.0f;
    };

    static constexpr int numModes = 8;

    /** The modes that go round the cone: three, between the radial ones, at 1.15, 1.75 and 2.45
        times the first breakup mode, ringing as those do (ESTIMATE: a paper cone's first m = 1
        modes, which a perfectly even cone would not excite at all and a real one does, from the
        unevenness of its paper and its glue). */
    static constexpr int numAzimuthal = 3;

    /** The cone's fine structure: sixteen narrower resonances below, between and above the eight radial
        modes (`fineRatios`), irregularly spaced, each with its own shape across the cap and the rings
        (`fineShapes`) and its own sign. A paper cone is not the even shell the eight assume: its
        paper's grain, its glue joint, the cap's seat, the coil's former and the surround's lip each
        ring on their own, dozens of narrow peaks and dips over the presence region that a capsule
        close to the cone hears as roughness and that move as it moves (ESTIMATES: their place, Q and
        level are set so a SM57 at the grille is as rough, a twelfth of an octave at a time, as
        Fractal's DynaCab captures of a Rectifier 4x12 and a Class A 2x12 are, cap to edge). Four are
        under the first breakup, where the captures have the same peaks and dips at every position --
        the cone's rim and the surround's lip, not yet the paper's breakup -- and so are shaped little
        across the cone; the rest are among the breakup modes, and shaped more. They add
        to the far field as the radial modes do, a few tenths of a decibel. */
    static constexpr int numFine = 16;
    static constexpr std::array<float, numFine> fineRatios { 0.42f, 0.55f, 0.68f, 0.83f,
                                                             1.08f, 1.21f, 1.47f, 1.71f, 1.86f, 2.13f,
                                                             2.44f, 2.61f, 2.97f, 3.38f, 3.84f, 4.37f };
    static constexpr std::array<float, numFine> fineSigns { -1.0f, 1.0f, -1.0f, 1.0f,
                                                            1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f,
                                                            -1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f };

    /** Each fine resonance across the cap, the inner ring and the outer ring, before its
        area-weighted mean is taken out (`build`), so like a radial mode it sums to nothing across
        the cone and is heard only as a capsule nears one part of it. */
    static constexpr std::array<std::array<float, 3>, numFine> fineShapes {{
        {{ 0.3f, -0.2f, 0.1f }}, {{ -0.2f, 0.3f, -0.2f }}, {{ 0.4f, 0.1f, -0.2f }}, {{ -0.3f, -0.2f, 0.3f }},
        {{ 1.0f, -0.4f, 0.3f }}, {{ -0.6f, 0.8f, -0.5f }}, {{ 1.2f, 0.2f, -0.6f }}, {{ 0.3f, -0.9f, 0.7f }},
        {{ -1.0f, 0.5f, 0.1f }}, {{ 0.8f, -0.2f, -0.4f }}, {{ -0.4f, -0.6f, 0.9f }}, {{ 1.1f, -0.7f, 0.2f }},
        {{ -0.9f, 0.9f, -0.3f }}, {{ 0.5f, 0.4f, -0.8f }}, {{ -1.1f, -0.1f, 0.6f }}, {{ 0.7f, -0.8f, 0.4f }}
    }};

    /** The fine resonances' level against the presence lift, their Q, and how much of their motion
        is their shape rather than the piston's (ESTIMATES, see `numFine`). */
    static constexpr float fineLevel = 0.5f;
    static constexpr float fineQ = 12.0f;
    static constexpr float fineSpread = 0.5f;

    /** A sample of a zone's ring: its velocity and its integral, and the modes that go round the
        cone's, at the zone's share of them. */
    static constexpr int zoneFrame = 6;

    /** How the motor's three curves bend with the coil's travel `u` in xmax (ESTIMATES, the shapes
        Klippel's measurements of guitar and bass speakers have, none published for these ones):

        - `Bl(u) = Bl (1 - 0.35 (u - blOffset)^2)`, its top a tenth of xmax outward of the rest
          position: a coil seldom sits at the middle of its gap, and the curve's lean is the second
          harmonic and the drift a loud speaker has.
        - `K(u) = K (1 + 1.2 u^2 + kmsLean u)`: the spider and the surround stiffen faster one way
          than the other.
        - `Le(u) = Le (1 + leSlope u - leCurve u^2)`: pushed into the motor the coil is wrapped in
          more iron and its inductance rises; out of the gap either way it falls. */
    static constexpr float blOffset = -0.1f;
    static constexpr float kmsLean = 0.12f;
    static constexpr float leSlope = 0.22f;
    static constexpr float leCurve = 0.08f;

    /** The magnet's heating (ESTIMATES): 40 K over the room at the rated power, over four minutes. */
    static constexpr float magnetKelvinAtRating = 40.0f;
    static constexpr double magnetSeconds = 240.0;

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

    std::array<Dsp::Biquad, numFine> fineModes {};
    std::array<float, numFine> fineGains {};
    std::array<std::array<float, Zones::count>, numFine> fineShape {};

    std::array<Dsp::Biquad, numAzimuthal> azimuthalModes {};
    std::array<float, numAzimuthal> azimuthalGains {};
    std::array<Dsp::Biquad, 2> azimuthalMassFilter {};

    /** The surround's dip, from the outer ring, and the dust cap's notch, from the cap: each a
        band-pass taken away, on the zone that does it. */
    Dsp::Biquad surroundFilter, capFilter;
    float surroundGain = 0.0f, capGain = 0.0f;

    // Sized in prepare, at a power of two so the read can mask rather than divide.
    std::vector<float> ring;
    /** Each zone's velocity and its integral, and the modes that go round the cone's, interleaved,
        `zoneFrame` a sample. */
    std::array<std::vector<float>, Zones::count> zoneRings;

    /** The top of the cone, per zone: the same fourth-order low-pass `coneMassFilter` is. */
    std::array<std::array<Dsp::Biquad, 2>, Zones::count> zoneMassFilter {};
    int ringMask = 0;
    int write = 0;

    int coneCount = 0;
    const Physics::DriverSpec* driverSpec = nullptr;

    /** The amplifier (`setAmplifier`): kept across a build, which is of the speaker and not of the
        amplifier. */
    Physics::AmplifierShape amplifier;

    /** The speaker's shape (`setSpeakerShape`), kept across a build in the same way. */
    Physics::SpeakerShape speakerShape;
    double rate = 48000.0;

};

//==============================================================================
inline void Motor::step (float voltage, float backPressure, float& peak) noexcept
{
    auto& s = state;
    const auto& c = constants;

    // Where the coil is in the gap, as a share of its linear travel: the curves below all read it.
    auto normalised = s.displacement / c.xmax;
    normalised = juce::jlimit (-3.0f, 3.0f, normalised);
    const auto squared = normalised * normalised;

    // Klippel's curves, read at where the coil is (see `blOffset`): the motor weakens and the
    // suspension stiffens as the coil leaves the gap. This is what a loud speaker does, and it is why
    // it gets louder more slowly than the amp driving it. The force factor is one factor: it turns
    // current into force and motion into back-EMF alike, so a coil leaving the gap loses its push and
    // its electrical damping together -- the reciprocity the lumped model rests on.
    const auto offCentre = normalised - blOffset;
    const auto blEffective = c.bl * (1.0f - 0.35f * juce::jmin (1.1f, offCentre * offCentre))
                           * (1.0f / (1.0f - 0.35f * blOffset * blOffset));
    const auto stiffnessEffective = c.stiffness * juce::jmax (0.5f, 1.0f + 1.2f * juce::jmin (3.0f, squared) + kmsLean * normalised);

    // The coil's inductance moves with it (`leSlope`, `leCurve`), and its resistance follows its
    // temperature: the coil's over the magnet's, and the magnet's over the room. Both are re-derived
    // each sample, and the circuit carries the plain inductance's flux, not its current, across the
    // step, so a moving inductance neither makes nor loses energy it should not.
    const auto inductance = juce::jmax (0.3f, 1.0f + leSlope * normalised - leCurve * squared);
    const auto plain = c.plainInductance * inductance;
    const auto l2 = c.eddyInductance * inductance;
    const auto eddyGain = c.eddyResistance / (1.0f + c.eddyResistance * c.dt / l2);
    const auto resistance = c.coldResistance * (1.0f + copperCoefficient * (s.coilHeat + (float) s.magnetHeat));

    // The coil: the amplifier's output impedance and Re, the plain part of its inductance, and the
    // eddy branch, solved implicitly together against the back-EMF. The amplifier's shaped parts are
    // the current low-passed and high-passed: this sample's share of each is in the denominator, and
    // what their states carry from the last is in the numerator, so a large output impedance is as
    // stable as none. The branch's voltage then advances its own current.
    const auto backEmf = blEffective * s.velocity;
    const auto source = voltage * c.sourceGain + c.resonanceGain * (s.resonanceVoltage + c.resonanceCoefficient * (voltage - s.resonanceVoltage))
                      + c.presenceGain * (1.0f - c.presenceCoefficient) * (voltage - s.presenceVoltage);
    s.resonanceVoltage += c.resonanceCoefficient * (voltage - s.resonanceVoltage);
    s.presenceVoltage += c.presenceCoefficient * (voltage - s.presenceVoltage);
    const auto coilCurrent = (source + s.flux * c.invDt + eddyGain * s.eddyCurrent - backEmf
                              - c.resonanceFeed * s.resonanceCurrent + c.presenceFeed * s.presenceCurrent)
                           / (c.sourceResistance + resistance + plain * c.invDt + eddyGain);
    s.current = coilCurrent;
    s.resonanceCurrent += c.resonanceCoefficient * (coilCurrent - s.resonanceCurrent);
    s.presenceCurrent += c.presenceCoefficient * (coilCurrent - s.presenceCurrent);
    s.flux = plain * coilCurrent;
    s.eddyCurrent += (c.dt / l2) * (eddyGain * (coilCurrent - s.eddyCurrent));

    // The heat the current leaves in the coil -- its own resistance's, not the amplifier's -- and the
    // coil warming towards what that much power holds it at over the magnet, a few seconds, while the
    // magnet warms over minutes. A hot coil is a higher resistance, so the same voltage drives less
    // current: the compression a cranked cabinet has, which is a speaker's and not an amplifier's.
    // Held at 250 K over the magnet, where a real coil's adhesive gives up: past it there is no
    // speaker left to model.
    const auto power = coilCurrent * coilCurrent * resistance;
    s.coilHeat += c.heatCoefficient * (juce::jmin (maxCoilHeat, c.kelvinPerWatt * power) - s.coilHeat);
    s.magnetHeat += c.magnetCoefficient * (c.magnetKelvinPerWatt * (double) power - s.magnetHeat);

    // And the inductance moving with the coil pulls it towards where the inductance is higher, by
    // half the current squared times the inductance's slope: the reluctance force. Its lean pushes a
    // speaker driven hard off its centre, into the motor; its curve pulls it back towards the middle.
    const auto slope = leSlope - 2.0f * leCurve * normalised;
    const auto reluctance = 0.5f * coilCurrent * coilCurrent * (c.plainInductance + c.eddyInductance) * slope / c.xmax;

    const auto force = blEffective * coilCurrent - stiffnessEffective * s.displacement
                     - c.sd * backPressure + reluctance;

    const auto velocity = (c.massOverDt * s.velocity + force) * c.invMassPlusDamping;
    const auto acceleration = (velocity - s.velocity) * c.invDt;

    s.velocity = velocity;
    s.displacement += c.dt * velocity;

    if (std::abs (s.displacement) > c.xmax * 6.0f)
        s.displacement = juce::jlimit (-c.xmax * 6.0f, c.xmax * 6.0f, s.displacement);

    peak = juce::jmax (peak, std::abs (s.displacement) / c.xmax);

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

    // The fine structure (`numFine`): the same, narrower, and shaped across the cone on its own terms.
    std::array<float, numFine> fine {};

    for (size_t i = 0; i < (size_t) numFine; ++i)
    {
        fine[i] = c.breakupLimit * softLimit (fineGains[i] * fineModes[i].process (acceleration) / c.breakupLimit);
        modal += fine[i];
    }

    // Positive velocity here is the cone moving *into* the box -- it is what raises the box's
    // pressure -- and the cone keeps that sign in front, so the output's polarity is the input's;
    // the ports' air, which leaves the box, is negated to match (`Enclosure::step`).
    // The surround moving against the cone at the rim, and the cap against the cone round it: each a
    // dip, from where it happens -- the outer ring, the cap (below).
    const auto surround = surroundGain * surroundFilter.process (acceleration);
    const auto cap = capGain * capFilter.process (acceleration);

    const auto pressure = (c.sd * acceleration + c.sd * (modal + surround + cap)) * (Physics::airDensity / Dsp::twoPi);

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

    // The modes that go round the cone: driven as the radial ones are, running out of flex as they
    // do, the cone's top taken off, and integrated twice for the rings. Each zone carries its share.
    auto azimuthal = 0.0f;

    for (size_t i = 0; i < (size_t) numAzimuthal; ++i)
        azimuthal += c.breakupLimit * softLimit (azimuthalGains[i] * azimuthalModes[i].process (acceleration) / c.breakupLimit);

    const auto oddPressure = azimuthalMassFilter[1].process (azimuthalMassFilter[0].process (
        azimuthal * c.sd * (Physics::airDensity / Dsp::twoPi)));

    s.oddVelocity = c.integralLeak * s.oddVelocity + c.halfDt * (oddPressure + s.lastOddPressure);
    s.lastOddPressure = oddPressure;
    s.oddDisplacement = c.integralLeak * s.oddDisplacement + c.halfDt * (s.oddVelocity + s.lastOddVelocity);
    s.lastOddVelocity = s.oddVelocity;

    for (size_t z = 0; z < (size_t) Zones::count; ++z)
    {
        auto zoneAcceleration = piston[z];

        for (int i = 0; i < numModes; ++i)
            zoneAcceleration += Zones::modeShape (i, (int) z) * mode[(size_t) i];

        for (size_t i = 0; i < (size_t) numFine; ++i)
            zoneAcceleration += fineShape[i][z] * fine[i];

        if (z == (size_t) Zones::cap)
            zoneAcceleration += cap * (1.0f / Zones::share[(size_t) Zones::cap]);
        else if (z == (size_t) Zones::outer)
            zoneAcceleration += surround * (1.0f / Zones::share[(size_t) Zones::outer]);

        const auto zonePressure = zoneMassFilter[z][1].process (zoneMassFilter[z][0].process (
            zoneAcceleration * c.sd * (Physics::airDensity / Dsp::twoPi)));

        s.zoneVelocity[z] = c.integralLeak * s.zoneVelocity[z] + c.halfDt * (zonePressure + s.lastZonePressure[z]);
        s.lastZonePressure[z] = zonePressure;
        s.zoneDisplacement[z] = c.integralLeak * s.zoneDisplacement[z] + c.halfDt * (s.zoneVelocity[z] + s.lastZoneVelocity[z]);
        s.lastZoneVelocity[z] = s.zoneVelocity[z];

        auto* frame = zoneRings[z].data() + (size_t) write * zoneFrame;
        frame[0] = s.zoneVelocity[z];
        frame[1] = s.zoneDisplacement[z];
        frame[2] = Zones::azimuthalShape[z] * s.oddVelocity;
        frame[3] = Zones::azimuthalShape[z] * s.oddDisplacement;

        s.zoneLow[z] += c.incoherentCoefficient * (s.zoneVelocity[z] - s.zoneLow[z]);
        frame[4] = s.zoneVelocity[z] - s.zoneLow[z];

        s.zonePressureLow[z] += c.incoherentCoefficient * (zonePressure - s.zonePressureLow[z]);
        frame[5] = zonePressure - s.zonePressureLow[z];
    }

    write = (write + 1) & ringMask;
}

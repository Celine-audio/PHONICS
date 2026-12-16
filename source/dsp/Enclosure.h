#pragma once

#include "DelayRead.h"
#include "DspMath.h"
#include "physics/CabinetLayout.h"
#include "physics/Drivers.h"
#include "physics/Materials.h"

#include <array>
#include <vector>

/**
    The air inside the cabinet, and the ports it breathes through.

    A box is not one pressure. Below its first standing wave it is -- a spring the cones compress,
    which is what tunes a sealed box -- but a 4x12 is 70 cm wide and 33 deep inside, and from a
    couple of hundred hertz up the air in it rings: the sound off the back of each cone crosses the
    box, reflects off the walls and comes back to push on the cones again. That is the boxiness of
    a closed cabinet and much of why two boxes with the same speakers sound different, and it is
    what this models.

    **The interior** is the box's rigid-walled modes, `cos(l pi x / W) cos(m pi y / H) cos(n pi z / D)`
    over its inside dimensions -- the board's thickness off each side -- the lowest `maxModes` under
    1.5 kHz, plus the compliance (the 0,0,0 mode, the spring). Each mode is an oscillator driven by
    the volume velocity of everything that moves air into the box, weighted by the mode's shape where
    it does: each cone's back, averaged over the cone's face (a twelve is too big to excite a mode
    whose half-wave is shorter than it), and each port's inner mouth. The pressure the modes make at
    each cone is the force on its back -- the same `Sd p` the box's spring always was -- so the cones
    feel the box's resonances and, through them, each other.

    One motor drives every cone of a size (`Motor`), so the force on a size is the pressure averaged
    over its cones; and what a size puts into a mode is its cones' sum of the mode's shape. Cones of
    one size placed symmetrically excite only the symmetric modes, which is what identical cones in
    a symmetric box do.

    **The ports** are tubes, not lumped masses: a waveguide each, the length of the tube and its end
    corrections, open at the outer mouth and driven by the interior's pressure at the inner one. At
    the bottom that is the inertance of the air in the tube, which against the box's spring is the
    Helmholtz tuning the builder works out (`Physics::portTuningHz`); higher up it is the tube's own
    half-wave resonances, through which a ported box leaks some of its midrange -- the box's modes
    included -- out of its port. A port's inner mouth is where the tube ends inside the box: a
    front port's a tube's length behind the baffle, a back one's in front of the back panel.

    **An open back** is a hole the cone breathes through (`Physics::openBackHole`): a short, wide tube
    in the back panel, run as the ports are, in their first place. Its air is a mass against the
    box's spring, so below the hole's own Helmholtz resonance the spring is shorted and the cone sees
    almost free air, and above it the box loads the cone as a closed one does; it draws on the modes
    at the back, pulling the depth's down and damping them with what it radiates; and what leaves it
    is the back of the cones, heard round the box out of phase with their front. With the back off
    the ports are not run: the hole is the opening.

    **The walls** hear the pressure where they are: the baffle the compliance and the modes along the
    depth, a side the compliance and the modes across the width.
*/
class Enclosure
{
public:
    static constexpr int maxModes = 32;
    static constexpr int maxPorts = Physics::maxLayoutPorts;
    static constexpr int numSizes = Physics::numSizes;

    /** Message thread: sizes the ports' delay lines. */
    void prepare (double sampleRate);

    /** The state, cleared; the constants kept. */
    void reset() noexcept;

    /** Derives everything from the box: its modes and how each size's cones and each port drive
        them, the ports' tubes, or an open back's hole. `driverOfSize` is the speaker of each size
        present (nullptr for a size with no cones). Clears the state: for a model change, at
        silence. */
    void build (const Physics::CabinetLayout&, const Physics::MaterialSpec&,
                const std::array<const Physics::DriverSpec*, numSizes>& driverOfSize,
                bool backOff, double sampleRate) noexcept;

    /** The same box a little different -- a dimension, a speaker's or a port's place, a port's size
        -- with the same make-up: the constants re-derived and the air left moving. */
    void retune (const Physics::CabinetLayout&, const Physics::MaterialSpec&,
                 const std::array<const Physics::DriverSpec*, numSizes>& driverOfSize,
                 bool backOff, double sampleRate) noexcept;

    /** The pressure on the back of a cone of `size`, averaged over its cones, pascals. */
    inline float pressureOn (int size) const noexcept;

    /** One sample: every size's cone volume velocity in (m^3/s per cone, into the box positive),
        the interior and the ports advanced. */
    inline void step (const std::array<float, numSizes>& coneVolumeVelocity) noexcept;

    /** What port `index` radiated on the last sample, at a metre, in the cones' sign. With the back
        off the one opening is the hole, in the first place. */
    float portRadiation (int index) const noexcept { return holeOpen ? hole.radiation : ports[(size_t) index].radiation; }

    int activePorts() const noexcept { return portCount; }

    /** The pressure the baffle and a side wall feel, pascals. */
    float bafflePressure() const noexcept { return baffle; }
    float sidePressure() const noexcept { return side; }

    /** The box's compliance per cone, as a wall's level is set against. */
    float compliancePerCone() const noexcept { return compliance / (float) juce::jmax (1, cones); }

    /** The frequency of mode `index`, for the tests: zero past the last one. */
    float modeHz (int index) const noexcept { return index < modeCount ? modes[(size_t) index].hz : 0.0f; }
    int numModes() const noexcept { return modeCount; }

private:
    struct Mode
    {
        /** Which mode it is: its half-waves across the width, up the height and along the depth. */
        int l = 0, m = 0, n = 0;

        float hz = 0.0f;
        float omegaSquared = 0.0f;
        float damping = 0.0f;           // 2 zeta omega
        float coupling = 0.0f;          // rho c^2 / (V Lambda)
        std::array<float, numSizes> shapeOnSize {};    // the shape summed over a size's cones
        std::array<float, numSizes> meanOnSize {};     // and averaged over them
        std::array<float, maxPorts> shapeAtPort {};
        float onBaffle = 0.0f, onSide = 0.0f;

        float pressure = 0.0f;
        float auxiliary = 0.0f;
    };

    struct Port
    {
        std::vector<float> forward, backward;
        int write = 0;
        float delay = 8.0f, targetDelay = 8.0f;
        float area = 0.0f;
        float lossState = 0.0f;
        float innerState = 0.0f;
        float lastOut = 0.0f;
        float lastFlow = 0.0f;
        float inflow = 0.0f;
        float radiation = 0.0f;

        /** Each mouth lets the top out as a radiator does once it is a wavelength across: a one-pole
            on what it reflects. The outer mouth is flanged -- the baffle or the back panel round it
            -- and turns over at ka of 0.7 (|R| = 1 - (ka)^2 below it); the inner one is a tube's
            end standing in the box, and turns over at ka of one (|R| = 1 - (ka)^2 / 2). Between
            them they are what keeps a port's own pipe resonances to the Q of ten or so a real
            port's have, rather than the hundred a lossless tube's would. */
        float endLowPass = 1.0f;
        float innerLowPass = 1.0f;

        /** The rush of air at the mouth when the port is pushed hard: noise, its own state. */
        juce::uint32 noiseSeed = 0x9e3779b9u;
        float noiseState = 0.0f;
    };

    /** An open back's hole (`Physics::openBackHole`): too short and too wide for a tube -- its
        delay would be under a sample, and its mouths' corners under the frequencies it works at --
        so it is the circuit it is. The air in it, a mass, carries the flow out of the box; the
        mouth's radiation is a resistance with the outside air's mass across it. Both solved
        implicitly, so any hole, however small, is stable, and a hole made bigger while it plays
        changes its mass and its resistance and nothing jumps. */
    struct Hole
    {
        float mass = 1.0f;              // the inner air, rho l / A
        float resistance = 0.0f;        // the mouth's, rho c / A
        float outerRate = 0.0f;         // dt R / M_outer: how fast the outside air's flow follows
        float flow = 0.0f;              // out of the box, m^3/s
        float outerFlow = 0.0f;         // the part the outside air's mass carries
        float lastFlow = 0.0f;
        float radiation = 0.0f;
    };

    /** `chooseModes`: pick the lowest modes afresh (a build), or keep the ones there are and move
        them (a retune -- a mode swapped for another while it rings is a step in the pressure). */
    void derive (const Physics::CabinetLayout&, const Physics::MaterialSpec&,
                 const std::array<const Physics::DriverSpec*, numSizes>&,
                 bool backOff, double sampleRate, bool chooseModes) noexcept;

    std::array<Mode, maxModes> modes {};
    int modeCount = 0;

    std::array<Port, maxPorts> ports {};
    int portCount = 0;

    Hole hole;
    bool holeOpen = false;
    int ringMask = 0;

    std::array<int, numSizes> conesOfSize {};
    int cones = 1;

    float dt = 1.0f / 48000.0f;
    float rate = 48000.0f;
    float compliance = 1.0e-6f;         // V / (rho c^2)
    float springPressure = 0.0f;        // the (0,0,0) mode

    /** The open end's reflection, less than one by the losses the air meets in the tube and at its
        mouths (ESTIMATE, set so a port's tuning rings with the Q of eight the lumped port had). */
    float endReflection = 0.97f;

    /** The air leaving a port fast comes away from the mouth's edge as a jet, and the energy in it
        is lost: a resistance at the mouth of `K rho |v| / 2`, which against the tube's `rho c` takes
        `K |v| / 2c` off what the end reflects (K of 1.5, a sharp-edged mouth: ESTIMATE). A port
        pushed hard therefore compresses at its tuning, where its air is fastest. */
    static constexpr float jetLossPerSpeed = 1.5f / (2.0f * Physics::speedOfSound);

    /** Past about ten metres a second the jet turns turbulent and the port chuffs: noise, growing
        with how far past it the air is (ESTIMATES: the speed a port is designed under, and how
        much of the flow the noise is). */
    static constexpr float chuffOnsetSpeed = 10.0f;
    static constexpr float chuffShare = 0.03f;
    float chuffLowPass = 1.0f;

    float baffle = 0.0f, side = 0.0f;
};

//==============================================================================
inline float Enclosure::pressureOn (int size) const noexcept
{
    auto pressure = springPressure;

    for (int m = 0; m < modeCount; ++m)
        pressure += modes[(size_t) m].pressure * modes[(size_t) m].meanOnSize[(size_t) size];

    return pressure;
}

inline void Enclosure::step (const std::array<float, numSizes>& coneVolumeVelocity) noexcept
{
    constexpr auto impedance = Physics::airDensity * Physics::speedOfSound;

    // The ports first: each draws on the interior at its inner mouth with the wave the tube sends
    // back, and lets out at its open end what reaches it.
    auto portFlow = 0.0f;

    // Or the hole: the interior's pressure at it drives its air out against its mouth's radiation.
    if (holeOpen)
    {
        auto inner = springPressure;

        for (int m = 0; m < modeCount; ++m)
            inner += modes[(size_t) m].pressure * modes[(size_t) m].shapeAtPort[0];

        // M (U' - U) / dt = p - R' (U' - Um), with the outside air's flow Um' = (Um + g U') / (1 + g)
        // folded in, which leaves the mouth a resistance R' = R / (1 + g) against what has not yet
        // gone into the outside air's mass.
        const auto massOverDt = hole.mass * rate;
        const auto folded = hole.resistance / (1.0f + hole.outerRate);
        hole.flow = (massOverDt * hole.flow + inner + folded * hole.outerFlow) / (massOverDt + folded);
        hole.outerFlow = (hole.outerFlow + hole.outerRate * hole.flow) / (1.0f + hole.outerRate);

        // What leaves it radiates as a port's air does, inverted as the cone's front is.
        hole.radiation = -(hole.flow - hole.lastFlow) * rate * (Physics::airDensity / Dsp::twoPi);
        hole.lastFlow = hole.flow;
        ports[0].inflow = hole.flow;
        portFlow = hole.flow;
    }

    for (int p = 0; ! holeOpen && p < portCount; ++p)
    {
        auto& port = ports[(size_t) p];
        const auto newest = (port.write - 1) & ringMask;
        port.delay += 0.002f * (port.targetDelay - port.delay);

        auto inner = springPressure;

        for (int m = 0; m < modeCount; ++m)
            inner += modes[(size_t) m].pressure * modes[(size_t) m].shapeAtPort[(size_t) p];

        // At the inner mouth the interior sets the pressure: what goes down the tube is that, less
        // the wave arriving back up it; the flow out of the box is the difference over the tube's
        // impedance.
        // The wave arriving back turns round at the inner mouth, all of it at the bottom; its top
        // goes on into the box.
        const auto arrivingBack = Dsp::readLinear (port.backward.data(), newest, ringMask, port.delay);
        port.innerState += port.innerLowPass * (arrivingBack - port.innerState);
        const auto sent = inner - port.innerState;
        port.inflow = port.area * (sent - arrivingBack) / impedance;

        // At the outer mouth the open end turns the wave round, inverted and a little lost, its top
        // let out into the air rather than reflected -- and less of it the faster the air leaving
        // the mouth is (`jetLossPerSpeed`).
        const auto arriving = Dsp::readLinear (port.forward.data(), newest, ringMask, port.delay);
        port.lossState += port.endLowPass * (arriving - port.lossState);
        const auto speed = std::abs (port.lastFlow) / port.area;
        const auto jet = juce::jmin (0.5f, jetLossPerSpeed * speed);
        const auto reflected = -endReflection * port.lossState * (1.0f - jet) / (1.0f + jet);
        const auto flow = port.area * (arriving - reflected) / impedance;
        port.lastFlow = flow;

        // And past the onset, the rush of a port chuffing, in proportion to the air going through it.
        auto outflow = flow;

        if (speed > chuffOnsetSpeed)
        {
            port.noiseSeed = port.noiseSeed * 1664525u + 1013904223u;
            const auto white = (float) (juce::int32) port.noiseSeed * (1.0f / 2147483648.0f);
            port.noiseState += chuffLowPass * (white - port.noiseState);
            const auto past = juce::jmin (3.0f, speed / chuffOnsetSpeed - 1.0f);
            outflow += chuffShare * past * std::abs (flow) * port.noiseState;
        }

        port.forward[(size_t) port.write] = sent;
        port.backward[(size_t) port.write] = reflected;
        port.write = (port.write + 1) & ringMask;

        // What the air leaving the mouth radiates, at a metre: rho over 2 pi times its rate of
        // change, inverted as the cone's front is (`Motor::step`).
        port.radiation = -(outflow - port.lastOut) * rate * (Physics::airDensity / Dsp::twoPi);
        port.lastOut = outflow;
        portFlow += port.inflow;
    }

    // The spring: everything the cones push in, less what the ports, or an open back's hole, let out.
    auto coneFlow = 0.0f;

    for (int s = 0; s < numSizes; ++s)
        coneFlow += (float) conesOfSize[(size_t) s] * coneVolumeVelocity[(size_t) s];

    springPressure += dt * (coneFlow - portFlow) / compliance;

    // The modes: each driven by what moves air at the places it is strong, ringing at its own
    // frequency with its own losses. P' = K S - X, X' = w^2 P + 2 zeta w (K S - X): the oscillator
    // P'' + 2 zeta w P' + w^2 P = K S', advanced semi-implicitly.
    baffle = springPressure;
    side = springPressure;

    for (int m = 0; m < modeCount; ++m)
    {
        auto& mode = modes[(size_t) m];
        auto source = 0.0f;

        for (int s = 0; s < numSizes; ++s)
            source += mode.shapeOnSize[(size_t) s] * coneVolumeVelocity[(size_t) s];

        for (int p = 0; p < portCount; ++p)
            source -= mode.shapeAtPort[(size_t) p] * ports[(size_t) p].inflow;

        const auto drive = mode.coupling * source - mode.auxiliary;
        mode.pressure += dt * drive;
        mode.auxiliary += dt * (mode.omegaSquared * mode.pressure + mode.damping * drive);

        baffle += mode.pressure * mode.onBaffle;
        side += mode.pressure * mode.onSide;
    }
}

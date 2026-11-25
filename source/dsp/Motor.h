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
    };

    /** What `build` derives, folded so the sample loop only multiplies. */
    struct Constants
    {
        float dt = 1.0f / 48000.0f;
        float invImpedance = 0.0f;   // 1 / (Re + Le/dt)
        float inductanceOverDt = 0.0f;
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
    };

    static constexpr int numModes = 5;

    State state;
    Constants constants;
    Dsp::Biquad coneMassFilter;
    std::array<Dsp::Biquad, numModes> modes {};

    // Sized in prepare, at a power of two so the read can mask rather than divide.
    std::vector<float> ring;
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

    const auto backEmf = c.bl * s.velocity;
    const auto coilCurrent = (voltage + c.inductanceOverDt * s.current - backEmf) * c.invImpedance;
    s.current = coilCurrent;

    // Klippel's two curves, as two terms: the motor weakens and the suspension stiffens as
    // the coil leaves the gap. This is what a loud speaker does, and it is why it gets
    // louder more slowly than the amp driving it.
    auto normalised = s.displacement / c.xmax;
    normalised = juce::jlimit (-3.0f, 3.0f, normalised);
    const auto squared = normalised * normalised;

    const auto blEffective = c.bl * (1.0f - 0.35f * juce::jmin (1.1f, squared));
    const auto stiffnessEffective = c.stiffness * (1.0f + 1.2f * juce::jmin (3.0f, squared));

    const auto force = blEffective * coilCurrent - stiffnessEffective * s.displacement
                     - c.sd * s.boxPressure;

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
    auto modal = 0.0f;
    modal += modes[0].process (acceleration);
    modal += modes[1].process (acceleration);
    modal += modes[2].process (acceleration);
    modal += modes[3].process (acceleration);
    modal += modes[4].process (acceleration);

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

    ring[(size_t) write] = coneMassFilter.process (pressure);
    write = (write + 1) & ringMask;
}

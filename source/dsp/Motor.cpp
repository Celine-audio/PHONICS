#include "Motor.h"

#include <algorithm>

void Motor::prepare (int size)
{
    ring.assign ((size_t) size, 0.0f);

    for (auto& zone : zoneRings)
        zone.assign ((size_t) size * 2, 0.0f);

    ringMask = size - 1;
    write = 0;
}

void Motor::reset() noexcept
{
    // The motion only. The constants were built by `build` and are still the ones this
    // model runs on -- clearing them here would leave a rebuilt engine with no motor.
    state = {};

    for (auto& section : coneMassFilter)
        section.reset();

    for (auto& mode : modes)
        mode.reset();

    for (auto& zone : zoneMassFilter)
        for (auto& section : zone)
            section.reset();

    std::fill (ring.begin(), ring.end(), 0.0f);

    for (auto& zone : zoneRings)
        std::fill (zone.begin(), zone.end(), 0.0f);

    write = 0;
}

void Motor::build (const Physics::DriverSpec& spec, int conesOfThisSize, int totalCones,
                   const Physics::CabinetLayout& layout, bool backOff, double sampleRate) noexcept
{
    driverSpec = &spec;
    coneCount = conesOfThisSize;

    const auto dt = (float) (1.0 / sampleRate);
    const auto cms = spec.compliance();

    state = {};

    auto& c = constants;
    c = Constants {};
    c.dt = dt;
    c.bl = spec.bl;
    c.sd = spec.sd;
    c.xmax = juce::jmax (0.0001f, spec.xmax);
    c.stiffness = 1.0f / cms;
    c.resistance = spec.mechanicalResistance();
    c.invDt = 1.0f / dt;
    c.massOverDt = spec.mms / dt;
    c.invMassPlusDamping = 1.0f / (c.massOverDt + c.resistance);
    // The coil's inductance, lossy. A datasheet gives one Le, measured at a kilohertz; an ideal
    // inductor of that value chokes everything above it, which a real coil does not -- the eddy
    // currents in the pole piece make its impedance rise more slowly. The L2R2 model splits it: a
    // third stays a plain inductance, and L2, the same Le, sits shunted by R2, set so the branch
    // turns over at a kilohertz, where the datasheet's Le was measured. (The split is an ESTIMATE,
    // the usual one for a guitar speaker's iron-heavy motor.)
    const auto plain = spec.le / 3.0f;
    const auto l2 = spec.le;
    const auto r2 = Dsp::twoPi * 1000.0f * l2;

    c.plainInductance = juce::jmax (1.0e-7f, plain);
    c.eddyInductance = juce::jmax (1.0e-7f, l2);
    c.eddyResistance = r2;
    c.coldResistance = spec.re;

    // The coil's heating (ESTIMATES, the usual figures for a guitar speaker's coil): at its rated
    // power it settles about 150 K above the magnet, over a time constant of five seconds -- which,
    // through copper's 0.39% a kelvin, is its resistance up by more than half and three or four
    // decibels of compression.
    const auto ratedPower = juce::jmax (5.0f, spec.ratedPowerW);
    c.kelvinPerWatt = 150.0f / ratedPower;
    c.heatCoefficient = 1.0f - std::exp (-dt / 5.0f);

    // Where the breakup saturates: the acceleration the coil's force gives the cone at its rated
    // power, as the modes add to it (ESTIMATE). Well below it the breakup is the linear one it
    // always was.
    const auto ratedCurrent = std::sqrt (ratedPower / juce::jmax (1.0f, spec.re));
    const auto lift = std::pow (10.0f, spec.presenceDb / 20.0f) - 1.0f;
    c.breakupLimit = juce::jmax (1.0f, juce::jmax (0.1f, lift) * spec.bl * ratedCurrent / spec.mms);

    deriveBox (spec, totalCones, layout, backOff, sampleRate);

    // The cone's breakup: the fundamental radial mode and four above it, each a resonance added to
    // the piston, in phase at its peak. Together they make the presence region's rise a guitar
    // speaker's curve has -- `presenceDb` over the piston, the first mode taking the whole of it and
    // each mode above a smaller share -- and between them the ripple a real cone has. Above the last
    // the cone stops following the coil at all: the fourth-order top.
    constexpr std::array<float, numModes> ratios { 1.0f, 1.45f, 1.95f, 2.5f, 3.05f };
    constexpr std::array<float, numModes> shares { 0.7f, 1.0f, 0.9f, 0.75f, 0.55f };

    for (int i = 0; i < numModes; ++i)
    {
        const auto q = juce::jlimit (0.7f, 10.0f, spec.breakupQ / (1.0f + 0.2f * (float) i));
        modes[(size_t) i] = Dsp::Biquad::bandPass (spec.breakupHz * ratios[(size_t) i], q, sampleRate);
        modeGains[(size_t) i] = lift * shares[(size_t) i];
    }

    coneMassFilter[0] = Dsp::Biquad::lowPass (spec.hfRolloffHz, 0.5412f, sampleRate);
    coneMassFilter[1] = Dsp::Biquad::lowPass (spec.hfRolloffHz, 1.3066f, sampleRate);

    for (auto& zone : zoneMassFilter)
    {
        zone[0] = coneMassFilter[0];
        zone[1] = coneMassFilter[1];
    }

    c.halfDt = 0.5f * dt;
    c.integralLeak = 1.0f - Dsp::twoPi * 4.0f * dt;

    for (size_t i = 0; i < 2; ++i)
        c.zoneCoefficient[i] = Dsp::onePoleCoefficient (Zones::corner[i] * spec.breakupHz, sampleRate);

    for (auto& zone : zoneRings)
        std::fill (zone.begin(), zone.end(), 0.0f);
}

void Motor::retune (const Physics::CabinetLayout& layout, int totalCones, bool backOff, double sampleRate) noexcept
{
    if (driverSpec != nullptr)
        deriveBox (*driverSpec, totalCones, layout, backOff, sampleRate);
}

void Motor::deriveBox (const Physics::DriverSpec& spec, int totalCones, const Physics::CabinetLayout& layout,
                       bool backOff, double sampleRate) noexcept
{
    juce::ignoreUnused (sampleRate);

    const auto cms = spec.compliance();
    auto& c = constants;

    // Every cone sees the box divided by how many cones are compressing it, whatever
    // their size: one chamber, shared out by cone rather than by motor.
    const auto boxLitres = layout.boxLitres / (float) juce::jmax (1, totalCones);
    const auto boxCompliance = juce::jmax (1.0e-9f, boxLitres * 0.001f
                                                       / (Physics::airDensity * Physics::speedOfSound
                                                          * Physics::speedOfSound));

    c.boxCompliance = boxCompliance;
    c.portMass = 0.0f;
    c.portResistance = 0.0f;
    c.portLeak = 0.0f;

    // A port needs a sealed box: it is the air in the tube against the air the box holds. With
    // the back off the box holds no pressure for it to work against, and the port is one more hole
    // beside a far bigger one -- so an open back leaves the ports out, and the open back is the
    // leak below.
    if (layout.tuningHz > 0.0f && ! backOff)
    {
        const auto wb = Dsp::twoPi * layout.tuningHz;
        c.portMass = 1.0f / (wb * wb * boxCompliance);
        c.portResistance = wb * c.portMass / 8.0f;
    }

    // An open back is a resistance across the box's compliance: the air that would have
    // been compressed escapes instead. Its corner is where the hole's impedance equals
    // the box's, and the number that says where that is is the box's own resonance -- the
    // frequency at which the box's stiffness is what the cone is working against. So a
    // cabinet that is nearly all hole gets a corner well above its fc and stops loading
    // its cone from the bottom octave up, and a 4x12 with a part back panel barely
    // changes. How open it is when it is open is the cabinet's.
    if (backOff)
    {
        const auto vas = cms * Physics::airDensity * Physics::speedOfSound * Physics::speedOfSound
                       * spec.sd * spec.sd;
        const auto boxedHz = spec.fs * std::sqrt (1.0f + vas / juce::jmax (0.001f, boxLitres * 0.001f));
        const auto openness = juce::jlimit (0.0f, 1.0f, layout.openBack);

        c.portLeak = openness * Dsp::twoPi * boxedHz * boxCompliance;
    }
}

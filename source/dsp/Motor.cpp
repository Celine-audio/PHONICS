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

    surroundFilter.reset();
    capFilter.reset();

    for (auto& zone : zoneMassFilter)
        for (auto& section : zone)
            section.reset();

    std::fill (ring.begin(), ring.end(), 0.0f);

    for (auto& zone : zoneRings)
        std::fill (zone.begin(), zone.end(), 0.0f);

    write = 0;
}

void Motor::build (const Physics::DriverSpec& spec, int conesOfThisSize, double sampleRate) noexcept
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

    // The cone's breakup: the fundamental radial mode and seven above it, each a resonance added to
    // the piston, in phase at its peak. A cone's modes are not harmonics -- a conical shell's come
    // closer together as they go up (ESTIMATE, the spacing of a paper cone's first radial modes) --
    // and a paper cone's loss lets them ring with a Q of five or six (1.8 times the speaker's
    // `breakupQ`), each lifted to its share of the presence (1.35 times its share; the two were set so
    // the Vintage 30 lands on Celestion's published curve within a decibel and a half from 2 to 8 kHz). Together they make the
    // presence region's rise a guitar speaker's curve has, `presenceDb` over the piston; between
    // neighbours, one past its peak and the next not yet at its own, they partly cancel, and that is
    // the run of peaks and dips a real cone's curve has. Above the last the cone stops following the
    // coil at all: the fourth-order top.
    constexpr std::array<float, numModes> ratios { 1.0f, 1.32f, 1.62f, 1.95f, 2.32f, 2.72f, 3.15f, 3.62f };
    constexpr std::array<float, numModes> shares { 0.55f, 0.75f, 0.7f, 0.65f, 0.55f, 0.45f, 0.35f, 0.28f };

    for (int i = 0; i < numModes; ++i)
    {
        const auto q = juce::jlimit (0.7f, 12.0f, 1.8f * spec.breakupQ / (1.0f + 0.08f * (float) i));
        modes[(size_t) i] = Dsp::Biquad::bandPass (spec.breakupHz * ratios[(size_t) i], q, sampleRate);
        modeGains[(size_t) i] = lift * shares[(size_t) i] * 1.35f;
    }

    // The surround's dip and the cap's notch: band-passes taken away, the depth asked for at their
    // centres (`1 + gain` of the cone there).
    const auto surroundHz = spec.surroundDipHz > 0.0f ? spec.surroundDipHz : 0.8f * spec.breakupHz;
    const auto capHz = spec.capNotchHz > 0.0f ? spec.capNotchHz : 1.15f * spec.hfRolloffHz;
    surroundFilter = Dsp::Biquad::bandPass (juce::jmin (surroundHz, 0.45f * (float) sampleRate), 4.0f, sampleRate);
    capFilter = Dsp::Biquad::bandPass (juce::jmin (capHz, 0.45f * (float) sampleRate), 5.0f, sampleRate);
    surroundGain = std::pow (10.0f, juce::jmin (0.0f, spec.surroundDipDb) / 20.0f) - 1.0f;
    capGain = std::pow (10.0f, juce::jmin (0.0f, spec.capNotchDb) / 20.0f) - 1.0f;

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

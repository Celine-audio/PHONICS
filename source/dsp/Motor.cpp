#include "Motor.h"

#include <algorithm>

void Motor::prepare (int size)
{
    ring.assign ((size_t) size, 0.0f);
    ringMask = size - 1;
    write = 0;
}

void Motor::reset() noexcept
{
    // The motion only. The constants were built by `build` and are still the ones this
    // model runs on -- clearing them here would leave a rebuilt engine with no motor.
    state = {};
    coneMassFilter.reset();

    for (auto& mode : modes)
        mode.reset();

    std::fill (ring.begin(), ring.end(), 0.0f);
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
    c.inductanceOverDt = spec.le / dt;
    c.invImpedance = 1.0f / (spec.re + c.inductanceOverDt);

    deriveBox (spec, totalCones, layout, backOff, sampleRate);

    // The cone's breakup ladder: the fundamental radial mode and four harmonics of it,
    // each weaker and broader than the last. Above the first one the cone is no longer
    // pistonic, and this is the only place that is said.
    constexpr std::array<float, numModes> ratios { 1.0f, 1.95f, 3.05f, 4.60f, 6.40f };
    constexpr std::array<float, numModes> gainsDb { -8.0f, -12.0f, -15.0f, -18.0f, -21.0f };

    for (int i = 0; i < numModes; ++i)
    {
        const auto q = juce::jlimit (0.7f, 10.0f, spec.breakupQ / (1.0f + 0.35f * (float) i));
        auto& mode = modes[(size_t) i];
        mode = Dsp::Biquad::highPass (spec.breakupHz * ratios[(size_t) i], q, sampleRate);
        mode.scale (std::pow (10.0f, gainsDb[(size_t) i] / 20.0f));
    }

    coneMassFilter = Dsp::Biquad::lowPass (spec.hfRolloffHz, 0.7f, sampleRate);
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

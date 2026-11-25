#include <dsp/PhysicalCabinet.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

/*
    A control that moves must not be heard as a click.

    Every knob on the page goes into a model whose gains, filter coefficients and
    delay lengths are all derived from it, so a step in one of them is a step in the
    output unless something is done about it. This measures that something.

    **Measured as curvature, not as a jump.** A 300 Hz tone's first difference is its own
    slope, so the largest sample-to-sample jump in a steady tone is the tone, not a fault.
    The second difference is nearly zero for anything band-limited and enormous for a
    discontinuity, which makes the ratio between the two a signal-to-click figure and not
    a signal-to-signal one.

    The cases separate into continuous controls, which are interpolated inside the model
    (`PhysicalCabinet::settle`) and must end up indistinguishable from the tone, and
    switched ones -- cabinet and capsule -- which cannot be interpolated and are covered
    by a ten-millisecond fade instead. Those are held to a lower standard on purpose: a
    fade is not a click, but it is not nothing either.
*/

namespace
{
    constexpr double rate = 48000.0;
    constexpr int blockSize = 512;
    constexpr float amplitude = 0.08f;
    constexpr double toneHz = 300.0;

    struct Probe
    {
        PhysicalCabinet engine;
        std::vector<float> in, left, right;
        double phase = 0.0;

        explicit Probe (const PhysicalCabinet::Settings& initial)
        {
            engine.prepare (rate);
            engine.setSettings (initial);

            in.assign ((size_t) blockSize, 0.0f);
            left.assign ((size_t) blockSize, 0.0f);
            right.assign ((size_t) blockSize, 0.0f);
        }

        /** Processes `blocks` blocks of the tone and returns the largest curvature seen. */
        float run (int blocks)
        {
            const auto phaseStep = 2.0 * juce::MathConstants<double>::pi * toneHz / rate;

            auto worst = 0.0f;

            for (int b = 0; b < blocks; ++b)
            {
                for (int i = 0; i < blockSize; ++i)
                {
                    in[(size_t) i] = amplitude * (float) std::sin (phase);
                    phase += phaseStep;
                    left[(size_t) i] = 0.0f;
                    right[(size_t) i] = 0.0f;
                }

                engine.process (in.data(), left.data(), right.data(), blockSize);

                for (int i = 0; i < blockSize; ++i)
                {
                    const auto value = left[(size_t) i];
                    const auto first = value - previousValue;
                    worst = juce::jmax (worst, std::abs (first - previousSlope));
                    previousSlope = first;
                    previousValue = value;
                }
            }

            return worst;
        }

        float previousValue = 0.0f;
        float previousSlope = 0.0f;
    };

    struct Result
    {
        float before = 0.0f;
        float after = 0.0f;
    };

    /** Moves one control once, in the middle of a steady tone, and measures the curvature
        before and after. */
    template <typename Change>
    Result stepControl (const PhysicalCabinet::Settings& initial, Change change)
    {
        Probe probe (initial);

        probe.run (24); // settle

        const auto before = probe.run (8);

        auto changed = initial;
        change (changed);
        probe.engine.setSettings (changed);

        const auto after = probe.run (24);

        return { before, after };
    }
}

TEST_CASE ("A continuous physics control does not click", "[physics][controls]")
{
    // A 4x12 at 7 cm with the room at its default 35%: every path in the model is
    // running, so nothing can hide behind a control that happens not to reach it.
    auto base = PhysicalCabinet::Settings {};
    base.cabinet = Physics::Preset::usTrad;
    base.mics[0].model = 0;
    base.mics[0].distanceCm = 7.0f;
    base.roomMix = 0.35f;

    const auto check = [] (const char* name, Result result)
    {
        INFO (name << ": " << result.before << " before, " << result.after << " after");
        CHECK (result.after < result.before * 8.0f + 1.0e-4f);
    };

    check ("drive", stepControl (base, [] (auto& s) { s.driveDb = 9.0f; }));
    check ("distance", stepControl (base, [] (auto& s) { s.mics[0].distanceCm = 20.0f; }));
    check ("offsetX", stepControl (base, [] (auto& s) { s.mics[0].offsetXCm = 9.0f; }));
    check ("offsetY", stepControl (base, [] (auto& s) { s.mics[0].offsetYCm = -9.0f; }));
    check ("angle", stepControl (base, [] (auto& s) { s.mics[0].angleDegrees = 40.0f; }));
    check ("roomMix", stepControl (base, [] (auto& s) { s.roomMix = 1.0f; }));
    check ("roomSize", stepControl (base, [] (auto& s) { s.roomSize = 0.95f; }));
    check ("roomDamping", stepControl (base, [] (auto& s) { s.roomDamping = 0.9f; }));
}

TEST_CASE ("Changing cabinet or capsule is faded, not stepped", "[physics][controls]")
{
    // These two cannot be interpolated -- a different cabinet is a different model, not a
    // different number in this one -- so they are faded out and back in. That is allowed
    // to be measurable; it is not allowed to be a step in the waveform.
    auto base = PhysicalCabinet::Settings {};
    base.cabinet = Physics::Preset::usTrad;
    base.mics[0].model = 0;
    base.mics[0].distanceCm = 7.0f;
    base.roomMix = 0.35f;

    const auto check = [] (const char* name, Result result)
    {
        INFO (name << ": " << result.before << " before, " << result.after << " after");
        CHECK (result.after < result.before * 8.0f + 1.0e-4f);
    };

    check ("mic", stepControl (base, [] (auto& s) { s.mics[0].model = 1; }));
    check ("cabinet", stepControl (base, [] (auto& s) { s.cabinet = 0; }));

    for (int cabinet = 0; cabinet < Physics::numCabinets; ++cabinet)
        check ("cabinet sweep", stepControl (base, [cabinet] (auto& s) { s.cabinet = cabinet; }));

    for (int mic = 0; mic < Physics::numMics; ++mic)
        check ("mic sweep", stepControl (base, [mic] (auto& s) { s.mics[0].model = mic; }));
}

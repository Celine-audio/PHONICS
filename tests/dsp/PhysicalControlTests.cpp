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

namespace
{
    /** Moves the settings a little every block for `steps` blocks, as a drag on the page does, and
        returns the worst curvature against the steady tone's at either end: a drag is a step every
        block, which one step does not show. */
    template <typename Move>
    float dragRatio (const PhysicalCabinet::Settings& initial, Move move, int steps = 60)
    {
        Probe probe (initial);
        probe.run (24);
        const auto before = probe.run (8);

        auto worst = 0.0f;

        for (int s = 0; s <= steps; ++s)
        {
            auto next = initial;
            move (next, (float) s / (float) steps);
            probe.engine.setSettings (next);
            worst = juce::jmax (worst, probe.run (1));
        }

        probe.run (16);
        const auto after = probe.run (8);
        return worst / juce::jmax (1.0e-7f, juce::jmax (before, after));
    }
}

TEST_CASE ("A control dragged does not crackle", "[physics][controls]")
{
    // Every block a new value, for a second: what a knob or a number box being dragged sends. The
    // curvature may rise a little -- a moving microphone or cabinet is a moving delay, which is a
    // Doppler shift -- but a click is tens or hundreds of times the tone's.
    auto base = PhysicalCabinet::Settings {};
    base.cabinet = Physics::Preset::usTrad;
    base.mics[0].distanceCm = 7.0f;
    base.roomMix = 0.35f;

    const auto check = [] (const char* name, float ratio)
    {
        INFO (name << ": " << ratio << " times the steady tone's curvature");
        CHECK (ratio < 4.0f);
    };

    check ("distance", dragRatio (base, [] (auto& s, float t) { s.mics[0].distanceCm = 5.0f + 20.0f * t; }));
    check ("offsetX", dragRatio (base, [] (auto& s, float t) { s.mics[0].offsetXCm = -25.0f + 50.0f * t; }));
    check ("angle", dragRatio (base, [] (auto& s, float t) { s.mics[0].angleDegrees = -40.0f + 80.0f * t; }));
    check ("roomSize", dragRatio (base, [] (auto& s, float t) { s.roomSize = 0.1f + 0.9f * t; }));
    check ("cabX", dragRatio (base, [] (auto& s, float t) { s.cabX = 0.1f + 0.8f * t; }));
    check ("cabAngle", dragRatio (base, [] (auto& s, float t) { s.cabAngleDegrees = -60.0f + 120.0f * t; }));

    // The room microphone across the floor: reflections pass each other as it goes. Each keeps its
    // own tap, so passing is not a swap (it was five times the tone's before).
    check ("roomMicX", dragRatio (base, [] (auto& s, float t) { s.roomMics[0].x = 0.1f + 0.8f * t; }));
    check ("roomMicY", dragRatio (base, [] (auto& s, float t) { s.roomMics[0].y = 0.1f + 0.8f * t; }));
}

TEST_CASE ("A built cabinet edited while it plays is walked, not faded", "[physics][controls]")
{
    // The same cabinet with different numbers -- a size, a speaker's place, a port's length, the
    // slant, the openness -- is walked to like a knob. It used to be a new model each time, a fade
    // to silence and back for every block of a drag.
    auto base = PhysicalCabinet::Settings {};
    base.customLayout = true;
    base.layout = Physics::layoutFor (Physics::Preset::britDbs115);
    base.mics[0].distanceCm = 7.0f;
    base.roomMix = 0.35f;

    auto changed = base;
    changed.layout.widthM += 0.05f;
    changed.layout.ports[0].lengthM += 0.03f;
    changed.layout.tuningHz = Physics::portTuningHz (changed.layout.ports, changed.layout.portCount, changed.layout.boxLitres);
    REQUIRE_FALSE (base.isStructurallyDifferentFrom (changed));

    // A speaker more, or a port less, is a different cabinet: that one is faded.
    auto bigger = base;
    bigger.layout.count = 0;
    REQUIRE (base.isStructurallyDifferentFrom (bigger));

    // And starting to build on a preset changes nothing until something is edited.
    auto preset = base;
    preset.customLayout = false;
    preset.cabinet = Physics::Preset::britDbs115;
    REQUIRE_FALSE (preset.isStructurallyDifferentFrom (base));

    const auto check = [] (const char* name, float ratio)
    {
        INFO (name << ": " << ratio << " times the steady tone's curvature");
        CHECK (ratio < 4.0f);
    };

    check ("box width", dragRatio (base, [] (auto& s, float t) { s.layout.widthM = 0.606f + 0.1f * t; }));
    check ("box depth", dragRatio (base, [] (auto& s, float t)
    {
        s.layout.depthM = 0.37f + 0.1f * t;
        s.layout.boxLitres = Physics::internalLitres (s.layout.widthM, s.layout.heightM, s.layout.depthM);
        s.layout.tuningHz = Physics::portTuningHz (s.layout.ports, s.layout.portCount, s.layout.boxLitres);
    }));
    check ("speaker place", dragRatio (base, [] (auto& s, float t) { s.layout.drivers[0].y = 0.06f - 0.05f * t; }));
    check ("port length", dragRatio (base, [] (auto& s, float t)
    {
        s.layout.ports[0].lengthM = 0.05f + 0.1f * t;
        s.layout.tuningHz = Physics::portTuningHz (s.layout.ports, s.layout.portCount, s.layout.boxLitres);
    }));
    check ("slant", dragRatio (base, [] (auto& s, float t) { s.layout.slantDegrees = 15.0f * t; }));

    // The drag starts where the hole is: a jump to the drag's first value would be a step, which
    // the step tests hold to their own limit, not a drag.
    auto open = base;
    open.openBack = true;
    open.layout.openBack = 0.1f;
    check ("openness", dragRatio (open, [] (auto& s, float t) { s.layout.openBack = 0.1f + 0.8f * t; }));
}


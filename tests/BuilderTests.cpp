#include "helpers/test_helpers.h"

#include <Parameters.h>
#include <PluginProcessor.h>
#include <dsp/PhysicalCabinet.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

/*
    The cab builder: a cabinet as a layout rather than a menu entry. What has to hold is
    that a preset and the same box built by hand are the same model, that sizes mix, and
    that what is built is what is saved and what is heard.
*/

namespace
{
    constexpr double rate = 48000.0;
    constexpr int length = 24000;

    std::vector<float> render (const PhysicalCabinet::Settings& settings)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        std::vector<float> in ((size_t) length), left ((size_t) length), right ((size_t) length);
        juce::Random random (7);

        for (auto& x : in)
            x = 0.1f * (random.nextFloat() * 2.0f - 1.0f);

        engine.process (in.data(), left.data(), right.data(), length);
        return left;
    }

    float rms (const std::vector<float>& signal)
    {
        auto energy = 0.0;

        for (const auto x : signal)
            energy += (double) x * (double) x;

        return (float) std::sqrt (energy / (double) signal.size());
    }

    bool finite (const std::vector<float>& signal)
    {
        for (const auto x : signal)
            if (! std::isfinite (x))
                return false;

        return true;
    }

    PhysicalCabinet::Settings dry()
    {
        PhysicalCabinet::Settings settings;
        settings.roomMix = 0.0f;
        return settings;
    }
}

//==============================================================================
TEST_CASE ("Builder: every preset built by hand is the preset", "[builder]")
{
    for (int c = 0; c < Physics::numCabinets; ++c)
    {
        auto preset = dry();
        preset.cabinet = c;

        auto built = preset;
        built.customLayout = true;
        built.layout = Physics::layoutFor (c);

        const auto a = render (preset);
        const auto b = render (built);

        auto worst = 0.0f;

        for (size_t i = 0; i < a.size(); ++i)
            worst = juce::jmax (worst, std::abs (a[i] - b[i]));

        INFO (Physics::cabinetNames[(size_t) c]);
        CHECK (worst == 0.0f);
    }
}

TEST_CASE ("Builder: sizes mix, and each is heard", "[builder]")
{
    auto settings = dry();
    settings.customLayout = true;
    settings.mics[0].offsetXCm = 0.0f;
    settings.mics[0].offsetYCm = 0.0f;
    settings.mics[0].distanceCm = 20.0f;

    auto& layout = settings.layout;
    layout = Physics::layoutFor (Physics::Preset::lemon);   // a 1x12's box
    layout.widthM = 0.70f;
    layout.heightM = 0.60f;
    layout.count = 2;
    layout.drivers[0] = { Physics::size12, -0.16f, 0.0f };
    layout.drivers[1] = { Physics::size12, 0.16f, 0.0f };

    const auto twelves = render (settings);

    layout.drivers[1].size = Physics::size8;
    const auto mixed = render (settings);

    layout.drivers[1].size = Physics::size10;
    const auto withTen = render (settings);

    layout.drivers[0].size = Physics::size15;
    const auto fifteenAndTen = render (settings);

    for (const auto* signal : { &twelves, &mixed, &withTen, &fifteenAndTen })
    {
        CHECK (finite (*signal));
        CHECK (rms (*signal) > 1.0e-4f);
    }

    // A different speaker in the second hole is a different cabinet.
    const auto difference = [] (const std::vector<float>& a, const std::vector<float>& b)
    {
        auto energy = 0.0;

        for (size_t i = 0; i < a.size(); ++i)
            energy += (double) (a[i] - b[i]) * (double) (a[i] - b[i]);

        return (float) std::sqrt (energy / (double) a.size());
    };

    CHECK (difference (twelves, mixed) > 0.05f * rms (twelves));
    CHECK (difference (mixed, withTen) > 0.05f * rms (twelves));
    CHECK (difference (withTen, fifteenAndTen) > 0.05f * rms (twelves));
}

TEST_CASE ("Builder: an empty box is silent rather than broken", "[builder]")
{
    auto settings = dry();
    settings.customLayout = true;
    settings.layout = Physics::layoutFor (Physics::Preset::lemon);
    settings.layout.count = 0;

    const auto out = render (settings);
    CHECK (finite (out));
}

TEST_CASE ("Builder: a layout is held to the builder's limits", "[builder]")
{
    Physics::CabinetLayout layout;
    layout.widthM = 4.0f;
    layout.heightM = std::numeric_limits<float>::quiet_NaN();
    layout.depthM = 0.01f;
    layout.count = 12;

    for (auto& d : layout.drivers)
        d = { 9, 5.0f, -5.0f };

    const auto held = Physics::constrain (layout);

    CHECK (juce::exactlyEqual (held.widthM, Physics::maxWidthM));
    CHECK (std::isfinite (held.heightM));
    CHECK (juce::exactlyEqual (held.depthM, Physics::minDepthM));
    CHECK (held.count == Physics::maxLayoutDrivers);

    for (int i = 0; i < held.count; ++i)
    {
        const auto& d = held.drivers[(size_t) i];
        const auto radius = 0.5f * Physics::sizeDiametersM[(size_t) d.size];

        CHECK (d.size == Physics::size15);
        CHECK (std::abs (d.x) + radius <= 0.5f * held.widthM + 1.0e-5f);
        CHECK (std::abs (d.y) + radius <= 0.5f * held.heightM + 1.0e-5f);
    }

    // And the microphone can reach every cone of the biggest box there is.
    auto biggest = Physics::CabinetLayout {};
    biggest.widthM = Physics::maxWidthM;
    biggest.heightM = Physics::maxHeightM;
    CHECK (0.5f * biggest.widthM * 100.0f <= 40.0f + 1.0e-3f);
    CHECK (0.5f * biggest.heightM * 100.0f <= 60.0f + 1.0e-3f);
}

TEST_CASE ("Builder: a built cabinet survives the session", "[builder][state]")
{
    PluginProcessor source;

    auto layout = Physics::layoutFor (Physics::Preset::lemon);
    layout.widthM = 0.55f;
    layout.count = 2;
    layout.drivers[0] = { Physics::size8, -0.12f, 0.05f };
    layout.drivers[1] = { Physics::size12, 0.10f, -0.02f };

    source.setCustomLayout (layout);
    source.getAPVTS().getParameter (ParamID::physCustom)->setValueNotifyingHost (1.0f);

    juce::MemoryBlock state;
    source.getStateInformation (state);

    PluginProcessor destination;
    destination.setStateInformation (state.getData(), (int) state.getSize());

    CHECK (destination.getCustomLayout() == Physics::constrain (layout));
    CHECK (destination.getPhysicsSettings().customLayout);
    CHECK (destination.getEffectiveLayout() == Physics::constrain (layout));
}

TEST_CASE ("Builder: an old session opens with the builder on its preset", "[builder][state]")
{
    PluginProcessor source;
    source.getAPVTS().getParameter (ParamID::physCabinet)->setValueNotifyingHost (
        source.getAPVTS().getParameter (ParamID::physCabinet)->convertTo0to1 (5.0f));

    auto tree = source.getAPVTS().copyState();
    const auto xml = tree.createXml();

    juce::MemoryBlock state;
    juce::AudioProcessor::copyXmlToBinary (*xml, state);

    PluginProcessor destination;
    destination.setStateInformation (state.getData(), (int) state.getSize());

    CHECK (destination.getCustomLayout() == Physics::layoutFor (5));
    CHECK_FALSE (destination.getPhysicsSettings().customLayout);
}

TEST_CASE ("Builder: the microphone goes with the cone it is over", "[builder]")
{
    PluginProcessor plugin;
    plugin.startCustomFromPreset();

    auto layout = plugin.getCustomLayout();
    REQUIRE (layout.count > 1);

    auto& apvts = plugin.getAPVTS();
    const auto setCm = [&] (const char* id, float cm)
    {
        auto* parameter = apvts.getParameter (id);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (cm));
    };

    // Over the second cone.
    setCm (ParamID::physOffsetX, layout.drivers[1].x * 100.0f);
    setCm (ParamID::physOffsetY, layout.drivers[1].y * 100.0f);

    layout.drivers[1].x -= 0.05f;
    layout.drivers[1].y -= 0.03f;
    const auto expected = Physics::constrain (layout).drivers[1];
    plugin.setCustomLayout (layout);

    CHECK (std::abs (apvts.getRawParameterValue (ParamID::physOffsetX)->load() - expected.x * 100.0f) < 0.11f);
    CHECK (std::abs (apvts.getRawParameterValue (ParamID::physOffsetY)->load() - expected.y * 100.0f) < 0.11f);

    // A cone the microphone is not over moves alone.
    const auto before = apvts.getRawParameterValue (ParamID::physOffsetX)->load();
    layout = plugin.getCustomLayout();
    layout.drivers[0].x += 0.02f;
    plugin.setCustomLayout (layout);

    CHECK (juce::exactlyEqual (apvts.getRawParameterValue (ParamID::physOffsetX)->load(), before));
}

TEST_CASE ("Builder: the processor runs what was built", "[builder][audio]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (rate, 512);

    auto layout = Physics::layoutFor (Physics::Preset::usTrad);
    layout.count = 1;
    layout.drivers[0] = { Physics::size8, 0.0f, 0.0f };
    plugin.setCustomLayout (layout);
    plugin.getAPVTS().getParameter (ParamID::physCustom)->setValueNotifyingHost (1.0f);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    juce::Random random (3);

    auto energy = 0.0;

    for (int block = 0; block < 60; ++block)
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 512; ++i)
                buffer.setSample (c, i, 0.1f * (random.nextFloat() * 2.0f - 1.0f));

        plugin.processBlock (buffer, midi);

        for (int i = 0; i < 512; ++i)
        {
            REQUIRE (std::isfinite (buffer.getSample (0, i)));
            energy += buffer.getSample (0, i) * buffer.getSample (0, i);
        }
    }

    CHECK (energy > 1.0e-3);
    CHECK (plugin.getEffectiveLayout().drivers[0].size == Physics::size8);
}

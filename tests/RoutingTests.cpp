#include "helpers/test_helpers.h"

#include <Parameters.h>
#include <PluginProcessor.h>
#include <dsp/PhysicalCabinet.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

namespace
{
    constexpr double rate = 48000.0;

    std::vector<float> noise (int length, int seed = 11)
    {
        std::vector<float> in ((size_t) length);
        juce::Random random (seed);

        for (auto& x : in)
            x = 0.2f * (random.nextFloat() * 2.0f - 1.0f);

        return in;
    }

    float rms (const float* data, int n)
    {
        double sum = 0.0;

        for (int i = 0; i < n; ++i)
            sum += (double) data[i] * (double) data[i];

        return (float) std::sqrt (sum / (double) juce::jmax (1, n));
    }
}

TEST_CASE ("Routing: single stereo output bus with no multi-output stems", "[routing]")
{
    PluginProcessor plugin;
    REQUIRE (plugin.getBusCount (true) == 1);
    REQUIRE (plugin.getBusCount (false) == 1);
    CHECK (plugin.getMainBusNumInputChannels() == 2);
    CHECK (plugin.getMainBusNumOutputChannels() == 2);
}

TEST_CASE ("Routing: close microphone panning places signal left, centre or right", "[routing]")
{
    constexpr int length = 4096;
    const auto in = noise (length);

    auto runWithPan = [&in] (float pan)
    {
        PhysicalCabinet::Settings settings;
        settings.cabinet = Physics::Preset::usTrad;
        settings.roomMix = 0.0f;
        settings.mics[0].enabled = true;
        settings.mics[0].pan = pan;

        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        std::vector<float> left (length), right (length);
        engine.process (in.data(), left.data(), right.data(), length);
        return std::pair { rms (left.data(), length), rms (right.data(), length) };
    };

    const auto [cL, cR] = runWithPan (0.0f);
    const auto [lL, lR] = runWithPan (-1.0f);
    const auto [rL, rR] = runWithPan (1.0f);

    CHECK (cL > 0.005f);
    CHECK (std::abs (cL - cR) < 1.0e-6f);

    CHECK (lL > cL * 1.35f);
    CHECK (lR < 1.0e-6f);

    CHECK (rR > cR * 1.35f);
    CHECK (rL < 1.0e-6f);
}

TEST_CASE ("Routing: Stereo mode sums input to mono and allows pan and stereo room", "[routing]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (rate, 512);

    auto* pan1 = plugin.getAPVTS().getParameter (ParamID::physPan1);
    auto* roomMode = plugin.getAPVTS().getParameter (ParamID::physRoomMicMode);
    auto* roomMix = plugin.getAPVTS().getParameter (ParamID::physRoomMix);
    pan1->setValueNotifyingHost (pan1->convertTo0to1 (-1.0f));
    roomMode->setValueNotifyingHost (roomMode->convertTo0to1 (1.0f));
    roomMix->setValueNotifyingHost (roomMix->convertTo0to1 (0.0f));

    CHECK_FALSE (plugin.isDualMono());
    CHECK_FALSE (plugin.isStereoControlsLocked());
    CHECK (plugin.getPhysicsSettings().roomMicMode == 1);
    CHECK (std::abs (plugin.getPhysicsSettings().mics[0].pan - (-1.0f)) < 1.0e-4f);

    // Opposite-polarity stereo input cancels to silence under (L + R) / 2 mono sum.
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    const auto sig = noise (512, 7);

    float peak = 0.0f;

    for (int block = 0; block < 10; ++block)
    {
        for (int i = 0; i < 512; ++i)
        {
            buffer.setSample (0, i, sig[(size_t) i]);
            buffer.setSample (1, i, -sig[(size_t) i]);
        }

        plugin.processBlock (buffer, midi);
        peak = juce::jmax (peak, buffer.getMagnitude (0, 512));
    }

    CHECK (peak < 1.0e-6f);
}

TEST_CASE ("Routing: Dual Mono processes L and R independently and locks pan and room mode", "[routing]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (rate, 512);

    auto* routing = plugin.getAPVTS().getParameter (ParamID::routing);
    auto* pan1 = plugin.getAPVTS().getParameter (ParamID::physPan1);
    auto* roomMode = plugin.getAPVTS().getParameter (ParamID::physRoomMicMode);

    pan1->setValueNotifyingHost (pan1->convertTo0to1 (-0.75f));
    roomMode->setValueNotifyingHost (roomMode->convertTo0to1 (1.0f));
    routing->setValueNotifyingHost (routing->convertTo0to1 (1.0f)); // Dual Mono

    CHECK (plugin.isDualMono());
    CHECK (plugin.isStereoControlsLocked());
    CHECK (plugin.getPhysicsSettings().roomMicMode == 0);
    CHECK (juce::exactlyEqual (plugin.getPhysicsSettings().mics[0].pan, 0.0f));

    // Signal on L only produces output on L only (exact channel isolation).
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    const auto sig = noise (512, 23);

    float leftPeak = 0.0f, rightPeak = 0.0f;

    for (int block = 0; block < 20; ++block)
    {
        buffer.clear();

        for (int i = 0; i < 512; ++i)
            buffer.setSample (0, i, sig[(size_t) i]);

        plugin.processBlock (buffer, midi);
        leftPeak = juce::jmax (leftPeak, buffer.getMagnitude (0, 0, 512));
        rightPeak = juce::jmax (rightPeak, buffer.getMagnitude (1, 0, 512));
    }

    CHECK (leftPeak > 0.005f);
    CHECK (rightPeak < 1.0e-6f);

    // Switching back to Stereo restores the user's saved pan and room pair settings.
    routing->setValueNotifyingHost (routing->convertTo0to1 (0.0f));
    CHECK_FALSE (plugin.isDualMono());
    CHECK (plugin.getPhysicsSettings().roomMicMode == 1);
    CHECK (std::abs (plugin.getPhysicsSettings().mics[0].pan - (-0.75f)) < 1.0e-4f);
}

TEST_CASE ("Routing: mono bus locks room mode and pan to mono", "[routing]")
{
    PluginProcessor plugin;

    auto* mode = plugin.getAPVTS().getParameter (ParamID::physRoomMicMode);
    auto* pan1 = plugin.getAPVTS().getParameter (ParamID::physPan1);
    mode->setValueNotifyingHost (mode->convertTo0to1 (1.0f));
    pan1->setValueNotifyingHost (pan1->convertTo0to1 (0.5f));

    auto layout = plugin.getBusesLayout();
    layout.getChannelSet (true, 0) = juce::AudioChannelSet::mono();
    layout.getChannelSet (false, 0) = juce::AudioChannelSet::mono();
    REQUIRE (plugin.setBusesLayout (layout));
    plugin.prepareToPlay (rate, 512);

    CHECK (plugin.isMonoOutput());
    CHECK (plugin.isStereoControlsLocked());
    CHECK (plugin.getPhysicsSettings().roomMicMode == 0);
    CHECK (juce::exactlyEqual (plugin.getPhysicsSettings().mics[0].pan, 0.0f));

    layout.getChannelSet (true, 0) = juce::AudioChannelSet::stereo();
    layout.getChannelSet (false, 0) = juce::AudioChannelSet::stereo();
    REQUIRE (plugin.setBusesLayout (layout));
    plugin.prepareToPlay (rate, 512);

    CHECK_FALSE (plugin.isMonoOutput());
    CHECK (plugin.getPhysicsSettings().roomMicMode == 1);
    CHECK (std::abs (plugin.getPhysicsSettings().mics[0].pan - 0.5f) < 1.0e-4f);
}

TEST_CASE ("Rear miking: open-back rear mic is active and distinct, closed-back rear mic is darker", "[routing]")
{
    constexpr int length = 4096;
    const auto in = noise (length, 99);

    auto runCab = [&in] (bool openBack, bool rearMic)
    {
        PhysicalCabinet::Settings settings;
        settings.cabinet = Physics::Preset::usDeluxe;
        settings.openBack = openBack;
        settings.roomMix = 0.0f;
        settings.mics[0].enabled = true;
        settings.mics[0].rear = rearMic;

        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        std::vector<float> left (length), right (length);
        engine.process (in.data(), left.data(), right.data(), length);
        return left;
    };

    const auto openFront = runCab (true, false);
    const auto openRear = runCab (true, true);
    const auto closedFront = runCab (false, false);
    const auto closedRear = runCab (false, true);

    CHECK (rms (openRear.data(), length) > 0.005f);
    CHECK (rms (closedRear.data(), length) > 0.001f);

    // Behind a closed-back cab, the box shadows high frequencies strongly vs front miking.
    auto highEnergy = [] (const std::vector<float>& x)
    {
        double sum = 0.0;
        for (size_t i = 1; i < x.size(); ++i)
        {
            const auto d = (double) x[i] - (double) x[i - 1];
            sum += d * d;
        }
        return sum / juce::jmax (1.0e-12, (double) rms (x.data(), (int) x.size()) * rms (x.data(), (int) x.size()) * (double) x.size());
    };

    CHECK (highEnergy (closedRear) < highEnergy (closedFront) * 0.6);
    CHECK (std::abs (rms (openFront.data(), length) - rms (openRear.data(), length)) > 1.0e-4f);
}

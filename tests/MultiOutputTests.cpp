#include "helpers/test_helpers.h"

#include <Parameters.h>
#include <PluginProcessor.h>
#include <dsp/PhysicalCabinet.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

/*
    Every microphone on an output of its own: the four close microphones and the two room
    microphones, each a mono bus a host can turn on. What has to hold is that each is exactly that
    microphone's part of the mix -- so they sum to it -- that asking for them changes nothing in the
    mix, and that a mono output is one room microphone.
*/

namespace
{
    constexpr double rate = 48000.0;

    PhysicalCabinet::Settings twoMicsAndAPair()
    {
        PhysicalCabinet::Settings settings;
        settings.cabinet = Physics::Preset::usTrad;
        settings.mics[1].enabled = true;
        settings.mics[1].model = 4;
        settings.mics[1].offsetXCm = 18.5f;
        settings.mics[1].levelDb = -3.0f;
        settings.mics[1].invert = true;
        settings.roomMix = 0.5f;
        settings.roomMicMode = 1;
        return settings;
    }

    std::vector<float> noise (int length)
    {
        std::vector<float> in ((size_t) length);
        juce::Random random (11);

        for (auto& x : in)
            x = 0.2f * (random.nextFloat() * 2.0f - 1.0f);

        return in;
    }
}

TEST_CASE ("Multi-output: each microphone's output is its part of the mix", "[outputs]")
{
    constexpr int length = 8192;
    const auto in = noise (length);

    PhysicalCabinet engine;
    engine.prepare (rate);
    engine.setSettings (twoMicsAndAPair());

    std::vector<float> left (length), right (length);
    std::array<std::vector<float>, PhysicalCabinet::numStems> outs;
    PhysicalCabinet::Stems stems {};

    for (int s = 0; s < PhysicalCabinet::numStems; ++s)
    {
        outs[(size_t) s].assign (length, 1.0f);   // anything: every sample is written
        stems[(size_t) s] = outs[(size_t) s].data();
    }

    engine.process (in.data(), left.data(), right.data(), length, &stems);

    auto worst = 0.0f, loudest = 0.0f;

    for (int i = 0; i < length; ++i)
    {
        const auto close = outs[0][(size_t) i] + outs[1][(size_t) i] + outs[2][(size_t) i] + outs[3][(size_t) i];
        worst = juce::jmax (worst, std::abs (close + outs[PhysicalCabinet::roomStemA][(size_t) i] - left[(size_t) i]),
                            std::abs (close + outs[PhysicalCabinet::roomStemB][(size_t) i] - right[(size_t) i]));
        loudest = juce::jmax (loudest, std::abs (left[(size_t) i]));
    }

    INFO ("largest difference " << worst << " against a peak of " << loudest);
    CHECK (loudest > 0.01f);
    CHECK (worst < 1.0e-5f * loudest + 1.0e-7f);

    // The microphones that are off are silent, and so are the ones that are on, not.
    auto close2 = 0.0f, close3 = 0.0f;

    for (int i = 0; i < length; ++i)
    {
        close2 = juce::jmax (close2, std::abs (outs[1][(size_t) i]));
        close3 = juce::jmax (close3, std::abs (outs[2][(size_t) i]));
    }

    CHECK (close2 > 0.001f);
    CHECK (juce::exactlyEqual (close3, 0.0f));
}

TEST_CASE ("Multi-output: asking for the outputs changes nothing in the mix", "[outputs]")
{
    constexpr int length = 4096;
    const auto in = noise (length);

    const auto run = [&in] (bool withStems)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (twoMicsAndAPair());

        std::vector<float> left (length), right (length);
        std::array<std::vector<float>, PhysicalCabinet::numStems> outs;
        PhysicalCabinet::Stems stems {};

        for (int s = 0; s < PhysicalCabinet::numStems; ++s)
        {
            outs[(size_t) s].assign (length, 0.0f);
            stems[(size_t) s] = outs[(size_t) s].data();
        }

        engine.process (in.data(), left.data(), right.data(), length, withStems ? &stems : nullptr);
        left.insert (left.end(), right.begin(), right.end());
        return left;
    };

    const auto plain = run (false), split = run (true);

    for (size_t i = 0; i < plain.size(); ++i)
        REQUIRE (juce::exactlyEqual (plain[i], split[i]));
}

TEST_CASE ("Multi-output: a host can turn on each microphone's output", "[outputs]")
{
    PluginProcessor plugin;

    // The six are there, mono and off as the plugin opens.
    REQUIRE (plugin.getBusCount (false) == 1 + PhysicalCabinet::numStems);

    for (int bus = 1; bus < plugin.getBusCount (false); ++bus)
    {
        INFO (plugin.getBus (false, bus)->getName());
        CHECK_FALSE (plugin.getBus (false, bus)->isEnabled());
        CHECK (plugin.getBus (false, bus)->getName() == PluginProcessor::stemBusNames[(size_t) bus - 1]);
    }

    // Each mono or off; never stereo.
    auto layout = plugin.getBusesLayout();

    for (int bus = 1; bus < plugin.getBusCount (false); ++bus)
        layout.getChannelSet (false, bus) = juce::AudioChannelSet::mono();

    REQUIRE (plugin.setBusesLayout (layout));

    auto wrong = layout;
    wrong.getChannelSet (false, 1) = juce::AudioChannelSet::stereo();
    CHECK_FALSE (plugin.checkBusesLayoutSupported (wrong));

    // On, they carry their microphones: Close 1 and Room A play, Close 2 (switched off) does not.
    plugin.prepareToPlay (rate, 512);

    const auto channels = plugin.getTotalNumOutputChannels();
    REQUIRE (channels == 2 + PhysicalCabinet::numStems);

    juce::AudioBuffer<float> buffer (channels, 512);
    juce::MidiBuffer midi;
    juce::Random random (5);
    float close1 = 0.0f, close2 = 0.0f, roomA = 0.0f;

    for (int block = 0; block < 40; ++block)
    {
        buffer.clear();

        for (int i = 0; i < 512; ++i)
        {
            const auto x = 0.2f * (random.nextFloat() * 2.0f - 1.0f);
            buffer.setSample (0, i, x);
            buffer.setSample (1, i, x);
        }

        plugin.processBlock (buffer, midi);

        close1 = juce::jmax (close1, buffer.getMagnitude (plugin.getChannelIndexInProcessBlockBuffer (false, 1, 0), 0, 512));
        close2 = juce::jmax (close2, buffer.getMagnitude (plugin.getChannelIndexInProcessBlockBuffer (false, 2, 0), 0, 512));
        roomA = juce::jmax (roomA, buffer.getMagnitude (plugin.getChannelIndexInProcessBlockBuffer (false, 5, 0), 0, 512));
    }

    CHECK (close1 > 0.001f);
    CHECK (roomA > 0.0001f);
    CHECK (juce::exactlyEqual (close2, 0.0f));
}

TEST_CASE ("Multi-output: a mono output is one room microphone", "[outputs]")
{
    PluginProcessor plugin;

    auto* mode = plugin.getAPVTS().getParameter (ParamID::physRoomMicMode);
    mode->setValueNotifyingHost (mode->convertTo0to1 (1.0f));   // a pair asked for

    auto layout = plugin.getBusesLayout();
    layout.getChannelSet (true, 0) = juce::AudioChannelSet::mono();
    layout.getChannelSet (false, 0) = juce::AudioChannelSet::mono();
    REQUIRE (plugin.setBusesLayout (layout));
    plugin.prepareToPlay (rate, 512);

    CHECK (plugin.isMonoOutput());
    CHECK (plugin.getPhysicsSettings().roomMicMode == 0);

    // And back in stereo, the pair the parameter asks for.
    layout.getChannelSet (true, 0) = juce::AudioChannelSet::stereo();
    layout.getChannelSet (false, 0) = juce::AudioChannelSet::stereo();
    REQUIRE (plugin.setBusesLayout (layout));
    plugin.prepareToPlay (rate, 512);

    CHECK_FALSE (plugin.isMonoOutput());
    CHECK (plugin.getPhysicsSettings().roomMicMode == 1);
}

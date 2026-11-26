#include "helpers/test_helpers.h"

#include <plugin/IrExport.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

/*
    An exported IR is the model's own answer to an impulse, so a convolver loaded with it must play
    what the plugin plays -- at a quiet level, inside the speaker's linear range, which is the one
    thing a file can carry. These hold it to that, and the file to being what was rendered.
*/

namespace
{
    constexpr double rate = 48000.0;

    PhysicalCabinet::Settings twoMics()
    {
        PhysicalCabinet::Settings settings;
        settings.cabinet = Physics::Preset::usTrad;
        settings.mics[1].enabled = true;
        settings.mics[1].model = 2;
        settings.mics[1].offsetXCm = 18.5f;
        settings.mics[1].levelDb = -4.0f;
        settings.roomMix = 0.4f;
        settings.roomMicMode = 1;
        return settings;
    }
}

TEST_CASE ("IR export: a cab IR convolved is what the plugin plays", "[export]")
{
    const auto settings = twoMics();
    constexpr float trimDb = -3.0f;

    IrExport::Options options;
    const auto ir = IrExport::render (settings, trimDb, options, rate);
    REQUIRE (ir.getNumChannels() == 1);
    REQUIRE (ir.getNumSamples() > 1000);

    // The plugin's own output for a quiet signal, the room off as the cab IR has it.
    constexpr int length = 3000;
    std::vector<float> in ((size_t) length), left ((size_t) length), right ((size_t) length);
    juce::Random random (9);

    for (auto& x : in)
        x = 1.0e-3f * (random.nextFloat() * 2.0f - 1.0f);

    auto dry = settings;
    dry.roomMix = 0.0f;
    PhysicalCabinet engine;
    engine.prepare (rate);
    engine.setSettings (dry);
    engine.process (in.data(), left.data(), right.data(), length);

    const auto trim = juce::Decibels::decibelsToGain (trimDb);
    auto error = 0.0, energy = 0.0;

    for (int n = 0; n < length; ++n)
    {
        auto convolved = 0.0;

        for (int k = 0; k <= n && k < ir.getNumSamples(); ++k)
            convolved += (double) ir.getSample (0, k) * (double) in[(size_t) (n - k)];

        const auto played = (double) left[(size_t) n] * trim;
        error += (convolved - played) * (convolved - played);
        energy += played * played;
    }

    const auto relative = std::sqrt (error / juce::jmax (1.0e-30, energy));
    INFO ("relative error " << relative);
    CHECK (relative < 0.01);
}

TEST_CASE ("IR export: the room IR is stereo, as long as the room rings", "[export]")
{
    IrExport::Options cab, room;
    room.kind = IrExport::Options::Kind::roomStereo;

    const auto cabIr = IrExport::render (twoMics(), 0.0f, cab, rate);
    const auto roomIr = IrExport::render (twoMics(), 0.0f, room, rate);

    REQUIRE (roomIr.getNumChannels() == 2);
    CHECK (roomIr.getNumSamples() > cabIr.getNumSamples());

    // A pair: the two channels are two microphones, not one copied.
    auto difference = 0.0f;

    for (int i = 0; i < roomIr.getNumSamples(); ++i)
        difference = juce::jmax (difference, std::abs (roomIr.getSample (0, i) - roomIr.getSample (1, i)));

    CHECK (difference > 1.0e-4f);

    // Its tail ends faded, not cut.
    CHECK (std::abs (roomIr.getSample (0, roomIr.getNumSamples() - 1)) < 1.0e-6f);
}

TEST_CASE ("IR export: normalised is -1 dBFS, and the rate is the one asked for", "[export]")
{
    IrExport::Options options;
    options.normalise = true;
    options.sampleRate = 96000.0;

    const auto ir = IrExport::render (twoMics(), 0.0f, options, rate);
    CHECK (std::abs (ir.getMagnitude (0, ir.getNumSamples()) - juce::Decibels::decibelsToGain (-1.0f)) < 1.0e-4f);
    CHECK (juce::exactlyEqual (IrExport::rateFor (options, rate), 96000.0));

    // At twice the rate, twice the samples for the same quarter second (less the silent tail cut).
    IrExport::Options at48 = options;
    at48.sampleRate = 48000.0;
    CHECK (ir.getNumSamples() > IrExport::render (twoMics(), 0.0f, at48, rate).getNumSamples());
}

TEST_CASE ("IR export: the file is what was rendered", "[export]")
{
    IrExport::Options options;
    options.kind = IrExport::Options::Kind::roomStereo;
    const auto ir = IrExport::render (twoMics(), 0.0f, options, rate);

    const auto file = juce::File::createTempFile (".wav");
    REQUIRE (IrExport::writeWav (file, ir, rate).wasOk());

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    REQUIRE (reader != nullptr);
    CHECK (reader->numChannels == 2);
    CHECK (juce::exactlyEqual (reader->sampleRate, rate));
    CHECK (reader->lengthInSamples == ir.getNumSamples());

    juce::AudioBuffer<float> back (2, ir.getNumSamples());
    reader->read (&back, 0, ir.getNumSamples(), 0, true, true);

    for (int i = 0; i < ir.getNumSamples(); ++i)
        REQUIRE (juce::exactlyEqual (back.getSample (1, i), ir.getSample (1, i)));

    file.deleteFile();
}

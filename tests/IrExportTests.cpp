#include "helpers/test_helpers.h"

#include <plugin/IrExport.h>
#include <ui/ExportPanel.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <optional>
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
    IrExport::Options options;
    const auto ir = IrExport::render (settings, options);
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

    // The IR is normalised, so it is held to the plugin's output in shape: the one gain between the
    // two is fitted, and what is left over is the error.
    std::vector<double> convolved ((size_t) length, 0.0);

    for (int n = 0; n < length; ++n)
        for (int k = 0; k <= n && k < ir.getNumSamples(); ++k)
            convolved[(size_t) n] += (double) ir.getSample (0, k) * (double) in[(size_t) (n - k)];

    auto cross = 0.0, own = 0.0;

    for (int n = 0; n < length; ++n)
    {
        cross += convolved[(size_t) n] * (double) left[(size_t) n];
        own += convolved[(size_t) n] * convolved[(size_t) n];
    }

    const auto fitted = cross / juce::jmax (1.0e-30, own);
    auto error = 0.0, energy = 0.0;

    for (int n = 0; n < length; ++n)
    {
        const auto played = (double) left[(size_t) n];
        const auto mismatch = convolved[(size_t) n] * fitted - played;
        error += mismatch * mismatch;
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

    const auto cabIr = IrExport::render (twoMics(), cab);
    const auto roomIr = IrExport::render (twoMics(), room);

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

TEST_CASE ("IR export: always normalised to -1 dBFS, and the file is 48 kHz", "[export]")
{
    IrExport::Options options;

    const auto ir = IrExport::render (twoMics(), options);
    CHECK (std::abs (ir.getMagnitude (0, ir.getNumSamples()) - juce::Decibels::decibelsToGain (-1.0f)) < 1.0e-4f);
    CHECK (juce::exactlyEqual (IrExport::rate, 48000.0));
}

TEST_CASE ("IR export: the file is what was rendered", "[export]")
{
    IrExport::Options options;
    options.kind = IrExport::Options::Kind::roomStereo;
    const auto ir = IrExport::render (twoMics(), options);

    const auto file = juce::File::createTempFile (".wav");
    REQUIRE (IrExport::writeWav (file, ir).wasOk());

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    REQUIRE (reader != nullptr);
    CHECK (reader->numChannels == 2);
    CHECK (juce::exactlyEqual (reader->sampleRate, IrExport::rate));
    CHECK (reader->lengthInSamples == ir.getNumSamples());

    juce::AudioBuffer<float> back (2, ir.getNumSamples());
    reader->read (&back, 0, ir.getNumSamples(), 0, true, true);

    for (int i = 0; i < ir.getNumSamples(); ++i)
        REQUIRE (juce::exactlyEqual (back.getSample (1, i), ir.getSample (1, i)));

    file.deleteFile();
}

TEST_CASE ("IR export: the panel's choices answer, and EXPORT hands them over", "[export][ui]")
{
    // The row is segments, which report a click and leave the choosing to their owner; the panel
    // once never chose, so CAB + ROOM could be clicked and nothing changed.
    ExportPanel panel;
    std::vector<Ui::Segments*> rows;
    juce::Button* exportButton = nullptr;

    for (auto* child : panel.getChildren())
    {
        if (auto* row = dynamic_cast<Ui::Segments*> (child))
            rows.push_back (row);
        else if (auto* button = dynamic_cast<juce::Button*> (child); button != nullptr && button->getButtonText().startsWithIgnoreCase ("EXPORT"))
            exportButton = button;
    }

    REQUIRE (rows.size() == 1);
    REQUIRE (exportButton != nullptr);

    const auto click = [] (Ui::Segments& row, int index)
    {
        const auto width = (float) row.getWidth() / 2.0f;
        const auto at = juce::Point<float> (width * ((float) index + 0.5f), (float) row.getHeight() / 2.0f);
        const auto now = juce::Time::getCurrentTime();
        const juce::MouseEvent event { juce::Desktop::getInstance().getMainMouseSource(), at,
                                       juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                       &row, &row, now, at, now, 1, false };
        row.mouseDown (event);
        row.mouseUp (event.withNewPosition (at));
    };

    click (*rows[0], 1);
    CHECK (rows[0]->getSelected() == 1);

    std::optional<IrExport::Options> handed;
    panel.onExport = [&handed] (IrExport::Options options) { handed = options; };
    REQUIRE (exportButton->onClick != nullptr);
    exportButton->onClick();

    REQUIRE (handed.has_value());
    CHECK (handed->kind == IrExport::Options::Kind::roomStereo);
}

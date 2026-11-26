#include "ExportPanel.h"

#include "Style.h"

using namespace Ui;

namespace
{
    constexpr float labelWidth = 64.0f;
    constexpr std::array<double, 4> rates { 0.0, 44100.0, 48000.0, 96000.0 };
}

ExportPanel::ExportPanel (double sessionRate)
{
    what.setOptions ({ "CAB " + juce::String::fromUTF8 ("\xc2\xb7") + " MONO", "CAB + ROOM " + juce::String::fromUTF8 ("\xc2\xb7") + " STEREO" });
    what.setOptionTooltips ({ "Every close microphone summed, no room: a cab IR",
                              "The plugin's left and right, the room microphones and the tail baked in" });
    what.setStyle (false, 8.5f);
    what.setSelected (0);
    what.setTitle ("What to export");
    addAndMakeVisible (what);

    rate.setOptions ({ "SESSION", "44.1", "48", "96" });
    rate.setOptionTooltips ({ "The session's rate, " + juce::String (sessionRate / 1000.0, 1) + " kHz: what a convolver in this session wants",
                              "44.1 kHz", "48 kHz", "96 kHz" });
    rate.setStyle (false, 8.5f);
    rate.setSelected (0);
    rate.setTitle ("Sample rate, kHz");
    addAndMakeVisible (rate);

    level.setOptions ({ "AS HEARD", "NORMALISED" });
    level.setOptionTooltips ({ "At the level the plugin plays it", "Its loudest sample at -1 dBFS" });
    level.setStyle (false, 8.5f);
    level.setSelected (0);
    level.setTitle ("Level");
    addAndMakeVisible (level);

    exportButton.setTooltip ("Choose where to write the file");
    exportButton.onClick = [this]
    {
        const auto options = currentOptions();
        close();

        if (onExport)
            onExport (options);
    };

    cancelButton.onClick = [this] { close(); };

    for (auto* button : { &exportButton, &cancelButton })
    {
        button->setWantsKeyboardFocus (false);
        button->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (button);
    }

    exportButton.setColour (juce::TextButton::buttonColourId, Theme::accent());

    setSize (designWidth, designHeight);
}

IrExport::Options ExportPanel::currentOptions() const
{
    IrExport::Options options;
    options.kind = what.getSelected() == 1 ? IrExport::Options::Kind::roomStereo : IrExport::Options::Kind::cabMono;
    options.sampleRate = rates[(size_t) juce::jlimit (0, (int) rates.size() - 1, rate.getSelected())];
    options.normalise = level.getSelected() == 1;
    return options;
}

void ExportPanel::close()
{
    if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
        box->dismiss();
}

void ExportPanel::resized()
{
    auto area = getLocalBounds().reduced (Space::outer);
    area.removeFromTop (Space::sectionHeader + Space::gutter);

    const auto row = [&area] (juce::Component& control)
    {
        auto line = area.removeFromTop (Space::row);
        control.setBounds (line.withTrimmedLeft ((int) labelWidth).reduced (0, Space::cell / 2));
    };

    row (what);
    row (rate);
    row (level);

    auto buttons = area.removeFromBottom (Space::row + Space::cell);
    cancelButton.setBounds (buttons.removeFromLeft (96).reduced (0, Space::cell / 2));
    exportButton.setBounds (buttons.removeFromRight (120).reduced (0, Space::cell / 2));
}

void ExportPanel::paint (juce::Graphics& g)
{
    // The call-out's own ground, as the menus beside it.
    g.fillAll (Theme::phTile());

    const auto inner = getLocalBounds().toFloat().reduced ((float) Space::outer);
    Sheet::drawHeading (g, inner.withHeight ((float) Space::sectionHeader), "EXPORT IR");

    const auto top = inner.getY() + (float) (Space::sectionHeader + Space::gutter);
    const std::array<const char*, 3> labels { "WHAT", "RATE KHZ", "LEVEL" };

    for (int i = 0; i < 3; ++i)
        Sheet::drawLabel (g, { inner.getX(), top + (float) (i * Space::row), labelWidth, (float) Space::row }, labels[(size_t) i]);
}

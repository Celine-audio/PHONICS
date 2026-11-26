#include "ExportPanel.h"

#include "Style.h"

using namespace Ui;

namespace
{
    constexpr float labelWidth = 64.0f;
}

ExportPanel::ExportPanel()
{
    what.setOptions ({ "CAB " + juce::String::fromUTF8 ("\xc2\xb7") + " MONO", "CAB + ROOM " + juce::String::fromUTF8 ("\xc2\xb7") + " STEREO" });
    what.setOptionTooltips ({ "Every close microphone summed, no room: a cab IR",
                              "The plugin's left and right, the room microphones and the tail baked in" });
    what.setStyle (false, 8.5f);
    what.setSelected (0);
    what.setTitle ("What to export");
    addAndMakeVisible (what);

    // A row of segments reports a click and leaves the choosing to its owner, who here is this
    // panel: without these, a click on CAB + ROOM or NORMALISED changed nothing.
    what.onSelect = [this] (int index) { what.setSelected (index); };
    level.onSelect = [this] (int index) { level.setSelected (index); };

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
    const std::array<const char*, 2> labels { "WHAT", "LEVEL" };

    for (int i = 0; i < 2; ++i)
        Sheet::drawLabel (g, { inner.getX(), top + (float) (i * Space::row), labelWidth, (float) Space::row }, labels[(size_t) i]);
}

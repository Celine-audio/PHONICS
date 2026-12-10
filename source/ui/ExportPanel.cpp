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
    what.setOptionTooltips ({ "Summed close microphones only (dry mono cab IR)",
                              "Full stereo mix including room microphones and tail" });
    what.setStyle (false, 8.5f);
    what.setSelected (0);
    what.setTitle ("What to export");
    addAndMakeVisible (what);

    // A row of segments reports a click and leaves the choosing to its owner, who here is this
    // panel: without it, a click on CAB + ROOM changed nothing.
    what.onSelect = [this] (int index) { what.setSelected (index); };

    exportButton.setTooltip ("Save impulse response as a WAV file");
    exportButton.onClick = [this]
    {
        const auto options = currentOptions();
        close();

        if (onExport)
            onExport (options);
    };

    cancelButton.onClick = [this] { close(); };

    for (auto* button : { &exportButton, &cancelButton })
        addAndMakeVisible (button);

    setSize (designWidth, designHeight);
}

IrExport::Options ExportPanel::currentOptions() const
{
    IrExport::Options options;
    options.kind = what.getSelected() == 1 ? IrExport::Options::Kind::roomStereo : IrExport::Options::Kind::cabMono;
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

    // At the foot's right, the one that does it rightmost, as every window's footer is.
    auto buttons = area.removeFromBottom (Ui::WindowButton::height);
    exportButton.setBounds (buttons.removeFromRight (exportButton.idealWidth()));
    buttons.removeFromRight (6);
    cancelButton.setBounds (buttons.removeFromRight (cancelButton.idealWidth()));
}

void ExportPanel::paint (juce::Graphics& g)
{
    // The call-out's own ground, as the menus beside it.
    g.fillAll (Theme::phTile());

    const auto inner = getLocalBounds().toFloat().reduced ((float) Space::outer);
    Sheet::drawHeading (g, inner.withHeight ((float) Space::sectionHeader), "EXPORT IR");

    const auto top = inner.getY() + (float) (Space::sectionHeader + Space::gutter);
    Sheet::drawLabel (g, { inner.getX(), top, labelWidth, (float) Space::row }, "WHAT");
}

#pragma once

#include "PluginProcessor.h"
#include "ui/Lean.h"
#include "ui/PhysicsPanel.h"
#include "ui/PluginLookAndFeel.h"

#include <CelineUI/Theme.h>

#include <memory>

/**
    The window: the toolbar across the top -- the mark, the name, the output trim, bypass
    and settings -- and the page beneath it.

    **Laid out once and scaled.** Everything lives on a canvas of the design's own size,
    1530 by 875, and the window scales that canvas as a whole; nothing re-lays itself out
    as the window is dragged, so a pixel in the design is a pixel here at the default size
    and the same proportion of the window at any other. The aspect is locked to match.

    Layout and wiring, and nothing else. Everything the page shows is polled from the
    parameters and the model, because a host can move any of it without this window
    being touched.
*/
class PluginEditor : public juce::AudioProcessorEditor,
                     private juce::Timer,
                     private juce::ChangeListener
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int designWidth = 1530, designHeight = 875;

    /** The size the window first opens at, before the user has sized it: big, as the screen allows. */
    static juce::Rectangle<int> defaultWindowSize();

private:
    struct Canvas : juce::Component
    {
        std::function<void (juce::Graphics&)> painter;
        void paint (juce::Graphics& g) override { if (painter) painter (g); }
    };

    void timerCallback() override;
    void showSettingsMenu();

    /** The update check's questions (LEAN's): asked from the timer once the window is on
        screen, one at a time, and gone with the window. */
    Celine::UpdatePrompts updates { *this, Ui::skin };
    void paintToolbar (juce::Graphics&);

    /** The artwork this window tints once rather than at every paint. */
    void applyColours();

    /** The theme moved. Re-reads the look and feel's colours, tells every child, and
        repaints -- which is the whole of what a theme change is from here. */
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    PluginProcessor& processorRef;
    PluginLookAndFeel lookAndFeel;

    // Every control in the window has a tooltip and none of them can show one without
    // this: JUCE needs a window to draw them in, and there is no default.
    juce::TooltipWindow tooltips { this, 600 };

    Canvas canvas;

    Ui::OutputFader outputFader;
    Ui::PaintedButton bypassButton { "Bypass" }, settingsButton { "Settings" };

    /** Switches between Stereo (mono sum in, stereo out) and Dual Mono (independent L/R). */
    Ui::Segments routingSwitch;

    /** Opens the export panel (`ExportPanel`) in a call-out under it. In words, not an icon. */
    juce::TextButton exportButton { "EXPORT IR" };
    void showExportPanel();
    void chooseFileAndExport (IrExport::Options);
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::unique_ptr<juce::ButtonParameterAttachment> bypassAttachment;
    std::unique_ptr<juce::Drawable> logo, powerIcon, gearIcon;

    PhysicsPanel page { processorRef };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};

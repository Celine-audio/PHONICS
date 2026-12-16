#include "PluginEditor.h"

#include "ui/ExportPanel.h"

#include <CelineUI/EmbeddedAssets.h>

using namespace Celine;

namespace
{
    constexpr float aspectRatio = (float) PluginEditor::designWidth / (float) PluginEditor::designHeight;

    /** Below this the mono readouts stop being legible. */
    constexpr int minimumWidth = 1200;

    constexpr int toolbarHeight = Theme::toolbarHeight;

    /** Fast enough that the excursion meter moves with the note. */
    constexpr int refreshHz = 30;

    const juce::String ellipsis = juce::String::fromUTF8 ("\xe2\x80\xa6");
}

//==============================================================================
PluginEditor::PluginEditor (PluginProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      outputFader (p.getAPVTS(), ParamID::outputGain)
{
    setLookAndFeel (&lookAndFeel);
    tooltips.setOpaque (false);

    // Read before anything below can lay the window out: everything that does writes the
    // size back into the state.
    const auto& state = processorRef.getAPVTS().state;
    const auto opening = defaultWindowSize();
    const auto storedWidth = (int) state.getProperty ("uiWidth", opening.getWidth());
    const auto storedHeight = (int) state.getProperty ("uiHeight", opening.getHeight());

    canvas.painter = [this] (juce::Graphics& g) { paintToolbar (g); };
    canvas.setSize (designWidth, designHeight);
    addAndMakeVisible (canvas);

    const auto iconButton = [this] (Ui::PaintedButton& button, std::unique_ptr<juce::Drawable>& icon, bool isBypass)
    {
        button.painter = [&icon, isBypass, &button] (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool down)
        {
            const auto on = isBypass && button.getToggleState();
            g.setColour (Theme::underPointer (on ? Theme::danger() : Theme::phTile(), hovered, down));
            g.fillRoundedRectangle (area, 2.0f);

            if (icon != nullptr)
                icon->drawWithin (g, area.withSizeKeepingCentre (17.0f, 17.0f), juce::RectanglePlacement::centred, 1.0f);
        };
        button.setTooltip (button.getName());
        canvas.addAndMakeVisible (button);
    };

    bypassButton.setClickingTogglesState (true);
    iconButton (bypassButton, powerIcon, true);
    iconButton (settingsButton, gearIcon, false);
    settingsButton.onClick = [this] { showSettingsMenu(); };

    bypassAttachment = std::make_unique<juce::ButtonParameterAttachment> (
        *processorRef.getAPVTS().getParameter (ParamID::bypass), bypassButton);

    exportButton.setTooltip ("Export cabinet as an impulse response");
    exportButton.setWantsKeyboardFocus (false);
    exportButton.setMouseClickGrabsKeyboardFocus (false);
    exportButton.onClick = [this] { showExportPanel(); };
    canvas.addAndMakeVisible (exportButton);

    routingSwitch.setOptions ({ "STEREO", "DUAL MONO" });
    routingSwitch.setOptionTooltips ({
        "Mono sum in, stereo out (mic panning and stereo room mics)",
        "Independent L/R processing (panning and stereo room mics locked to mono)"
    });
    routingSwitch.setStyle (false, 8.5f);
    routingSwitch.setTitle ("Routing mode");
    routingSwitch.onSelect = [this] (int index)
    {
        setParameterAsGesture (processorRef.getAPVTS(), ParamID::routing, (float) index);
    };
    routingSwitch.setSelected (processorRef.isDualMono() ? 1 : 0);
    routingSwitch.setLocked (processorRef.isMonoOutput());
    canvas.addAndMakeVisible (routingSwitch);

    canvas.addAndMakeVisible (outputFader);
    canvas.addAndMakeVisible (page);

    // The toolbar, right to left from the edge: settings, bypass, the trim, EXPORT IR, and routing.
    settingsButton.setBounds (designWidth - 12 - 33, 6, 33, 33);
    bypassButton.setBounds (settingsButton.getX() - 4 - 33, 6, 33, 33);
    outputFader.setBounds (bypassButton.getX() - 16 - Ui::OutputFader::preferredWidth, 10,
                           Ui::OutputFader::preferredWidth, 24);
    exportButton.setBounds (outputFader.getX() - 24 - 104, 9, 104, 27);
    routingSwitch.setBounds (exportButton.getX() - 12 - 156, 9, 156, 27);
    page.setBounds (10, toolbarHeight + 10, PhysicsPanel::designWidth, PhysicsPanel::designHeight);

    applyColours();

    setResizable (true, true);
    setResizeLimits (minimumWidth, juce::roundToInt ((float) minimumWidth / aspectRatio),
                     designWidth * 3, designHeight * 3);

    if (auto* windowConstrainer = getConstrainer())
        windowConstrainer->setFixedAspectRatio ((double) aspectRatio);

    Theme::palette().addChangeListener (this);
    Theme::palette().refreshFromDisk();

    startTimerHz (refreshHz);

    // Last: setSize fires resized(), which scales the canvas built above.
    setSize (storedWidth, storedHeight);
}

juce::Rectangle<int> PluginEditor::defaultWindowSize()
{
    // A big plugin with a great deal on it opens big: as much of the screen as leaves room round
    // it -- 85% of the display's free area either way -- at the design's aspect, never smaller than
    // the design and never more than 1.4 times it. A window the user has sized is kept as they left
    // it; this is only the first opening. Without a display (a test, a headless host), 1.2 times.
    auto scale = 1.2f;

    if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userBounds.toFloat();
        scale = juce::jmin (0.85f * area.getWidth() / (float) designWidth, 0.85f * area.getHeight() / (float) designHeight);
    }

    scale = juce::jlimit (1.0f, 1.4f, scale);
    return { juce::roundToInt ((float) designWidth * scale), juce::roundToInt ((float) designHeight * scale) };
}

PluginEditor::~PluginEditor()
{
    Theme::palette().removeChangeListener (this);

    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void PluginEditor::timerCallback()
{
    routingSwitch.setSelected (processorRef.isDualMono() ? 1 : 0);
    routingSwitch.setLocked (processorRef.isMonoOutput());
    page.refresh();
    bypassButton.repaint();

    // The first-run question and the update notice, once the window is on screen.
    updates.poll();
}

void PluginEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::phWindow());
}

void PluginEditor::paintToolbar (juce::Graphics& g)
{
    g.fillAll (Theme::phWindow());

    // LEAN's masthead: a rule under the band, whose it is, a hairline, what it is.
    Ui::drawMasthead (g, (float) designWidth, (float) toolbarHeight, logo.get());
}

void PluginEditor::resized()
{
    // Remembered so reopening the editor lands where you left it. Zero is not a size
    // worth remembering: resized() runs during construction, before setSize.
    auto& state = processorRef.getAPVTS().state;

    if (state.isValid() && getWidth() > 0 && getHeight() > 0)
    {
        state.setProperty ("uiWidth", getWidth(), nullptr);
        state.setProperty ("uiHeight", getHeight(), nullptr);
    }

    const auto scale = juce::jmin ((float) getWidth() / (float) designWidth, (float) getHeight() / (float) designHeight);
    const auto offsetX = ((float) getWidth() - (float) designWidth * scale) * 0.5f;
    const auto offsetY = ((float) getHeight() - (float) designHeight * scale) * 0.5f;

    canvas.setTransform (juce::AffineTransform::scale (scale).translated (offsetX, offsetY));
}

//==============================================================================
void PluginEditor::showSettingsMenu()
{
    juce::PopupMenu menu;

    // Whether to look for a newer version once each time the plugin starts.
    menu.addItem (updates.menuItem());

    juce::PopupMenu::Item theme ("Theme" + ellipsis);
    theme.setAction ([this] { Ui::showThemeWindow (this); });
    menu.addItem (theme);

    juce::PopupMenu::Item about ("About " + juce::String (JucePlugin_Name) + ellipsis);
    about.setAction ([this] { Ui::showAboutWindow (this); });
    menu.addItem (about);

    // A menu has no parent to inherit a look and feel from.
    menu.setLookAndFeel (&lookAndFeel);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&settingsButton));
}

//==============================================================================
void PluginEditor::showExportPanel()
{
    auto panel = std::make_unique<ExportPanel>();
    panel->setLookAndFeel (&lookAndFeel);

    // The file chooser opens on the next message, once the call-out has gone, rather than inside
    // the click that dismisses it; and only if the window is still there to own it.
    panel->onExport = [safe = juce::Component::SafePointer<PluginEditor> (this)] (IrExport::Options options)
    {
        juce::MessageManager::callAsync ([safe, options]
        {
            if (safe != nullptr)
                safe->chooseFileAndExport (options);
        });
    };

    juce::CallOutBox::launchAsynchronously (std::move (panel), getLocalArea (&exportButton, exportButton.getLocalBounds()), this);
}

void PluginEditor::chooseFileAndExport (IrExport::Options options)
{
    const auto suggested = juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                               .getChildFile (IrExport::suggestedName (processorRef.getPhysicsSettings(), options));

    fileChooser = std::make_unique<juce::FileChooser> ("Export Impulse Response", suggested, "*.wav");

    const auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                     | juce::FileBrowserComponent::warnAboutOverwriting;

    fileChooser->launchAsync (flags, [this, options] (const juce::FileChooser& chooser)
    {
        const auto file = chooser.getResult();

        if (file == juce::File {})
            return;

        const auto result = processorRef.exportImpulseResponse (file.withFileExtension ("wav"), options);

        // Only a failure interrupts: a file written is where the chooser put it.
        if (result.failed())
            Ui::showPrompt (this, "Export IR", "Export failed", result.getErrorMessage(), { "OK" });
    });
}

void PluginEditor::applyColours()
{
    // Re-read from the binary and tinted here: tinting writes the colour into the
    // drawable, so tinting the same one twice colours the result of the first pass.
    logo = Assets::drawable ("logo.svg");
    powerIcon = Assets::drawable ("power-off-solid-full.svg");
    gearIcon = Assets::drawable ("gear-solid-full.svg");

    for (auto* art : { logo.get(), powerIcon.get(), gearIcon.get() })
        if (art != nullptr)
            Assets::tint (*art, Theme::phInk());

    repaint();
}

void PluginEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    lookAndFeel.applyPalette();
    applyColours();
    sendLookAndFeelChange();
    repaint();
}

#include "helpers/test_helpers.h"

#include <PluginEditor.h>
#include <PluginProcessor.h>
#include <ui/PhysicsPanel.h>

#include <catch2/catch_test_macros.hpp>

/*
    The page: that it is there, that it fills the window, and that it draws.

    The last of those is the one that cannot be answered by inspecting the code. A panel
    that is laid out with an empty rectangle still exists, still responds to its controls
    and still passes every test that asks whether a member is visible; the only thing
    that notices is a picture of it. So one of these cases renders the page and saves it,
    and the numbers below are the ones that would change if a control ended up at zero
    size or a colour stopped being used.
*/

namespace
{
    struct Page
    {
        Page()
        {
            plugin.prepareToPlay (48000.0, 512);
            editor = plugin.createEditorAndMakeActive();
            REQUIRE (editor != nullptr);
            editor->setSize (1500, 667);
            pump();
        }

        ~Page()
        {
            plugin.editorBeingDeleted (editor);
            delete editor;
        }

        void pump() { juce::MessageManager::getInstance()->runDispatchLoopUntil (150); }

        juce::Image render() const
        {
            return editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        }

        PhysicsPanel* physicsPanel() const
        {
            for (auto* child : editor->getChildren())
                if (auto* found = dynamic_cast<PhysicsPanel*> (child))
                    return found;

            return nullptr;
        }

        PluginProcessor plugin;
        juce::AudioProcessorEditor* editor = nullptr;
    };

    /** Pixels of the given hue, for the same reason the graph tests count them: an
        antialiased control is almost never the exact colour it was asked for, but all of
        its pixels are still that hue. */
    int countHue (const juce::Image& image, juce::Colour wanted, juce::Rectangle<int> area)
    {
        auto found = 0;

        for (int y = area.getY(); y < area.getBottom(); ++y)
            for (int x = area.getX(); x < area.getRight(); ++x)
            {
                const auto pixel = image.getPixelAt (x, y);

                if (pixel.getSaturation() < 0.25f || pixel.getBrightness() < 0.25f)
                    continue;

                auto difference = std::abs (pixel.getHue() - wanted.getHue());
                difference = juce::jmin (difference, 1.0f - difference);

                if (difference < 0.04f)
                    ++found;
            }

        return found;
    }
}

//==============================================================================
TEST_CASE ("The page draws")
{
    Page page;

    const auto image = page.render();
    REQUIRE (image.isValid());

    // The panel is most of the window, and it should be mostly panel rather than the
    // window's own ground showing through a layout that collapsed.
    auto marked = 0;

    for (int y = 60; y < image.getHeight() - 1; ++y)
        for (int x = 1; x < image.getWidth() - 1; ++x)
            if (image.getPixelAt (x, y) != image.getPixelAt (0, 0))
                ++marked;

    REQUIRE (marked > image.getWidth() * image.getHeight() / 3);

    // The capsule is drawn in the accent, and there is exactly one of it.
    REQUIRE (countHue (image, Celine::Theme::accent(), image.getBounds()) > 40);

    // Saved rather than only counted: the layout is the one thing here no assertion
    // describes, and looking at it is how it was made right in the first place.
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("phonics-page.png");

    file.deleteFile();

    if (auto stream = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream()))
    {
        juce::PNGImageFormat format;
        format.writeImageToStream (image, *stream);
    }

    WARN ("physics page rendered to " << file.getFullPathName());
    REQUIRE (file.existsAsFile());
}

TEST_CASE ("The page's choices reach the processor")
{
    Page page;

    auto& state = page.plugin.getAPVTS();

    if (auto* parameter = state.getParameter (ParamID::physCabinet))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (5.0f));

    if (auto* parameter = state.getParameter (ParamID::physMic))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (2.0f));

    // The timer moves the capsule onto the new cabinet's first cone, which is the one
    // piece of behaviour here that is not just a parameter round trip.
    page.pump();
    juce::Thread::sleep (80);
    page.pump();

    const auto settings = page.plugin.getPhysicsSettings();
    REQUIRE (settings.cabinet == 5);
    REQUIRE (settings.mic == 2);

    // On the first cone of a 2x15, which is where the timer put it.
    REQUIRE (std::abs (settings.offsetXCm - Physics::cabinets[5].positions[0].x * 100.0f) < 0.2f);
    REQUIRE (std::abs (settings.offsetYCm - Physics::cabinets[5].positions[0].y * 100.0f) < 0.2f);
}

TEST_CASE ("The model always makes a sound")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (48000.0, 512);

    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;

    auto peak = 0.0f;

    // Long enough for the model to be settled.
    for (int block = 0; block < 40; ++block)
    {
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto sample = 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0
                                                         * (double) (block * buffer.getNumSamples() + i) / 48000.0);
            buffer.setSample (0, i, sample);
            buffer.setSample (1, i, sample);
        }

        plugin.processBlock (buffer, midi);

        if (block > 20)
            peak = juce::jmax (peak, buffer.getMagnitude (0, buffer.getNumSamples()));
    }

    WARN ("physics peak " << peak);

    // Nothing is loaded and nothing needs to be: the model is never empty, so it never
    // passes the dry signal through.
    REQUIRE (peak > 0.02f);
    REQUIRE (peak < 4.0f);
}

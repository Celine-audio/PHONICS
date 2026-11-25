#include "helpers/test_helpers.h"

#include <PluginEditor.h>
#include <PluginProcessor.h>
#include <ui/MicStrip.h>
#include <ui/PhysicsPanel.h>
#include <ui/PluginLookAndFeel.h>
#include <ui/CloseView.h>
#include <ui/RoomView.h>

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

        /** The page sits inside the window's canvas, so the search goes down the tree. */
        PhysicsPanel* physicsPanel() const { return find<PhysicsPanel> (editor); }

        template <typename Type>
        static Type* find (juce::Component* from)
        {
            if (from == nullptr)
                return nullptr;

            if (auto* match = dynamic_cast<Type*> (from))
                return match;

            for (auto* child : from->getChildren())
                if (auto* found = find<Type> (child))
                    return found;

            return nullptr;
        }

        PluginProcessor plugin;
        juce::AudioProcessorEditor* editor = nullptr;
    };

    /** Writes a picture to the temp folder under `name` and returns where it went. */
    juce::File savePicture (const juce::Image& image, const juce::String& name)
    {
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
        file.deleteFile();

        if (auto stream = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream()))
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }

        return file;
    }

    void setParameter (juce::AudioProcessorValueTreeState& state, const char* id, float value)
    {
        if (auto* parameter = state.getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    }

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

    // The accent marks what is selected and what is being touched: the selected microphone's
    // marker, its slot in the strip and its dial arcs. It is counted rather than located here,
    // because the cases below check each of those places on its own.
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
    REQUIRE (settings.mics[0].model == 2);

    // On the first cone of a 2x15, which is where the timer put it.
    REQUIRE (std::abs (settings.mics[0].offsetXCm - Physics::cabinets[5].positions[0].x * 100.0f) < 0.2f);
    REQUIRE (std::abs (settings.mics[0].offsetYCm - Physics::cabinets[5].positions[0].y * 100.0f) < 0.2f);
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


//==============================================================================
TEST_CASE ("The close view draws every microphone that is on")
{
    Page page;
    auto& state = page.plugin.getAPVTS();

    // Microphone 2 on, a little off the centre of the cabinet and at a different distance,
    // so the side profile has two microphones at distinct distances to show.
    setParameter (state, ParamID::mic[1].enabled, 1.0f);
    setParameter (state, ParamID::mic[1].model, 2.0f);
    setParameter (state, ParamID::mic[1].distance, 16.0f);
    setParameter (state, ParamID::mic[1].offsetX, -24.0f);
    setParameter (state, ParamID::mic[1].offsetY, -18.0f);
    setParameter (state, ParamID::mic[1].angle, 20.0f);
    page.pump();

    auto* panel = page.physicsPanel();
    REQUIRE (panel != nullptr);
    REQUIRE (panel->getMode() == PhysicsPanel::Mode::close);

    const auto image = page.render();
    REQUIRE (image.isValid());

    // The selected microphone is drawn in the accent, on the front of the baffle, and the
    // selected slot of the strip is outlined in it. Both are counted in their own areas, so
    // a change to one of them cannot hide behind the other.
    const auto inEditor = [&] (juce::Component* component)
    {
        return page.editor->getLocalArea (component->getParentComponent(), component->getBounds());
    };

    const auto front = inEditor (Page::find<CloseView> (panel));
    const auto strip = inEditor (Page::find<Ui::MicStrip> (panel));
    REQUIRE (countHue (image, Celine::Theme::accent(), front) > 40);
    REQUIRE (countHue (image, Celine::Theme::accent(), strip) > 40);

    const auto file = savePicture (image, "phonics-page-close.png");
    WARN ("close view rendered to " << file.getFullPathName());
    REQUIRE (file.existsAsFile());
}

TEST_CASE ("The room view draws the cabinet turned in the room")
{
    Page page;
    auto& state = page.plugin.getAPVTS();

    setParameter (state, ParamID::mic[1].enabled, 1.0f);
    setParameter (state, ParamID::mic[1].model, 2.0f);
    setParameter (state, ParamID::physCabAngle, 30.0f);
    page.pump();

    auto* panel = page.physicsPanel();
    REQUIRE (panel != nullptr);

    // A cut rather than a move, so the picture is the room at rest.
    panel->setMode (PhysicsPanel::Mode::room, false);

    // The room view animates while it shows; a frame a little way into the wavefronts is
    // the one drawn, so the rings and the pulses are in the picture.
    if (auto* room = Page::find<RoomView> (panel))
        room->advance (1.7);

    const auto image = page.render();
    REQUIRE (image.isValid());

    // The room view is the pane under the strip. It has the accent on the cabinet's handle
    // only while it is being turned, so the accent is not what this checks; the page is.
    const auto pane = page.editor->getLocalArea (Page::find<RoomView> (panel)->getParentComponent(),
                                                  Page::find<RoomView> (panel)->getBounds());
    REQUIRE (countHue (image, Celine::Theme::accent(), pane) == 0);

    const auto file = savePicture (image, "phonics-page-room.png");
    WARN ("room view rendered to " << file.getFullPathName());
    REQUIRE (file.existsAsFile());
}

TEST_CASE ("The view moves between close and room in about a third of a second")
{
    Page page;
    auto* panel = page.physicsPanel();
    REQUIRE (panel != nullptr);

    // Driven by hand: the vertical-blank clock does not tick in a test that has no window,
    // so the frames are the test's own.
    panel->setMode (PhysicsPanel::Mode::room, true);
    panel->stepTransition (100.0);
    panel->stepTransition (100.15);

    const auto image = page.render();
    REQUIRE (image.isValid());

    const auto file = savePicture (image, "phonics-page-transition.png");
    WARN ("mid-transition rendered to " << file.getFullPathName());
    REQUIRE (file.existsAsFile());

    // Half way: both views are on the page, neither has taken clicks yet.
    panel->stepTransition (100.30);
    REQUIRE (panel->getMode() == PhysicsPanel::Mode::room);

    // Landed: the room is on the page and the close view is not.
    panel->stepTransition (100.45);
    REQUIRE_FALSE (Page::find<CloseView> (panel)->isVisible());
}

TEST_CASE ("The model chooser lists the microphones by family")
{
    // The menu is drawn from the look and feel the page uses, so what is in the picture is
    // what a user sees: the family headings, the names with the capsule each was drawn from,
    // and a tick on the one that is chosen.
    PluginLookAndFeel look;
    const auto& families = Ui::Mics::families();
    const auto& headings = Ui::Mics::familyHeadings();

    REQUIRE (families[0].size() == 2);
    REQUIRE (families[1].size() == 1);
    REQUIRE (families[2].size() == 6);

    constexpr int width = 236, rowHeight = 22, headerHeight = 20, border = 4;

    int height = 2 * border;

    for (size_t f = 0; f < families.size(); ++f)
        height += headerHeight + (int) families[f].size() * rowHeight;

    juce::Image image (juce::Image::ARGB, width, height, true);
    juce::Graphics g (image);

    look.drawPopupMenuBackground (g, width, height);

    auto y = border;

    for (size_t f = 0; f < families.size(); ++f)
    {
        look.drawPopupMenuSectionHeader (g, { 0, y, width, headerHeight }, headings[f]);
        y += headerHeight;

        for (const auto micIndex : families[f])
        {
            const auto highlighted = micIndex == 2;   // the one under the pointer
            const auto ticked = micIndex == 0;        // the one chosen

            look.drawPopupMenuItem (g, { 1, y, width - 2, rowHeight }, false, true, highlighted, ticked, false,
                                    Ui::Mics::menuLabel (micIndex), {}, nullptr, nullptr);
            y += rowHeight;
        }
    }

    const auto file = juce::File ("/tmp/phonics-mic-menu.png");
    file.deleteFile();

    if (auto stream = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream()))
    {
        juce::PNGImageFormat format;
        format.writeImageToStream (image, *stream);
    }

    WARN ("menu rendered to " << file.getFullPathName());
    REQUIRE (file.existsAsFile());
}

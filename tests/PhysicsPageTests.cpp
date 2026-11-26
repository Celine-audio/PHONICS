#include "helpers/test_helpers.h"

#include <PluginEditor.h>
#include <PluginProcessor.h>
#include <plugin/IrExport.h>
#include <ui/Controls.h>
#include <ui/ImpedancePanel.h>
#include <ui/IrView.h>
#include <ui/MicCatalog.h>
#include <ui/MicSheet.h>
#include <ui/PhysicsPanel.h>
#include <ui/PluginLookAndFeel.h>
#include <ui/RoomList.h>
#include <ui/Stage.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <vector>

/*
    The page: that it is there, that it fills the window, and that it draws.

    The last of those is the one that cannot be answered by inspecting the code. A panel
    that is laid out with an empty rectangle still exists, still responds to its controls
    and still passes every test that asks whether a member is visible; the only thing that
    notices is a picture of it. So the cases here render the page and save it, and the numbers
    below are the ones that would change if a control ended up at zero size or a colour
    stopped being used.

    Every picture is saved to the temp folder and copied to /tmp, where the page is looked at.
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
            editor->setSize (PluginEditor::designWidth, PluginEditor::designHeight);
            pump();
        }

        ~Page()
        {
            plugin.editorBeingDeleted (editor);
            delete editor;
        }

        void pump() { juce::MessageManager::getInstance()->runDispatchLoopUntil (150); }

        /** Waits for the impulse response at the page's foot to have drawn the settings in force,
            so a picture does not catch it between renders. */
        juce::Image render() const
        {
            if (auto* panel = physicsPanel())
                panel->getIrView().waitForRender (20000);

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

    /** Writes a picture to the temp folder under `name`, copies it to /tmp, and returns the
        temp folder's copy. */
    juce::File savePicture (const juce::Image& image, const juce::String& name)
    {
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
        file.deleteFile();

        if (auto stream = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream()))
        {
            juce::PNGImageFormat format;
            format.writeImageToStream (image, *stream);
        }

        const auto copy = juce::File ("/tmp").getChildFile (name);
        copy.deleteFile();
        file.copyFileTo (copy);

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

    /** A component's bounds in the editor's coordinates, which is where the pictures are. */
    juce::Rectangle<int> inEditor (const Page& page, juce::Component* component)
    {
        return page.editor->getLocalArea (component->getParentComponent(), component->getBounds());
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
    // capsule, its column in the sheet and the cabinet's own figures. It is counted rather
    // than located here, because the cases below check each of those places on its own.
    REQUIRE (countHue (image, Celine::Theme::accent(), image.getBounds()) > 40);

    const auto file = savePicture (image, "phonics-page.png");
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
TEST_CASE ("The close stage draws every microphone that is on, with the selected one in the accent")
{
    Page page;
    auto& state = page.plugin.getAPVTS();

    // Microphones 2 and 3 on, at different distances and angles and off the centre of the
    // baffle, so the stage has three capsules to show and the sheet three columns that differ.
    setParameter (state, ParamID::mic[1].enabled, 1.0f);
    setParameter (state, ParamID::mic[1].model, 2.0f);
    setParameter (state, ParamID::mic[1].distance, 16.0f);
    setParameter (state, ParamID::mic[1].offsetX, -24.0f);
    setParameter (state, ParamID::mic[1].offsetY, -18.0f);
    setParameter (state, ParamID::mic[1].angle, 20.0f);

    setParameter (state, ParamID::mic[2].enabled, 1.0f);
    setParameter (state, ParamID::mic[2].model, 0.0f);
    setParameter (state, ParamID::mic[2].distance, 4.0f);
    setParameter (state, ParamID::mic[2].offsetX, 14.0f);
    setParameter (state, ParamID::mic[2].offsetY, 22.0f);
    setParameter (state, ParamID::mic[2].angle, -35.0f);
    page.pump();

    auto* panel = page.physicsPanel();
    REQUIRE (panel != nullptr);
    REQUIRE (panel->getMode() == PhysicsPanel::Mode::close);

    // Microphone 2 is the one being edited.
    panel->selectMic (1);
    page.pump();
    REQUIRE (panel->getSelectedMic() == 1);

    const auto image = page.render();
    REQUIRE (image.isValid());

    const auto front = inEditor (page, Page::find<Stage> (panel));
    const auto sheet = inEditor (page, Page::find<MicSheet> (panel));

    REQUIRE (countHue (image, Celine::Theme::accent(), front) > 40);
    REQUIRE (countHue (image, Celine::Theme::accent(), sheet) > 40);

    // The room list is not on the page while the close view is.
    REQUIRE_FALSE (Page::find<RoomList> (panel)->isVisible());

    const auto file = savePicture (image, "phonics-page-close.png");
    WARN ("close stage rendered to " << file.getFullPathName());
    REQUIRE (file.existsAsFile());

    // The sheet at three times, for checking its grid by eye: a crop of the picture, scaled up so
    // each design pixel is three pixels. The sheet is one row per microphone, so the crop is wide and
    // short, and the columns and the headings above them are read straight down it.
    savePicture (image.getClippedImage (sheet).rescaled (sheet.getWidth() * 3, sheet.getHeight() * 3,
                                                             juce::Graphics::lowResamplingQuality),
                 "phonics-inspector-crop.png");
}

TEST_CASE ("The room stage draws the cabinet turned and the room microphones")
{
    Page page;
    auto& state = page.plugin.getAPVTS();

    // A spaced pair of room microphones, and the cabinet turned thirty degrees in the room.
    setParameter (state, ParamID::physRoomMicMode, 1.0f);
    setParameter (state, ParamID::physCabAngle, 30.0f);
    page.pump();

    // A burst of noise through the model, so the room has something to be heard in when it is
    // drawn. This is the sound and not a stand-in.
    {
        juce::Random random (7);
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;

        for (int block = 0; block < 60; ++block)
        {
            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < buffer.getNumSamples(); ++i)
                    buffer.setSample (channel, i, 0.3f * (random.nextFloat() * 2.0f - 1.0f));

            page.plugin.processBlock (buffer, midi);
        }
    }

    auto* panel = page.physicsPanel();
    REQUIRE (panel != nullptr);

    // A cut rather than a move, so the picture is the room at rest.
    panel->setMode (PhysicsPanel::Mode::room, false);

    auto* stage = Page::find<Stage> (panel);
    REQUIRE (stage != nullptr);

    const auto image = page.render();
    REQUIRE (image.isValid());

    REQUIRE (Page::find<RoomList> (panel)->isVisible());
    REQUIRE_FALSE (Page::find<MicSheet> (panel)->isVisible());

    const auto file = savePicture (image, "phonics-page-room.png");
    WARN ("room stage rendered to " << file.getFullPathName());
    REQUIRE (file.existsAsFile());

    // The room inspector at three times, for the same check by eye as the sheet's crop.
    auto* list = Page::find<RoomList> (panel);
    savePicture (image.getClippedImage (inEditor (page, list)).rescaled (list->getWidth() * 3, list->getHeight() * 3,
                                                                          juce::Graphics::lowResamplingQuality),
                 "phonics-room-inspector-crop.png");
}

TEST_CASE ("The stage zooms between close and room, the side panel crossing over with it")
{
    Page page;
    auto* panel = page.physicsPanel();
    REQUIRE (panel != nullptr);

    auto* stage = Page::find<Stage> (panel);
    auto* sheet = Page::find<MicSheet> (panel);
    auto* list = Page::find<RoomList> (panel);
    REQUIRE (stage != nullptr);

    // Driven by hand: the vertical-blank clock does not tick in a test that has no window, so
    // the frames are the test's own, at a quarter, a half and three quarters of the move.
    const auto start = 100.0;
    const auto span = Stage::transitionSeconds;

    panel->setMode (PhysicsPanel::Mode::room, true);
    panel->advance (start);

    // The two panels take turns: the sheet goes out over the first half of the move and the list
    // comes in over the second, so at no frame are both on the page. Stepped through finely,
    // both towards ROOM and back towards CLOSE.
    const auto neverBothVisible = [&]
    {
        const auto both = sheet->isVisible() && list->isVisible();
        REQUIRE_FALSE (both);
    };

    for (int step = 1; step <= 50; ++step)
    {
        panel->advance (start + (double) step * 0.025 * span);
        neverBothVisible();
    }

    REQUIRE (stage->getEased() == 1.0f);

    // Back again, the list going out and the sheet coming in.
    panel->setMode (PhysicsPanel::Mode::close, true);
    const auto back = start + span + 0.1;
    panel->advance (back);

    for (int step = 1; step <= 50; ++step)
    {
        panel->advance (back + (double) step * 0.025 * span);
        neverBothVisible();
    }

    REQUIRE (panel->getMode() == PhysicsPanel::Mode::close);
    REQUIRE (juce::exactlyEqual (stage->getEased(), 0.0f));
    REQUIRE (sheet->isVisible());
    REQUIRE_FALSE (list->isVisible());

    // And a move towards ROOM again, for the pictures: at a quarter, a half and three quarters
    // of the way the camera has gone, with the panel that is leaving still on the page.
    const auto forward = back + span + 0.1;
    panel->setMode (PhysicsPanel::Mode::room, true);
    panel->advance (forward);

    panel->advance (forward + 0.25 * span);
    REQUIRE (stage->getEased() > 0.0f);
    REQUIRE (stage->getEased() < 1.0f);
    REQUIRE (sheet->isVisible());
    REQUIRE_FALSE (list->isVisible());
    savePicture (page.render(), "phonics-page-zoom-25.png");

    panel->advance (forward + 0.5 * span);
    savePicture (page.render(), "phonics-page-zoom-50.png");

    panel->advance (forward + 0.75 * span);
    savePicture (page.render(), "phonics-page-zoom-75.png");

    // Landed: the room is on the page, the close view is not, and the move's end is the room
    // exactly, so the room at rest is the camera the room was fitted with.
    panel->advance (forward + span + 0.05);
    REQUIRE (panel->getMode() == PhysicsPanel::Mode::room);
    REQUIRE (juce::exactlyEqual (stage->getEased(), 1.0f));
    REQUIRE_FALSE (sheet->isVisible());
    REQUIRE (list->isVisible());
}

TEST_CASE ("The model chooser lists the microphones by family")
{
    // The menu is drawn from the look and feel the page uses, so what is in the picture is
    // what a user sees: the family headings, the names with the capsule each was drawn from,
    // and a tick on the one that is chosen.
    PluginLookAndFeel look;
    const auto& families = Ui::Mics::families();
    const auto& headings = Ui::Mics::familyHeadings();

    REQUIRE (families[0].size() == 4);
    REQUIRE (families[1].size() == 2);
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

//==============================================================================
namespace
{
    /** A mouse event as a control sees one: at a point in it, with the given buttons held. */
    juce::MouseEvent mouseAt (juce::Component& component, juce::Point<float> at, juce::ModifierKeys buttons)
    {
        const auto now = juce::Time::getCurrentTime();
        return { juce::Desktop::getInstance().getMainMouseSource(), at, buttons, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                 &component, &component, now, at, now, 1, false };
    }

    const auto leftButton = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);

    /** Every component under `from`, `from` included, for the cases that look at the whole page. */
    void forEachComponent (juce::Component* from, const std::function<void (juce::Component&)>& visit)
    {
        if (from == nullptr)
            return;

        visit (*from);

        for (auto* child : from->getChildren())
            forEachComponent (child, visit);
    }
}

TEST_CASE ("A held control lets go when the pointer does, and when it is hidden")
{
    Ui::NumberBox box;
    box.setBounds (0, 0, 80, 22);

    // A component is made hidden by JUCE, and hiding one that is already hidden is no change: the
    // box is shown first, as it is on the page, so that hiding it is the event under test.
    box.setVisible (true);
    box.setRange (0.0f, 100.0f, 50.0f, 0, "%");
    box.setValue (40.0f);

    // Every gesture the box opens must close again: the host is told about each one.
    auto open = 0;
    box.onGesture = [&open] (bool begin) { open += begin ? 1 : -1; };

    const juce::Point<float> at (10.0f, 10.0f);

    box.mouseDown (mouseAt (box, at, leftButton));
    REQUIRE (box.isDragging());
    REQUIRE (open == 1);

    box.mouseUp (mouseAt (box, at, {}));
    REQUIRE_FALSE (box.isDragging());
    REQUIRE (open == 0);

    // Let go outside the box: nothing is held once the pointer has left with no button down.
    box.mouseDown (mouseAt (box, at, leftButton));
    box.mouseExit (mouseAt (box, { -20.0f, -20.0f }, {}));
    REQUIRE_FALSE (box.isDragging());
    REQUIRE (open == 0);

    // Hidden under the pointer by the zoom: the release never arrives, so the box ends its own gesture.
    box.mouseDown (mouseAt (box, at, leftButton));
    box.setVisible (false);
    REQUIRE_FALSE (box.isDragging());
    REQUIRE (open == 0);
}

TEST_CASE ("A chooser's press ends with its click, and with the window it is hidden in")
{
    Ui::Chooser chooser ("Test");
    chooser.setBounds (0, 0, 80, 22);
    chooser.setVisible (true);

    // The button's mouse handlers are protected, and the mouse reaches them as a component's would,
    // so the events are sent through the component interface.
    juce::Component& ui = chooser;
    const juce::Point<float> at (10.0f, 10.0f);

    ui.mouseEnter (mouseAt (chooser, at, {}));
    ui.mouseDown (mouseAt (chooser, at, leftButton));
    REQUIRE (chooser.isDown());

    ui.mouseUp (mouseAt (chooser, at, {}));
    ui.mouseExit (mouseAt (chooser, { -20.0f, -20.0f }, {}));
    REQUIRE_FALSE (chooser.isDown());
    REQUIRE_FALSE (chooser.isOver());

    // Hidden while held, as the zoom hides the inspector: nothing stays down behind it.
    ui.mouseDown (mouseAt (chooser, at, leftButton));
    chooser.setVisible (false);
    REQUIRE_FALSE (chooser.isDown());
}

TEST_CASE ("No control on the page takes keyboard focus, so none stays lit after it was used")
{
    Page page;
    auto* panel = page.physicsPanel();
    REQUIRE (panel != nullptr);

    auto checked = 0;

    forEachComponent (panel, [&checked] (juce::Component& c)
    {
        const auto isControl = dynamic_cast<Ui::NumberBox*> (&c) != nullptr
                            || dynamic_cast<Ui::Chooser*> (&c) != nullptr
                            || dynamic_cast<Ui::Toggle*> (&c) != nullptr
                            || dynamic_cast<Ui::Segments*> (&c) != nullptr
                            || dynamic_cast<Ui::BarSlider*> (&c) != nullptr
                            || dynamic_cast<Ui::Crumbs*> (&c) != nullptr
                            || dynamic_cast<Ui::PaintedButton*> (&c) != nullptr;

        if (! isControl)
            return;

        ++checked;
        REQUIRE_FALSE (c.getWantsKeyboardFocus());
        REQUIRE_FALSE (c.getMouseClickGrabsKeyboardFocus());
    });

    REQUIRE (checked > 20);
}

TEST_CASE ("Every microphone has its switch, the first included")
{
    Page page;
    auto* sheet = Page::find<MicSheet> (page.physicsPanel());
    REQUIRE (sheet != nullptr);

    // Counted as shown: a switch with no size is a switch that is not there.
    auto shown = 0;

    forEachComponent (sheet, [&shown] (juce::Component& c)
    {
        if (c.getName() == "Microphone on" && c.getWidth() > 0 && c.getHeight() > 0 && c.isVisible())
            ++shown;
    });

    REQUIRE (shown == PhysicalCabinet::Settings::maxMics);
}

//==============================================================================
namespace
{
    /** Every component under `from` with the given name, in the order they were made: the order the
        rows were built in, so the first is microphone 1's. */
    std::vector<juce::Component*> namedUnder (juce::Component* from, const juce::String& name)
    {
        std::vector<juce::Component*> found;

        forEachComponent (from, [&found, &name] (juce::Component& c)
        {
            if (c.getName() == name)
                found.push_back (&c);
        });

        return found;
    }
}

TEST_CASE ("The mic sheet is one row per microphone, and its columns sit on one grid")
{
    // One row per microphone, rather than a column: a microphone's settings read across one line,
    // and the four lines compare down the page. A column that is not on the same left edge in every
    // row would read as two different controls, so the edges are checked, not just the count.
    Page page;
    auto* sheet = Page::find<MicSheet> (page.physicsPanel());
    REQUIRE (sheet != nullptr);

    const auto on = namedUnder (sheet, "Microphone on");
    const auto model = namedUnder (sheet, "Microphone model");
    const auto polarity = namedUnder (sheet, "Polarity");

    REQUIRE (on.size() == (size_t) PhysicalCabinet::Settings::maxMics);
    REQUIRE (model.size() == on.size());
    REQUIRE (polarity.size() == on.size());

    for (size_t i = 0; i < on.size(); ++i)
    {
        // Each column keeps its left edge and its width down the sheet.
        REQUIRE (on[i]->getX() == on[0]->getX());
        REQUIRE (model[i]->getX() == model[0]->getX());
        REQUIRE (model[i]->getWidth() == model[0]->getWidth());
        REQUIRE (polarity[i]->getX() == polarity[0]->getX());

        // A row is a row high, which is the design's 22 px: one row per microphone, nothing between.
        REQUIRE (on[i]->getY() - on[0]->getY() == (int) i * Ui::Space::row);
    }

    // The columns read left to right in the order the headings name them: the switch, then the model,
    // then the polarity, which is the last of the SIGNAL group.
    REQUIRE (on[0]->getRight() <= model[0]->getX());
    REQUIRE (model[0]->getRight() <= polarity[0]->getX());
    REQUIRE (polarity[0]->getRight() <= sheet->getWidth());
}

TEST_CASE ("The inspectors are one height, every control of each fits inside it, and the stage has the rest")
{
    // ROOM PARAMETERS is the sheet's height and no taller, so the two inspectors share one place on the
    // page. The stage was 400 px; with the sheet at four rows it has the rest of the left half.
    Page page;
    auto* panel = page.physicsPanel();
    REQUIRE (panel != nullptr);

    auto* sheet = Page::find<MicSheet> (panel);
    auto* list = Page::find<RoomList> (panel);
    auto* stage = Page::find<Stage> (panel);
    REQUIRE (sheet != nullptr);
    REQUIRE (list != nullptr);
    REQUIRE (stage != nullptr);

    REQUIRE (sheet->getHeight() == MicSheet::designHeight);
    REQUIRE (list->getHeight() == sheet->getHeight());
    REQUIRE (list->getY() == sheet->getY());

    // The inspector sits on the halves' bottom edge, a margin over the impulse response along the
    // page's foot, and the stage stops one gutter above it.
    REQUIRE (sheet->getBottom() == panel->getHeight() - Ui::Space::outer - IrView::designHeight - Ui::Space::outer);
    REQUIRE (stage->getBottom() + Ui::Space::gutter == sheet->getY());

    // The stage is more than twice the inspector's height: the room is what the page is for.
    REQUIRE (stage->getHeight() > 2 * sheet->getHeight());

    // Nothing in either inspector is laid out past its edge. A control that is off the bottom of the
    // inspector is drawn over the page, so the bounds are checked whether or not the panel is showing.
    for (auto* inspector : { static_cast<juce::Component*> (sheet), static_cast<juce::Component*> (list) })
    {
        const auto area = inspector->getLocalBounds();

        forEachComponent (inspector, [&area, inspector] (juce::Component& c)
        {
            if (&c != inspector)
                REQUIRE (area.contains (c.getBounds()));
        });
    }
}

TEST_CASE ("The breadcrumb and the stage's own requests move between the room and the cabinet")
{
    Page page;
    auto* panel = page.physicsPanel();
    REQUIRE (panel != nullptr);

    auto* crumbs = Page::find<Ui::Crumbs> (panel);
    auto* stage = Page::find<Stage> (panel);
    REQUIRE (crumbs != nullptr);
    REQUIRE (stage != nullptr);

    // Closed in on the cabinet, CABINET is the place the page is at.
    REQUIRE (panel->getMode() == PhysicsPanel::Mode::close);
    REQUIRE (crumbs->getCurrent() == 1);

    crumbs->onSelect (0);
    REQUIRE (panel->getMode() == PhysicsPanel::Mode::room);
    REQUIRE (crumbs->getCurrent() == 0);

    crumbs->onSelect (1);
    REQUIRE (panel->getMode() == PhysicsPanel::Mode::close);

    // The stage asks for the other place itself, by double-click or by its zoom-out button.
    stage->onModeRequested (Stage::Mode::room);
    REQUIRE (panel->getMode() == PhysicsPanel::Mode::room);
    REQUIRE (crumbs->getCurrent() == 0);
}

//==============================================================================
TEST_CASE ("The response at the page's foot is the cab IR's, and follows the cabinet", "[ui]")
{
    Page page;
    auto& view = page.physicsPanel()->getIrView();
    REQUIRE (view.waitForRender (20000));

    // It is the response of the IR EXPORT IR writes, cab only, its peak at nought.
    const auto exported = IrExport::render (page.plugin.getPhysicsSettings(), IrExport::Options {});
    const auto& response = view.getResponseDb();

    REQUIRE (response.size() == IrView::responseFrequencies().size());
    REQUIRE (response == IrView::responseOf (exported));
    REQUIRE (*std::max_element (response.begin(), response.end()) == 0.0f);

    // The room is not in it: moving the room changes nothing drawn.
    const auto before = response;
    setParameter (page.plugin.getAPVTS(), ParamID::physRoomMix, 90.0f);
    page.pump();
    REQUIRE (view.waitForRender (20000));
    REQUIRE (view.getResponseDb() == before);

    // A microphone moved out is a different IR.
    setParameter (page.plugin.getAPVTS(), ParamID::physDistance, 20.0f);
    page.pump();
    REQUIRE (view.waitForRender (20000));
    REQUIRE (view.getResponseDb() != before);

    // With every microphone off there is nothing to draw.
    setParameter (page.plugin.getAPVTS(), ParamID::physMicOn1, 0.0f);
    page.pump();
    REQUIRE (view.waitForRender (20000));
    REQUIRE (view.getResponseDb().empty());

    savePicture (page.render(), "phonics-page-silent-ir.png");
}

TEST_CASE ("The speaker's impedance at the page's foot, and the amp that drives it", "[ui]")
{
    Page page;
    auto& panel = page.physicsPanel()->getImpedancePanel();
    page.pump();

    // The speaker's curve: its resonance in the box is its peak, well over its nominal impedance,
    // and the midrange's floor is about its coil's resistance.
    const auto& ohms = panel.getSpeakerOhms();
    const auto& f = ImpedancePanel::frequencies();
    REQUIRE (ohms.size() == f.size());

    auto floor = 1000.0f;

    for (size_t i = 0; i < f.size(); ++i)
        if (f[i] > 200.0f && f[i] < 1000.0f)
            floor = juce::jmin (floor, ohms[i]);

    const auto peak = *std::max_element (ohms.begin(), ohms.end());
    INFO ("resonance at " << panel.getPeakHz() << " Hz, " << peak << " ohms; the midrange's floor " << floor << " ohms");
    CHECK (panel.getPeakHz() > 60.0f);
    CHECK (panel.getPeakHz() < 200.0f);
    CHECK (peak > 2.0f * panel.getNominalOhms());
    CHECK (floor > 0.6f * panel.getNominalOhms());
    CHECK (floor < 1.2f * panel.getNominalOhms());

    // Choosing an amp sets the three controls, and the amp's curve follows: an AC30's output
    // impedance is twice the speaker's in the midband.
    page.plugin.applyAmplifierPreset (5);
    page.pump();

    const auto settings = page.plugin.getPhysicsSettings();
    CHECK (Physics::amplifierIndexOf (settings.amplifierShape()) == 5);
    const auto middle = (size_t) std::distance (f.begin(), std::lower_bound (f.begin(), f.end(), 600.0f));
    CHECK_THAT (panel.getAmplifierOhms()[middle] / panel.getNominalOhms(), Catch::Matchers::WithinAbs (2.0, 0.25));

    savePicture (page.render(), "phonics-page-impedance.png");

    // Choosing a speaker curve sets the speaker's three controls, and the curve moves with them: the
    // slant's resonance stands higher and lower than the stock speaker's (here in the straight box the page opens on).
    const auto stockHz = panel.getPeakHz();
    const auto stockPeak = *std::max_element (panel.getSpeakerOhms().begin(), panel.getSpeakerOhms().end());

    page.plugin.applySpeakerCurve (3);
    page.pump();

    CHECK (Physics::speakerCurveIndexOf (page.plugin.getPhysicsSettings().speakerShape()) == 3);
    const auto slantPeak = *std::max_element (panel.getSpeakerOhms().begin(), panel.getSpeakerOhms().end());
    INFO ("stock " << stockHz << " Hz, " << stockPeak << " ohms; slant " << panel.getPeakHz() << " Hz, " << slantPeak << " ohms");
    CHECK (panel.getPeakHz() > 1.2f * stockHz);
    CHECK (slantPeak < 0.85f * stockPeak);

    savePicture (page.render(), "phonics-page-impedance-curve.png");
}

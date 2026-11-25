#pragma once

#include "PluginProcessor.h"
#include "CabBuilder.h"
#include "CloseView.h"
#include "Controls.h"
#include "MicStrip.h"
#include "RoomView.h"

#include <array>
#include <memory>

/**
    The page, in two halves: the microphones and the room they are in on the left, the
    cabinet they are pointed at on the right. Miking and building are separate jobs done
    at separate times, so they do not share a column.

    **The left half has two views of the same microphones.** CLOSE is the cabinet's front,
    with each microphone where it stands on the baffle; ROOM is the room, with the cabinet
    standing in it and the room microphone out on the floor. Both are drawn from the model,
    and the page remembers which one is showing. Switching animates for a third of a second:
    the view leaving shrinks and fades, the one arriving grows into place.

    **What is drawn is the model.** The cones are where the layout puts them, the room is
    `Physics::roomFor`, and every readout -- fc, Qtc, the panel's ring, RT60 -- is computed
    from the same numbers the engine is built from rather than typed in beside it.

    Laid out once, at the size the design was drawn at (`designWidth` by `designHeight`);
    the window scales the whole page rather than re-laying it out, so nothing in here
    depends on the window's size. Polled by `refresh()`, because a host can move any of
    it without the page being touched.

    **ENCLOSURE is shown and locked.** A port you build yourself and a slanted front are
    not in the model yet; the row says what the box is -- a ported preset reads PORTED --
    and that those are the choices coming.
*/
class PhysicsPanel : public juce::Component
{
public:
    explicit PhysicsPanel (PluginProcessor&);
    ~PhysicsPanel() override;

    enum class Mode { close, room };

    /** Shows the close view or the room view. With `animate`, the change is a move of about
        a third of a second; without it, it is a cut. */
    void setMode (Mode, bool animate = true);
    Mode getMode() const noexcept { return mode; }

    /** Advances a move between the two views to `seconds` on the monotonic clock. The
        vertical-blank attachment calls this while a move runs; a test calls it to draw a
        given frame of one. */
    void stepTransition (double seconds);

    /** The microphone the close view, the strip and the dials are editing. */
    int getSelectedMic() const noexcept { return selectedMic; }

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();

    void lookAndFeelChanged() override { repaint(); }

    static constexpr int designWidth = 1480, designHeight = 602;

private:
    void buildCabinetControls();

    void setParameter (const char* parameterID, float value);
    void setGesture (const char* parameterID, bool begin);

    /** Selects the microphone the close view, the strip and the dials are editing. */
    void selectMic (int slot);

    /** The seven dials of the left half, bound to what the current view shows. */
    void updateDials();

    /** The move between the views: where it is, and the end of it. */
    void applyTransition();
    void finishTransition();
    void onSweepFrame (double seconds);

    /** An edit from the builder or the fields. A preset being heard becomes a cabinet of
        your own first, so the edit lands on the box you were looking at. */
    void applyLayout (Physics::CabinetLayout);

    void chooseCustom();
    void showPresetMenu();
    void showModelMenu();

    /** The size class with the most cones in the layout: the one the box figures and
        the model picker describe when nothing else says which. */
    static int mainSize (const Physics::CabinetLayout&);

    void drawFigures (juce::Graphics&);

    PluginProcessor& processorRef;

    // Mic & room.
    Ui::Segments modeChoice;
    Ui::MicStrip micStrip;
    CloseView closeView;
    RoomView room;
    std::array<std::unique_ptr<Ui::CompactDial>, 7> dials;

    Mode mode = Mode::close;
    int selectedMic = 0;

    /** What the dials are bound to, so they are only rebound when the view or the
        selection moves. */
    Mode dialMode = Mode::close;
    int dialMic = -1;

    /** The move between the views. `progress` runs from 0 (close) to 1 (room); `target` is
        where it is going. The attachment exists only while a move is running. */
    float progress = 0.0f, target = 0.0f;
    double lastStep = -1.0;
    std::unique_ptr<juce::VBlankAttachment> sweep;

    // Cabinet.
    Ui::PaintedButton presetButton { "Preset" }, customButton { "Custom" }, modelButton { "Speaker model" };
    Ui::NumberField widthField { "W", "CM" }, heightField { "H", "CM" }, depthField { "D", "CM" };
    Ui::Segments backChoice, materialChoice;
    Ui::Segments boxChoice, portShape, portSide, frontChoice;
    Ui::NumberField portTuning { "", "HZ" };
    CabBuilder builder;

    // What refresh() last saw, so a timer tick that changes nothing paints nothing.
    PhysicalCabinet::Settings settings;
    Physics::CabinetLayout layout;
    int paletteSize = Physics::size12;
    float excursion = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhysicsPanel)
};

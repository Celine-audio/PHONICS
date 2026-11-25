#pragma once

#include "PluginProcessor.h"
#include "CabBuilder.h"
#include "Controls.h"
#include "MicSheet.h"
#include "RoomList.h"
#include "Stage.h"

#include <memory>

/**
    The page, in two halves: the microphones and the room they are in on the left, the cabinet
    they are pointed at on the right. Miking and building are separate jobs done at separate
    times, so they do not share a column.

    **The left half is the stage, and under it the inspector.** The stage is the room and the
    cabinet as one scene with a camera (see Stage): CLOSE looks at the front of the cabinet with
    the microphones on its baffle, ROOM looks at the room with the cabinet and the room microphones
    standing in it. Moving between them is a zoom. The inspector under the stage is the microphone
    sheet in CLOSE and the room's parameters in ROOM, and it changes over at the middle of the zoom.
    The room's size is a bar along the bottom of the room preview, shown only in ROOM. The title
    row's breadcrumb, ROOM › CABINET, is the way between the two places.

    **What is drawn is the model.** The cones are where the layout puts them, the room is
    `Physics::roomFor`, and every readout -- RT60, the reflections, the room microphone's distance,
    the capsule's proximity -- is computed from the same numbers the engine is built from rather
    than typed in beside it.

    Laid out once, at the size the design was drawn at (`designWidth` by `designHeight`), on the
    page's spacing (`Ui::Space`); the window scales the whole page rather than re-laying it out.
    Polled by `refresh()`, because a host can move any of it without the page being touched.

    **ENCLOSURE is shown and locked.** A port you build yourself and a slanted front are not in the
    model yet; the row says what the box is -- a ported preset reads PORTED -- and that those are
    the choices coming.
*/
class PhysicsPanel : public juce::Component
{
public:
    explicit PhysicsPanel (PluginProcessor&);
    ~PhysicsPanel() override;

    using Mode = Stage::Mode;

    /** Moves the stage to CLOSE or ROOM. With `animate`, the move is a zoom; without it, a cut. */
    void setMode (Mode, bool animate = true);
    Mode getMode() const noexcept { return stage.getMode(); }

    /** Advances the zoom to `seconds` on the monotonic clock. The stage's
        vertical-blank clock calls this while a move runs; a test calls it to step a move by hand. */
    void advance (double seconds);

    /** The microphone the stage, the sheet and the list are editing. */
    int getSelectedMic() const noexcept { return selectedMic; }

    /** Selects the microphone the stage, the sheet and the list are editing. */
    void selectMic (int slot);

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();

    void lookAndFeelChanged() override { repaint(); }

    /** The page's size in the design: the window's canvas less the toolbar and the page's margin. */
    static constexpr int designWidth = 1480, designHeight = 795;

private:
    void buildCabinetControls();

    void setParameter (const char* parameterID, float value);
    void setGesture (const char* parameterID, bool begin);

    /** Brings the side panel in and out with the zoom. The inspector changes over at the middle of
        the move, and nothing is faded: a panel is shown or it is not, so no frame of the zoom has a
        half-drawn panel over a ground of the wrong colour. `eased` is how far the move has got,
        0 CLOSE to 1 ROOM. */
    void updateSidePanels (float eased);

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
    Ui::Crumbs crumbs;
    Stage stage;
    MicSheet sheet;
    RoomList roomList;

    int selectedMic = 0;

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

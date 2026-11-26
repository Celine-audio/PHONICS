#pragma once

#include "PluginProcessor.h"
#include "CabBuilder.h"
#include "Controls.h"
#include "DriverList.h"
#include "EnclosurePanel.h"
#include "ImpedancePanel.h"
#include "IrView.h"
#include "MicSheet.h"
#include "PortList.h"
#include "RoomList.h"
#include "Stage.h"
#include "TechnicalPanel.h"

#include <memory>

/**
    The page, in two halves: the microphones and the room they are in on the left, the cabinet
    on the right. Miking and building are separate jobs done at separate
    times, so they do not share a column.

    **The left half is the stage, and under it the inspector.** The stage is the room and the
    cabinet as one scene with a camera (see Stage): CLOSE looks at the front of the cabinet with
    the microphones on its baffle, ROOM looks at the room with the cabinet and the room microphones
    standing in it. Moving between them is a zoom. The inspector under the stage is the microphone
    sheet in CLOSE and the room's parameters in ROOM, and the two fade over the middle of the zoom.
    The title row's breadcrumb, ROOM | CABINET, is the way between the two places.

    **The right half is the cabinet.** At the right end of its title row, the preset chooser: a
    saved layout to start from, or CUSTOM for the one you built, with what the preset is beside it.
    Under the title the builder, where the speakers and ports are moved on the baffle, and beside the
    builder a column, top to bottom: ENCLOSURE, the box's size, front, back and panels
    (`EnclosurePanel`); DRIVERS, every speaker as a row (`DriverList`); PORTS, every port as a row
    (`PortList`); and TECHNICAL, the figures it all comes out to (`TechnicalPanel`).

    **Along the foot, the cab IR and the speaker's impedance.** Under the left half, the frequency
    response of the cab IR EXPORT IR would write (`IrView`), rendered again whenever what it depends
    on changes; under the right, the speaker's impedance with the amp driving it, and the amp's
    controls (`ImpedancePanel`).

    **What is drawn is the model.** The cones are where the layout puts them, the room is
    `Physics::roomFor`, and every readout -- RT60, the reflections, the room microphone's distance,
    the capsule's proximity -- is computed from the same numbers the engine is built from rather
    than typed in beside it.

    Laid out once, at the size the design was drawn at (`designWidth` by `designHeight`), on the
    page's spacing (`Ui::Space`); the window scales the whole page rather than re-laying it out.
    Polled by `refresh()`, because a host can move any of it without the page being touched.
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

    /** The response and the impedance at the page's foot, for the tests. */
    IrView& getIrView() noexcept { return irView; }
    ImpedancePanel& getImpedancePanel() noexcept { return impedance; }

    void lookAndFeelChanged() override { repaint(); }

    /** The page's size in the design: the window's canvas less the toolbar and the page's margin. */
    static constexpr int designWidth = 1510, designHeight = 810;

private:
    void buildCabinetControls();

    void setParameter (const char* parameterID, float value);
    void setGesture (const char* parameterID, bool begin);

    /** Brings the inspectors in and out with the zoom: the one leaving fades over the first half,
        the one arriving over the second, over a ground that stays put. `eased` is how far the move
        has got, 0 CLOSE to 1 ROOM. */
    void updateSidePanels (float eased);

    /** An edit from the builder, the driver list or the box. A preset being heard becomes a cabinet
        of your own first, so the edit lands on the box you were looking at. */
    void applyLayout (Physics::CabinetLayout);

    void chooseCustom();
    void showPresetMenu();

    /** The size class with the most cones in the layout: the speaker a first port is tuned to. */
    static int mainSize (const Physics::CabinetLayout&);

    PluginProcessor& processorRef;

    // Mic & room.
    Ui::Crumbs crumbs;
    Stage stage;
    MicSheet sheet;
    RoomList roomList;

    int selectedMic = 0;

    // Cabinet.
    Ui::Chooser preset { "Cabinet preset" };
    CabBuilder builder;
    EnclosurePanel enclosure;
    DriverList drivers;
    PortList ports;
    TechnicalPanel technical;

    // Along the foot: the cab's response under the left half, the speaker's impedance under the right.
    IrView irView;
    ImpedancePanel impedance;

    // What refresh() last saw, so a timer tick that changes nothing paints nothing.
    PhysicalCabinet::Settings settings;
    Physics::CabinetLayout layout;
    float excursion = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhysicsPanel)
};

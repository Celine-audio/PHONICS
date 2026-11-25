#pragma once

#include "PluginProcessor.h"
#include "CabBuilder.h"
#include "Controls.h"
#include "RoomView.h"

#include <array>
#include <memory>

/**
    The page, in two halves: the microphones and the room they are in on the left, the
    cabinet they are pointed at on the right. Miking and building are
    separate jobs done at separate times, so they do not share a column.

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

    void paint (juce::Graphics&) override;
    void resized() override;

    void refresh();

    void lookAndFeelChanged() override { repaint(); }

    static constexpr int designWidth = 1480, designHeight = 602;

private:
    void buildMicChoices();
    void buildCabinetControls();

    void setParameter (const char* parameterID, float value);
    float parameterValue (const char* parameterID) const;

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
    std::array<Ui::Segments, 3> micGroups;
    RoomView room;
    std::array<std::unique_ptr<Ui::CompactDial>, 8> dials;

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

#pragma once

#include "Lean.h"
#include "dsp/PhysicalCabinet.h"

#include <array>
#include <functional>
#include <memory>
#include <vector>

/**
    The room inspector: the strip under the stage in ROOM, titled ROOM PARAMETERS. Its parameters
    are laid out horizontally, in columns of groups -- SPACE, SPEAKER, CABINET, ROOM MICS and then
    MEASURED, which is what the room comes out to be. Each group has its heading over a rule, and
    each row is a label and then either a field (a value you can change) or plain text (a figure
    the room measures, which you cannot).

    **It is no taller than four rows.** The microphone sheet is the same height, and the two
    inspectors swap in the same place, so every group fits four rows. A place on the floor is one
    row with its X and its Y side by side, the column names in the group's heading over them: the
    cabinet's POSITION, and each room microphone's, A over B.

    The measured figures are read-only and are the page's to give: the room's dimensions, the
    reverberation time, the number of reflections, and how far room microphone A stands from the
    cabinet.

    Every edit is reported as a parameter ID and a value in the parameter's own units, except the
    placement preset, which is a gesture the processor applies as a set of parameters.
*/
class RoomList : public juce::Component
{
public:
    RoomList();
    ~RoomList() override;

    /** What the room measures to be, for the settings it is built from. */
    struct Figures
    {
        Physics::RoomSpec room;
        float rt60 = 0.0f;
        int reflections = 0;
        float roomMicDistance = 0.0f;

        /** The plugin's output is mono: one channel, one room microphone, and MODE held at MONO. */
        bool monoOutput = false;

        /** Dual Mono routing is active: each channel is mono, so MODE is held at MONO. */
        bool dualMono = false;
    };

    void setState (const PhysicalCabinet::Settings&, const Figures&);

    std::function<void (const char* parameterID, float value)> onParameter;
    std::function<void (const char* parameterID, bool begin)> onGesture;

    /** The cabinet was put on a placement preset: Corner, Wall or Center. */
    std::function<void (int placement)> onPlacement;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** The rows a group may have. Four, so the inspector is the height of four rows under its title
        and the microphone sheet can share its place. */
    static constexpr int rowsPerGroup = 4;

    /** The inspector's size in the design: the width of the left half, and the height of the title
        and a group heading over `rowsPerGroup` rows, with the page's inner padding. It is the same
        as `MicSheet::designHeight`. */
    static constexpr int designWidth = 752;

    /** The label column's width, design pixels: as wide as the longest label, "POSITION". */
    static constexpr float labelColumn = 64.0f;
    static constexpr int designHeight = 2 * Ui::Space::inner + Ui::Space::sectionHeader + Ui::Space::gutter
                                      + Ui::Space::sectionHeader + rowsPerGroup * Ui::Space::row;

private:
    /** One thing in a group: its label and either the field that changes the value or the text of
        the figure it shows. It sits in row `row`, `left` from the group's left edge and `width` wide,
        with `labelWidth` of that for its label, so a row can hold an X and a Y side by side. A `hint`
        is a column's name, drawn in the group's heading over the cell's field. */
    struct Cell
    {
        int row = 0;
        float left = 0.0f;
        float width = 0.0f;
        juce::String label;
        juce::Component* control = nullptr;
        int readout = -1;
        /** The label column: one width for the whole inspector, so every field in a group starts on
            one vertical -- a place's X field under the heading's X and over ANGLE's field. */
        float labelWidth = labelColumn;
        juce::String hint = {};
    };

    /** A group under one heading, its cells in the rows the heading is over. */
    struct Group
    {
        juce::String heading;
        float width = 0.0f;
        std::vector<Cell> cells;
    };

    void value (const char* parameterID, float value);
    void gesture (const char* parameterID, bool begin);
    void showPatternMenu();
    void showPlacementMenu();

    /** The groups as they are laid out, in order, from the page's spacing. */
    std::vector<Group> groups();

    PhysicalCabinet::Settings settings;
    Figures figures;

    Ui::NumberBox mix, size, damping, drive, cabinetX, cabinetY, cabinetAngle, cabinetTilt;
    Ui::Chooser placement { "Cabinet placement" }, pattern { "Room microphone pattern" };
    Ui::Segments mode;
    std::array<std::unique_ptr<Ui::NumberBox>, 2> micX, micY;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RoomList)
};

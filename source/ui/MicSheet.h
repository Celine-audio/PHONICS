#pragma once

#include "Lean.h"
#include "MicCatalog.h"
#include "dsp/PhysicalCabinet.h"

#include <array>
#include <functional>
#include <memory>

/**
    The microphone inspector: the strip under the stage in CLOSE. One row per microphone, so a
    microphone's settings read across one line and the four lines compare down the page. The
    selected microphone's row is outlined in the accent.

    The columns run under three group headings that span them: SIGNAL (the switch, the model, the
    gain, the polarity), POSITION (where the capsule is on the baffle and how it is aimed) and TECHNICAL
    (what the capsule is, read-only: its pattern, its proximity lift and the capsule it was drawn from).
    A second header row names each column.

    **Editable and information are drawn differently.** A value you can change is a field, a box
    with a rule round it; TECHNICAL is text with no box, because nothing in it can be changed here.

    Every edit is a parameter. The sheet reports each one by its parameter ID, bracketed as a
    gesture where it is a drag, so the page is the one place that writes to the processor. A
    disabled microphone's cells are dimmed but still answer, because a microphone is set up before
    it is switched on. Every microphone has a switch, the first included.

    The sheet is as tall as its rows need and no taller: the stage takes the rest of the left half.
    Its height is the room parameters' height as well (`RoomList`), so the two inspectors swap at
    the same place on the page.
*/
class MicSheet : public juce::Component
{
public:
    MicSheet();
    ~MicSheet() override;

    /** Shows `settings` with `selectedSlot` as the microphone being edited. When `panLocked` is
        true (Dual Mono or mono output), the pan column is dimmed and does not answer. */
    void setState (const PhysicalCabinet::Settings&, int selectedSlot, bool panLocked = false);

    /** A value, in the parameter's own units, for `parameterID`. */
    std::function<void (const char* parameterID, float value)> onParameter;

    /** Brackets a drag of one of the parameters, so the host sees one gesture. */
    std::function<void (const char* parameterID, bool begin)> onGesture;

    /** A row was clicked, or one of its controls was touched. */
    std::function<void (int slot)> onSelected;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    /** The inspector's size in the design: the width of the left half, and the height of one
        group heading, its column names, a gap, and one row per microphone, with the page's inner
        padding above and below. `RoomList` is the same height, so both fit the same place. */
    static constexpr int designWidth = 752;
    static constexpr int designHeight = 2 * Ui::Space::inner + 2 * Ui::Space::sectionHeader
                                      + Ui::Space::gutter + PhysicalCabinet::Settings::maxMics * Ui::Space::row;

private:
    struct Row;

    void value (const char* parameterID, float value);
    void gesture (const char* parameterID, bool begin);
    void select (int slot);
    void showModelMenu (int slot);

    std::array<std::unique_ptr<Row>, PhysicalCabinet::Settings::maxMics> rows_;
    PhysicalCabinet::Settings settings;
    int selected = 0;
    bool panLocked_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MicSheet)
};

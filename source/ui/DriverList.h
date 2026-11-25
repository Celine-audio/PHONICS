#pragma once

#include "CabinetColumn.h"
#include "Controls.h"
#include "physics/CabinetLayout.h"

#include <array>
#include <functional>
#include <memory>

/**
    The cabinet's speakers as a sheet, one row per speaker, the way the microphone sheet lists
    the microphones: its number, its size, its model, where it sits on the baffle, and a way to
    take it out; under the rows, a way to put one in. Every edit is a whole layout handed to
    `onLayout`, which the page sends to the processor, so this keeps no state of its own.

    **An edit that cannot be built is refused.** A speaker made bigger than the space round it,
    moved onto another, or off the baffle is left where it was -- the builder's own rule
    (`CabBuilder::fits`), so the list and the builder agree on what a cabinet can be.

    **A speaker is one choice: its size and its model**, in one field (`12" VINTAGE`) whose menu
    lists every speaker under its size. The model belongs to the size: every cone of one size in
    the box is the same driver, which is what lets the model integrate a size once (CLAUDE.md, "The
    chain, once"), so picking a model changes every speaker of that size, and the menu's heading
    says so. Picking one of another size makes the row that size, where it fits.

    The row picked -- in this list or on the builder -- is the highlighted cone: a band behind the
    row and the accent bar at its edge, as in the microphone sheet.
*/
class DriverList : public juce::Component
{
public:
    DriverList();
    ~DriverList() override;

    /** Shows `layout` with `speaker` as the twelve-inch model, `speaker10` as the ten-inch one and
        `highlighted` as the marked row. */
    void setState (const Physics::CabinetLayout&, int speaker, int speaker10, int highlighted);

    std::function<void (const Physics::CabinetLayout&)> onLayout;

    /** A model chosen for every speaker of a size: the size, and its index in that size's table. */
    std::function<void (int size, int model)> onSpeaker;
    std::function<void (int cone)> onHighlight;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    static constexpr int maxRows = Physics::maxLayoutDrivers;

    /** The list's size in the design: its heading, its column names, and a row per speaker the box
        can hold; the add button sits in the first free one. */
    static constexpr int designWidth = CabinetColumn::width;
    static constexpr int designHeight = 2 * Ui::Space::sectionHeader + maxRows * Ui::Space::row;

private:
    struct Row;

    void edit (const Physics::CabinetLayout&);
    void select (int cone);
    /** The row's speaker: every model, grouped by size. */
    void showSpeakerMenu (int cone);
    void addSpeaker();

    /** Where a new speaker of `size` would go: the first place on the baffle it fits, scanning from
        the top left, or false if there is none. */
    static bool freeSpot (const Physics::CabinetLayout&, int size, juce::Point<float>& out);

    std::array<std::unique_ptr<Row>, maxRows> rows;
    juce::TextButton add { "+ ADD SPEAKER" };

    Physics::CabinetLayout layout;
    int speaker = 0, speaker10 = 0;
    int highlighted = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DriverList)
};

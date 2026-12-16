#include "DriverList.h"

#include "CabBuilder.h"
#include "Lean.h"

#include "physics/Drivers.h"

#include <cmath>

using namespace Ui;

namespace
{
    constexpr float rowHeight = (float) Space::row;
    constexpr float headingHeight = (float) Space::sectionHeader;
    constexpr float cellGap = (float) Space::cell;
    constexpr float rowsTop = 2.0f * headingHeight;

    // The columns, left to right: the speaker's number, the speaker -- its size and its model as one
    // choice, `12" VINTAGE` -- where it is across and up the baffle, rear or front mounting, and the
    // button that takes it out.
    enum Column { numberColumn, speakerColumn, xColumn, yColumn, mountColumn, removeColumn, columnCount };

    constexpr std::array<float, columnCount> widths { 22.0f, 164.0f, 62.0f, 62.0f, 88.0f, 22.0f };

    float leftOf (int column)
    {
        auto x = 0.0f;

        for (int c = 0; c < column; ++c)
            x += widths[(size_t) c] + cellGap;

        return x;
    }

    juce::Rectangle<float> cellAt (int row, int column)
    {
        return { leftOf (column), rowsTop + (float) row * rowHeight, widths[(size_t) column], rowHeight };
    }

    /** A field's rectangle: its cell less half a gap above and below, so rows of fields stand apart. */
    juce::Rectangle<float> fieldAt (int row, int column)
    {
        return cellAt (row, column).reduced (0.0f, cellGap * 0.5f);
    }

    juce::String headerFor (int column)
    {
        switch (column)
        {
            case numberColumn: return "#";
            case speakerColumn: return "SPEAKER";
            case xColumn:      return "X CM";
            case yColumn:      return "Y CM";
            case mountColumn:  return "MOUNT";
            default:           return {};
        }
    }

    /** What a row's speaker field says: its size and its model, `12" VINTAGE`. */
    juce::String speakerName (int size, int speaker, int speaker10)
    {
        return juce::String (Physics::sizeNames[(size_t) size]) + "  "
             + juce::String (Physics::driverForSize (size, speaker, speaker10).name).toUpperCase();
    }
}

//==============================================================================
struct DriverList::Row
{
    Row (DriverList& o, int i) : owner (o), index (i)
    {
        speakerField.onClick = [this] { owner.select (index); owner.showSpeakerMenu (index); };

        // A position is a number in centimetres from the baffle's centre, dragged like any other
        // number on the page. A move onto another speaker or off the baffle is refused, and the
        // field comes back to where the speaker is on the next refresh.
        const auto bind = [this] (Ui::NumberBox& box, float range, bool across)
        {
            box.setRange (-range, range, 0.0f, 1);
            box.setJustification (juce::Justification::centred);
            box.onGesture = [this] (bool begin) { if (begin) owner.select (index); };
            box.onChange = [this, across] (float cm)
            {
                auto next = owner.layout;
                auto& d = next.drivers[(size_t) index];
                (across ? d.x : d.y) = cm * 0.01f;

                if (CabBuilder::fits (next, d.size, d.x, d.y, index))
                    owner.edit (next);
            };
        };

        bind (x, 40.0f, true);
        bind (y, 60.0f, false);

        mount.setOptions ({ "REAR", "FRONT" });
        mount.setStyle (false, 7.5f);
        mount.setTitle ("Mount");
        mount.onSelect = [this] (int choice)
        {
            owner.select (index);
            auto next = owner.layout;
            next.drivers[(size_t) index].rearMounted = (choice == 0);
            owner.edit (next);
        };

        remove.setGlyph (juce::String::fromUTF8 ("\xc3\x97"));
        remove.setTooltip ("Remove this speaker");
        remove.onClick = [this]
        {
            // A cabinet keeps at least one speaker: a box with nothing in it is not a cabinet.
            if (owner.layout.count <= 1)
                return;

            auto next = owner.layout;

            for (int k = index; k + 1 < next.count; ++k)
                next.drivers[(size_t) k] = next.drivers[(size_t) k + 1];

            --next.count;
            next.drivers[(size_t) next.count] = {};
            owner.select (-1);
            owner.edit (next);
        };
    }

    DriverList& owner;
    const int index;

    Ui::Chooser speakerField { "Speaker" };
    Ui::NumberBox x, y;
    Ui::Segments mount;
    Ui::Toggle remove { "Remove speaker" };
};

//==============================================================================
DriverList::DriverList()
{
    for (int i = 0; i < maxRows; ++i)
    {
        rows[(size_t) i] = std::make_unique<Row> (*this, i);
        auto& r = *rows[(size_t) i];

        for (auto* c : std::initializer_list<juce::Component*> { &r.speakerField, &r.x, &r.y, &r.mount, &r.remove })
            addChildComponent (c);
    }

    add.setTooltip ("Add a speaker matching the last row's size");
    add.onClick = [this] { addSpeaker(); };
    add.setWantsKeyboardFocus (false);
    add.setMouseClickGrabsKeyboardFocus (false);
    addAndMakeVisible (add);

    setTitle ("Drivers");
    setSize (designWidth, designHeight);
}

DriverList::~DriverList() = default;

void DriverList::setState (const Physics::CabinetLayout& next, int nextSpeaker, int nextSpeaker10, int nextHighlighted)
{
    const auto changed = next != layout || nextSpeaker != speaker || nextSpeaker10 != speaker10 || nextHighlighted != highlighted;

    layout = next;
    speaker = nextSpeaker;
    speaker10 = nextSpeaker10;
    highlighted = nextHighlighted;

    for (int i = 0; i < maxRows; ++i)
    {
        auto& r = *rows[(size_t) i];
        const auto shown = i < layout.count;

        for (auto* c : std::initializer_list<juce::Component*> { &r.speakerField, &r.x, &r.y, &r.mount, &r.remove })
            c->setVisible (shown);

        if (! shown)
            continue;

        const auto& d = layout.drivers[(size_t) i];
        r.speakerField.setText (speakerName (d.size, speaker, speaker10));

        r.x.setValue (d.x * 100.0f);
        r.y.setValue (d.y * 100.0f);
        r.mount.setSelected (d.rearMounted ? 0 : 1);
        r.remove.setDimmed (layout.count <= 1);
    }

    juce::Point<float> spot;
    const auto size = layout.count > 0 ? layout.drivers[(size_t) layout.count - 1].size : Physics::size12;
    add.setEnabled (layout.count < maxRows && freeSpot (layout, size, spot));

    resized();

    if (changed)
        repaint();
}

void DriverList::edit (const Physics::CabinetLayout& next)
{
    if (onLayout)
        onLayout (next);
}

void DriverList::select (int cone)
{
    if (cone != highlighted)
    {
        highlighted = cone;
        repaint();
    }

    if (onHighlight)
        onHighlight (cone);
}

void DriverList::showSpeakerMenu (int cone)
{
    // Every speaker the model has, under its size. Picking one of the row's own size changes the
    // model of every speaker of that size -- one size is one driver in the model (CLAUDE.md, "The
    // chain, once") -- and the heading says so; picking one of another size makes this speaker
    // that size, where it fits, and that size's model the one picked.
    juce::PopupMenu menu;
    const auto& d = layout.drivers[(size_t) cone];

    for (int size = 0; size < Physics::numSizes; ++size)
    {
        const auto fits = size == d.size || CabBuilder::fits (layout, size, d.x, d.y, cone);
        menu.addSectionHeader (juce::String (Physics::sizeNames[(size_t) size]) + " SPEAKERS");

        const auto current = size == Physics::size10 ? speaker10 : speaker;

        for (int m = 0; m < Physics::modelsForSize (size); ++m)
        {
            const auto& model = Physics::driverForSize (size, m, m);
            juce::PopupMenu::Item item (juce::String (model.name).toUpperCase());
            item.shortcutKeyDescription = "INSPIRED BY " + juce::String (model.inspiredBy).toUpperCase();
            item.setTicked (size == d.size && (Physics::modelsForSize (size) <= 1 || m == current));
            item.setEnabled (fits);
            item.setAction ([this, cone, size, m]
            {
                if (size != layout.drivers[(size_t) cone].size)
                {
                    auto next = layout;
                    next.drivers[(size_t) cone].size = size;
                    edit (next);
                }

                if (Physics::modelsForSize (size) > 1 && onSpeaker)
                    onSpeaker (size, m);
            });
            menu.addItem (item);
        }
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rows[(size_t) cone]->speakerField));
}

bool DriverList::freeSpot (const Physics::CabinetLayout& layout, int size, juce::Point<float>& out)
{
    // Row by row from the top left, a centimetre at a time: the first place a speaker of this size
    // fits is where a new one goes, which fills a box the way it is usually loaded.
    const auto radius = Physics::sizeDiametersM[(size_t) size] * 0.5f;
    const auto halfW = 0.5f * layout.widthM - radius, halfH = 0.5f * layout.heightM - radius;

    for (auto y = halfH; y >= -halfH; y -= 0.01f)
        for (auto x = -halfW; x <= halfW; x += 0.01f)
            if (CabBuilder::fits (layout, size, x, y, -1))
            {
                out = { x, y };
                return true;
            }

    return false;
}

void DriverList::addSpeaker()
{
    if (layout.count >= maxRows)
        return;

    const auto size = layout.count > 0 ? layout.drivers[(size_t) layout.count - 1].size : Physics::size12;
    juce::Point<float> spot;

    if (! freeSpot (layout, size, spot))
        return;

    const auto rearMounted = layout.count > 0 ? layout.drivers[(size_t) layout.count - 1].rearMounted : true;
    auto next = layout;
    next.drivers[(size_t) next.count] = { size, spot.x, spot.y, rearMounted };
    ++next.count;

    select (next.count - 1);
    edit (next);
}

//==============================================================================
void DriverList::resized()
{
    for (int i = 0; i < maxRows; ++i)
    {
        auto& r = *rows[(size_t) i];
        r.speakerField.setBounds (fieldAt (i, speakerColumn).toNearestInt());
        r.x.setBounds (fieldAt (i, xColumn).toNearestInt());
        r.y.setBounds (fieldAt (i, yColumn).toNearestInt());
        r.mount.setBounds (fieldAt (i, mountColumn).toNearestInt());
        r.remove.setBounds (fieldAt (i, removeColumn).toNearestInt());
    }

    // The add button sits under the last speaker, in the number and size columns' width and the model's.
    const auto under = juce::jlimit (0, maxRows - 1, layout.count);
    const auto left = leftOf (speakerColumn);
    add.setBounds (juce::Rectangle<float> (left, rowsTop + (float) under * rowHeight,
                                           leftOf (xColumn) - cellGap - left, rowHeight)
                       .reduced (0.0f, cellGap * 0.5f).toNearestInt());
    add.setVisible (layout.count < maxRows);
}

void DriverList::mouseDown (const juce::MouseEvent& e)
{
    // A click on a row's number or between its fields picks that speaker.
    if (e.position.y < rowsTop)
        return;

    const auto row = (int) ((e.position.y - rowsTop) / rowHeight);

    if (row >= 0 && row < layout.count)
        select (row);
}

void DriverList::paint (juce::Graphics& g)
{
    const auto width = (float) getWidth();

    Sheet::drawHeading (g, { 0.0f, 0.0f, width, headingHeight }, "DRIVERS");

    const auto header = spaced (medium (7.5f), 1.0f);

    for (int c = 0; c < columnCount; ++c)
        text (g, headerFor (c), { leftOf (c), headingHeight, widths[(size_t) c], headingHeight }, header, Theme::phLabel(),
              c == numberColumn ? juce::Justification::centredLeft : juce::Justification::centred);

    // The picked speaker: a band a step lighter behind its row and a short accent bar at its edge, as
    // in the microphone sheet, so nothing is drawn over a field or a number.
    if (highlighted >= 0 && highlighted < layout.count)
    {
        const juce::Rectangle<float> row (0.0f, rowsTop + (float) highlighted * rowHeight, width, rowHeight);
        g.setColour (Theme::phTile());
        g.fillRect (row);
        g.setColour (Theme::accent());
        g.fillRect (row.withWidth (2.0f).reduced (0.0f, 3.0f));
    }

    for (int i = 0; i < layout.count; ++i)
        text (g, juce::String (i + 1).paddedLeft ('0', 2), cellAt (i, numberColumn).withTrimmedLeft (6.0f), mono (9.0f),
              i == highlighted ? Theme::phInk() : Theme::phLabel());

    // The places the box has left: faint numbers and empty fields, so the list reads as eight slots
    // of which some are filled -- which is what it is -- rather than as rows with a gap under them.
    // The first is where the add button sits.
    for (int i = layout.count + 1; i < maxRows; ++i)
    {
        text (g, juce::String (i + 1).paddedLeft ('0', 2), cellAt (i, numberColumn).withTrimmedLeft (6.0f), mono (9.0f),
              Theme::phIndex());

        g.setColour (Theme::phRule());

        for (int c = speakerColumn; c < removeColumn; ++c)
            g.drawRect (fieldAt (i, c), 1.0f);
    }

    if (layout.count < maxRows)
        text (g, juce::String (layout.count + 1).paddedLeft ('0', 2), cellAt (layout.count, numberColumn).withTrimmedLeft (6.0f),
              mono (9.0f), Theme::phIndex());
}

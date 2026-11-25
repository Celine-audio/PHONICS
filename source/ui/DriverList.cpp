#include "DriverList.h"

#include "CabBuilder.h"
#include "Style.h"

#include "physics/Drivers.h"

#include <cmath>

using namespace Ui;

namespace
{
    constexpr float rowHeight = (float) Space::row;
    constexpr float headingHeight = (float) Space::sectionHeader;
    constexpr float cellGap = (float) Space::cell;
    constexpr float rowsTop = 2.0f * headingHeight;

    // The columns, left to right: the speaker's number, its size, its model, where it is across and
    // up the baffle, and the button that takes it out. The model is the widest thing to show.
    enum Column { numberColumn, sizeColumn, modelColumn, xColumn, yColumn, removeColumn, columnCount };

    constexpr std::array<float, columnCount> widths { 22.0f, 54.0f, 150.0f, 86.0f, 86.0f, 22.0f };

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
            case sizeColumn:   return "SIZE";
            case modelColumn:  return "MODEL";
            case xColumn:      return "X CM";
            case yColumn:      return "Y CM";
            default:           return {};
        }
    }

    juce::String modelName (int size, int speaker, int speaker10)
    {
        return juce::String (Physics::driverForSize (size, speaker, speaker10).name).toUpperCase();
    }
}

//==============================================================================
struct DriverList::Row
{
    Row (DriverList& o, int i) : owner (o), index (i)
    {
        size.onClick = [this] { owner.select (index); owner.showSizeMenu (index); };
        model.onClick = [this] { owner.select (index); owner.showModelMenu (index); };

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

        remove.setGlyph (juce::String::fromUTF8 ("\xc3\x97"));
        remove.setTooltip ("Take this speaker out");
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

    Ui::Chooser size { "Speaker size" }, model { "Speaker model" };
    Ui::NumberBox x, y;
    Ui::Toggle remove { "Remove speaker" };
};

//==============================================================================
DriverList::DriverList()
{
    for (int i = 0; i < maxRows; ++i)
    {
        rows[(size_t) i] = std::make_unique<Row> (*this, i);
        auto& r = *rows[(size_t) i];

        for (auto* c : std::initializer_list<juce::Component*> { &r.size, &r.model, &r.x, &r.y, &r.remove })
            addChildComponent (c);
    }

    add.setTooltip ("Put a speaker of the last row's size in the first free place on the baffle");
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

        for (auto* c : std::initializer_list<juce::Component*> { &r.size, &r.model, &r.x, &r.y, &r.remove })
            c->setVisible (shown);

        if (! shown)
            continue;

        const auto& d = layout.drivers[(size_t) i];
        r.size.setText (Physics::sizeNames[(size_t) d.size]);
        r.model.setText (modelName (d.size, speaker, speaker10));

        // A size with one model has nothing to choose: it is shown, dimmed, rather than offered.
        r.model.setDimmed (Physics::modelsForSize (d.size) <= 1);

        r.x.setValue (d.x * 100.0f);
        r.y.setValue (d.y * 100.0f);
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

void DriverList::showSizeMenu (int cone)
{
    juce::PopupMenu menu;
    const auto& d = layout.drivers[(size_t) cone];

    for (int s = 0; s < Physics::numSizes; ++s)
    {
        auto next = layout;
        next.drivers[(size_t) cone].size = s;
        const auto fits = CabBuilder::fits (next, s, d.x, d.y, cone);

        // A size that would not fit where the speaker is cannot be chosen there.
        juce::PopupMenu::Item item (Physics::sizeNames[(size_t) s]);
        item.setTicked (s == d.size);
        item.setEnabled (fits);
        item.setAction ([this, next] { edit (next); });
        menu.addItem (item);
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rows[(size_t) cone]->size));
}

void DriverList::showModelMenu (int cone)
{
    juce::PopupMenu menu;
    const auto size = layout.drivers[(size_t) cone].size;

    if (Physics::modelsForSize (size) > 1)
    {
        menu.addSectionHeader (juce::String (Physics::sizeNames[(size_t) size]) + " SPEAKERS");

        const auto current = size == Physics::size10 ? speaker10 : speaker;

        for (int s = 0; s < Physics::modelsForSize (size); ++s)
        {
            const auto& model = Physics::driverForSize (size, s, s);
            juce::PopupMenu::Item item (juce::String (model.name).toUpperCase());
            item.shortcutKeyDescription = juce::String (model.inspiredBy).toUpperCase();
            item.setTicked (s == current);
            item.setAction ([this, size, s] { if (onSpeaker) onSpeaker (size, s); });
            menu.addItem (item);
        }
    }
    else
    {
        const auto& model = Physics::driverForSize (size, speaker, speaker10);
        menu.addSectionHeader (juce::String (Physics::sizeNames[(size_t) size]) + " SPEAKERS");

        juce::PopupMenu::Item item (juce::String (model.name).toUpperCase());
        item.shortcutKeyDescription = juce::String (model.inspiredBy).toUpperCase();
        item.setTicked (true);
        item.setEnabled (false);
        menu.addItem (item);
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rows[(size_t) cone]->model));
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

    auto next = layout;
    next.drivers[(size_t) next.count] = { size, spot.x, spot.y };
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
        r.size.setBounds (fieldAt (i, sizeColumn).toNearestInt());
        r.model.setBounds (fieldAt (i, modelColumn).toNearestInt());
        r.x.setBounds (fieldAt (i, xColumn).toNearestInt());
        r.y.setBounds (fieldAt (i, yColumn).toNearestInt());
        r.remove.setBounds (fieldAt (i, removeColumn).toNearestInt());
    }

    // The add button sits under the last speaker, in the number and size columns' width and the model's.
    const auto under = juce::jlimit (0, maxRows - 1, layout.count);
    const auto left = leftOf (sizeColumn);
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

    const auto header = spaced (bold (7.5f), 1.0f);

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

        for (int c = sizeColumn; c < removeColumn; ++c)
            g.drawRect (fieldAt (i, c), 1.0f);
    }

    if (layout.count < maxRows)
        text (g, juce::String (layout.count + 1).paddedLeft ('0', 2), cellAt (layout.count, numberColumn).withTrimmedLeft (6.0f),
              mono (9.0f), Theme::phIndex());
}

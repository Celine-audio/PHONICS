#include "PortList.h"

#include "Style.h"

#include <cmath>

using namespace Ui;

namespace
{
    constexpr float rowHeight = (float) Space::row;
    constexpr float headingHeight = (float) Space::sectionHeader;
    constexpr float cellGap = (float) Space::cell;
    constexpr float rowsTop = 2.0f * headingHeight;

    // The columns, left to right: the port's number, its shape, its width (a round port's bore),
    // a slot's height, its length, where its mouth is across and up its panel, which panel, and the
    // button that takes it out. The first field, SHAPE, starts where the driver sheet's SPEAKER does.
    enum Column { numberColumn, shapeColumn, widthColumn, heightColumn, lengthColumn, xColumn, yColumn, sideColumn,
                  removeColumn, columnCount };

    // SHAPE as wide as "ROUND" and its arrow at the page's type size; the numbers as wide as "-30.0".
    constexpr std::array<float, columnCount> widths { 22.0f, 76.0f, 44.0f, 44.0f, 46.0f, 46.0f, 46.0f, 62.0f, 22.0f };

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

    juce::Rectangle<float> fieldAt (int row, int column)
    {
        return cellAt (row, column).reduced (0.0f, cellGap * 0.5f);
    }

    juce::String headerFor (int column)
    {
        switch (column)
        {
            case numberColumn: return "#";
            case shapeColumn:  return "SHAPE";
            case widthColumn:  return "W CM";
            case heightColumn: return "H CM";
            case lengthColumn: return "L CM";
            case xColumn:      return "X CM";
            case yColumn:      return "Y CM";
            case sideColumn:   return "PANEL";
            default:           return {};
        }
    }

    juce::String shapeName (int shape) { return shape == 0 ? "ROUND" : "SLOT"; }
    juce::String sideName (bool rear) { return rear ? "BACK" : "FRONT"; }
}

static_assert ((int) (22 + 76 + 44 + 44 + 46 + 46 + 46 + 62 + 22 + 8 * 4) == CabinetColumn::width,
               "the port sheet's columns fill the cabinet's column");

//==============================================================================
struct PortList::Row
{
    Row (PortList& o, int i) : owner (o), index (i)
    {
        shape.onClick = [this] { owner.showShapeMenu (index); };
        side.onClick = [this] { owner.showSideMenu (index); };

        // A change that leaves the port where it cannot be is refused, and the field comes back to
        // the port as it is on the next refresh. A length is never refused: it moves the tuning only.
        const auto bind = [this] (Ui::NumberBox& box, float low, float high, float Physics::LayoutPort::* member, bool checked)
        {
            box.setRange (low, high, 0.5f * (low + high), 1);
            box.setJustification (juce::Justification::centred);
            box.onChange = [this, member, checked] (float cm)
            {
                auto next = owner.layout;
                auto& port = next.ports[(size_t) index];
                port.*member = cm * 0.01f;

                if (! checked || Physics::portFits (next, port, index))
                    owner.edit (next);
            };
        };

        bind (width, Physics::minPortWidthM * 100.0f, Physics::maxPortWidthM * 100.0f, &Physics::LayoutPort::widthM, true);
        bind (height, Physics::minPortHeightM * 100.0f, Physics::maxPortHeightM * 100.0f, &Physics::LayoutPort::heightM, true);
        bind (length, Physics::minPortLengthM * 100.0f, Physics::maxPortLengthM * 100.0f, &Physics::LayoutPort::lengthM, false);
        bind (x, -40.0f, 40.0f, &Physics::LayoutPort::x, true);
        bind (y, -60.0f, 60.0f, &Physics::LayoutPort::y, true);

        remove.setGlyph (juce::String::fromUTF8 ("\xc3\x97"));
        remove.setTooltip ("Take this port out");
        remove.onClick = [this]
        {
            auto next = owner.layout;

            for (int k = index; k + 1 < next.portCount; ++k)
                next.ports[(size_t) k] = next.ports[(size_t) k + 1];

            --next.portCount;
            next.ports[(size_t) next.portCount] = {};
            owner.edit (next);
        };
    }

    std::array<juce::Component*, 8> all() { return { &shape, &width, &height, &length, &x, &y, &side, &remove }; }

    PortList& owner;
    const int index;

    Ui::Chooser shape { "Port shape" }, side { "Port panel" };
    Ui::NumberBox width, height, length, x, y;
    Ui::Toggle remove { "Remove port" };
};

//==============================================================================
PortList::PortList()
{
    for (int i = 0; i < maxRows; ++i)
    {
        rows[(size_t) i] = std::make_unique<Row> (*this, i);

        for (auto* c : rows[(size_t) i]->all())
            addChildComponent (c);
    }

    add.setTooltip ("Put a port in the first free place, tuned to the speaker's resonance or matching the last port");
    add.onClick = [this] { addPort(); };
    add.setWantsKeyboardFocus (false);
    add.setMouseClickGrabsKeyboardFocus (false);
    addAndMakeVisible (add);

    setTitle ("Ports");
    setSize (designWidth, designHeight);
}

PortList::~PortList() = default;

void PortList::setState (const Physics::CabinetLayout& next, float speakerFs, bool backOpen)
{
    const auto changed = next != layout || ! juce::exactlyEqual (speakerFs, fs) || backOpen != inactive;

    layout = next;
    fs = speakerFs;
    inactive = backOpen;

    for (int i = 0; i < maxRows; ++i)
    {
        auto& r = *rows[(size_t) i];
        const auto shown = i < layout.portCount;

        for (auto* c : r.all())
            c->setVisible (shown);

        if (! shown)
            continue;

        const auto& port = layout.ports[(size_t) i];
        r.shape.setText (shapeName (port.shape));
        r.side.setText (sideName (port.rear));
        r.width.setValue (port.widthM * 100.0f);
        r.height.setValue (port.heightM * 100.0f);
        r.length.setValue (port.lengthM * 100.0f);
        r.x.setValue (port.x * 100.0f);
        r.y.setValue (port.y * 100.0f);

        // A round port has a bore and no height: the cell says so rather than offering a field.
        r.height.setVisible (port.shape != 0);

        // Greyed and still, with the back off: shown, so the ports are there when it goes back on.
        r.shape.setDimmed (inactive);
        r.side.setDimmed (inactive);
        r.remove.setDimmed (inactive);

        for (auto* box : { &r.width, &r.height, &r.length, &r.x, &r.y })
            box->setDimmed (inactive);

        for (auto* c : r.all())
            c->setInterceptsMouseClicks (! inactive, ! inactive);
    }

    Physics::LayoutPort probe;
    probe.widthM = defaultDiameterM;
    add.setEnabled (! inactive && layout.portCount < maxRows && freeSpot (layout, probe));

    resized();

    if (changed)
        repaint();
}

void PortList::edit (const Physics::CabinetLayout& next)
{
    if (onLayout)
        onLayout (next);
}

void PortList::showShapeMenu (int index)
{
    juce::PopupMenu menu;
    const auto& current = layout.ports[(size_t) index];

    for (int s = 0; s < 2; ++s)
    {
        auto next = layout;
        auto& port = next.ports[(size_t) index];

        // A slot keeps the round port's area, as a slot twice as wide as it is tall, so the tuning
        // barely moves when the shape is changed.
        if (s != current.shape)
        {
            const auto area = current.areaM2();
            port.shape = s;

            if (s == 1)
            {
                port.heightM = juce::jlimit (Physics::minPortHeightM, Physics::maxPortHeightM, std::sqrt (area * 0.5f));
                port.widthM = juce::jlimit (Physics::minPortWidthM, Physics::maxPortWidthM, area / port.heightM);
            }
            else
            {
                port.widthM = juce::jlimit (Physics::minPortWidthM, Physics::maxPortWidthM,
                                            std::sqrt (4.0f * area / juce::MathConstants<float>::pi));
            }
        }

        juce::PopupMenu::Item item (shapeName (s));
        item.setTicked (s == current.shape);
        item.setEnabled (s == current.shape || Physics::portFits (next, port, index));
        item.setAction ([this, next] { edit (next); });
        menu.addItem (item);
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rows[(size_t) index]->shape));
}

void PortList::showSideMenu (int index)
{
    juce::PopupMenu menu;
    const auto& current = layout.ports[(size_t) index];

    for (const auto rear : { false, true })
    {
        auto next = layout;
        next.ports[(size_t) index].rear = rear;

        juce::PopupMenu::Item item (sideName (rear));
        item.setTicked (rear == current.rear);
        item.setEnabled (rear == current.rear || Physics::portFits (next, next.ports[(size_t) index], index));
        item.setAction ([this, next] { edit (next); });
        menu.addItem (item);
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rows[(size_t) index]->side));
}

bool PortList::freeSpot (const Physics::CabinetLayout& layout, Physics::LayoutPort& port)
{
    // The front first, then the back; on each, row by row from the bottom left, a centimetre at a
    // time -- where a port usually goes, under the speakers.
    for (const auto rear : { false, true })
    {
        port.rear = rear;
        const auto halfW = 0.5f * layout.widthM - port.halfWidth() - 0.02f;
        const auto halfH = 0.5f * layout.heightM - port.halfHeight() - 0.02f;

        for (auto y = -halfH; y <= halfH; y += 0.01f)
            for (auto x = -halfW; x <= halfW; x += 0.01f)
            {
                port.x = std::round (x * 100.0f) / 100.0f;
                port.y = std::round (y * 100.0f) / 100.0f;

                if (Physics::portFits (layout, port, -1))
                    return true;
            }
    }

    return false;
}

void PortList::addPort()
{
    if (layout.portCount >= maxRows)
        return;

    // Another port like the last one; or, for the first, a tube as long as it takes to tune the box
    // to the speaker's own resonance -- the alignment a vented box is usually built round. Four
    // inches across, unless a tube that size cannot get there: a high tuning in a big box takes a
    // wider bore, because even a hole in the panel tunes it too low. Widened a centimetre at a time
    // until it can, to the widest a round port is made; past that it lands as high as it will go.
    Physics::LayoutPort port;

    if (layout.portCount > 0)
    {
        port = layout.ports[(size_t) layout.portCount - 1];
    }
    else
    {
        const auto target = juce::jlimit (30.0f, 120.0f, fs);
        port.widthM = defaultDiameterM;

        while (port.widthM < maxRoundDiameterM
               && Physics::portLengthFor (target, 1, port.widthM, layout.boxLitres) < Physics::minPortLengthM)
            port.widthM += 0.01f;

        port.lengthM = juce::jlimit (Physics::minPortLengthM, Physics::maxPortLengthM,
                                     Physics::portLengthFor (target, 1, port.widthM, layout.boxLitres));
    }

    if (! freeSpot (layout, port))
        return;

    auto next = layout;
    next.ports[(size_t) next.portCount++] = port;
    edit (next);
}

//==============================================================================
void PortList::resized()
{
    for (int i = 0; i < maxRows; ++i)
    {
        auto& r = *rows[(size_t) i];
        r.shape.setBounds (fieldAt (i, shapeColumn).toNearestInt());
        r.width.setBounds (fieldAt (i, widthColumn).toNearestInt());
        r.height.setBounds (fieldAt (i, heightColumn).toNearestInt());
        r.length.setBounds (fieldAt (i, lengthColumn).toNearestInt());
        r.x.setBounds (fieldAt (i, xColumn).toNearestInt());
        r.y.setBounds (fieldAt (i, yColumn).toNearestInt());
        r.side.setBounds (fieldAt (i, sideColumn).toNearestInt());
        r.remove.setBounds (fieldAt (i, removeColumn).toNearestInt());
    }

    // The add button sits in the first free slot, across the shape, size and length columns.
    const auto under = juce::jlimit (0, maxRows - 1, layout.portCount);
    const auto left = leftOf (shapeColumn);
    add.setBounds (juce::Rectangle<float> (left, rowsTop + (float) under * rowHeight, leftOf (xColumn) - cellGap - left, rowHeight)
                       .reduced (0.0f, cellGap * 0.5f).toNearestInt());
    add.setVisible (layout.portCount < maxRows);
}

void PortList::paint (juce::Graphics& g)
{
    const auto width = (float) getWidth();

    Sheet::drawHeading (g, { 0.0f, 0.0f, width, headingHeight }, "PORTS");

    // What the ports make of the box: sealed, tuned, or -- with the back off -- nothing.
    text (g, inactive ? juce::String ("INCOMPATIBLE WITH OPEN BACK")
                      : layout.portCount > 0 && layout.tuningHz > 0.0f
                            ? "TUNED " + juce::String (layout.tuningHz, 1) + " HZ"
                            : juce::String ("SEALED"),
          juce::Rectangle<float> (0.0f, 0.0f, width, headingHeight - 1.0f), mono (9.0f), Theme::phDim(),
          juce::Justification::centredRight);

    const auto header = spaced (medium (7.5f), 1.0f);

    for (int c = 0; c < columnCount; ++c)
        text (g, headerFor (c), { leftOf (c), headingHeight, widths[(size_t) c], headingHeight }, header, Theme::phLabel(),
              c == numberColumn ? juce::Justification::centredLeft : juce::Justification::centred);

    const auto dash = juce::String::fromUTF8 ("\xe2\x80\x94");

    for (int i = 0; i < layout.portCount; ++i)
    {
        text (g, "P" + juce::String (i + 1), cellAt (i, numberColumn).withTrimmedLeft (6.0f), mono (9.0f),
              inactive ? Theme::phIndex() : Theme::phLabel());

        if (layout.ports[(size_t) i].shape == 0)
            text (g, dash, cellAt (i, heightColumn), mono (9.0f), Theme::phIndex(), juce::Justification::centred);
    }

    // The slots left: faint numbers and empty fields, as in the driver list. The first is where the
    // add button sits.
    for (int i = layout.portCount; i < maxRows; ++i)
    {
        text (g, "P" + juce::String (i + 1), cellAt (i, numberColumn).withTrimmedLeft (6.0f), mono (9.0f), Theme::phIndex());

        if (i == layout.portCount)
            continue;

        g.setColour (Theme::phRule());

        for (int c = shapeColumn; c < removeColumn; ++c)
            g.drawRect (fieldAt (i, c), 1.0f);
    }
}

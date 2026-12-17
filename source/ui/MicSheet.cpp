#include "MicSheet.h"

#include "Parameters.h"
#include "Lean.h"

#include "physics/Physics.h"

#include <cmath>

using namespace Ui;

namespace
{
    const juce::String degree = juce::String::fromUTF8 ("\xc2\xb0");

    const juce::String oStroke = juce::String::fromUTF8 ("\xc3\x98");

    // The sheet's grid, in the design's pixels, from the page's spacing. Each microphone is a row
    // of cells; the headers and the rows share the same column edges, so a column reads straight
    // down. A field is its cell less half the grid gap on each side, so two neighbours are a gap apart.
    constexpr float inner = (float) Space::inner;
    constexpr float gutter = (float) Space::gutter;
    constexpr float cellGap = (float) Space::cell;
    constexpr float rowHeight = (float) Space::row;
    constexpr float headingHeight = (float) Space::sectionHeader;
    constexpr int rowCount = PhysicalCabinet::Settings::maxMics;

    // Down the sheet: the group headings, a gutter, the column names, then one row per microphone.
    // The gutter sets the column names off from the headings' rules, as the title does in ROOM,
    // so the rows start at the same height in both inspectors.
    constexpr float groupTop = inner;
    constexpr float columnTop = groupTop + headingHeight + gutter;
    constexpr float rowsTop = columnTop + headingHeight;
    constexpr float rowsBottom = rowsTop + (float) rowCount * rowHeight;

    // The pattern's glyph, and the space between it and the abbreviation beside it.
    constexpr float patternGlyph = 14.0f;
    constexpr float patternGap = 4.0f;

    enum Column { onColumn, modelColumn, gainColumn, panColumn, phaseColumn, sideColumn, xColumn, yColumn, distanceColumn, angleColumn,
                  elevationColumn, patternColumn, proxColumn, capsuleColumn, columnCount };

    enum Group { signalGroup, positionGroup, infoGroup, groupCount };

    enum class Kind { toggle, chooser, number, info };

    Group groupOf (int column)
    {
        if (column <= phaseColumn)     return signalGroup;
        if (column <= elevationColumn) return positionGroup;
        return infoGroup;
    }

    Kind kindOf (int column)
    {
        switch (column)
        {
            case onColumn:
            case phaseColumn:
            case sideColumn:        return Kind::toggle;
            case modelColumn:       return Kind::chooser;
            case patternColumn:
            case proxColumn:
            case capsuleColumn:     return Kind::info;
            default:                return Kind::number;
        }
    }

    juce::String headerFor (int column)
    {
        switch (column)
        {
            case onColumn:        return "ON";
            case modelColumn:     return "MODEL";
            case gainColumn:      return "GAIN";
            case panColumn:       return "PAN";
            case phaseColumn:     return oStroke;
            case sideColumn:      return "SIDE";
            case xColumn:         return "X";
            case yColumn:         return "Y";
            case distanceColumn:  return "DIST";
            case angleColumn:     return "ANG H";
            case elevationColumn: return "ANG V";
            case patternColumn:   return "PATTERN";
            case proxColumn:      return "PROX";
            default:              return "INSPIRED BY";
        }
    }

    /** The sample that stands for a number column's widest value: the number boxes show one decimal
        and the angle none, and these are the longest of the values each can take. */
    juce::String sampleFor (int column)
    {
        switch (column)
        {
            case gainColumn:     return "-30.0";
            case panColumn:      return "L100";
            case xColumn:        return "-40.0";
            case yColumn:        return "-60.0";
            case distanceColumn: return "32.0";
            default:             return "-60";
        }
    }

    // The fonts each cell is drawn in, so the widths are measured in the faces they are shown in.
    juce::Font headerFont()   { return spaced (medium (7.5f), 1.0f); }
    juce::Font toggleFont()   { return medium (9.0f); }
    juce::Font chooserFont()  { return medium (8.5f); }
    juce::Font numberFont()   { return mono (9.5f); }
    juce::Font infoFont()     { return mono (8.5f); }

    float widthOf (const juce::Font& font, const juce::String& s)
    {
        return juce::GlyphArrangement::getStringWidth (font, s);
    }

    /** A proximity lift as the info cell shows it: signed, to one decimal. */
    juce::String proxText (float db)
    {
        return (db >= 0.0f ? "+" : "") + juce::String (db, 1);
    }

    /** The pattern names the info cell can show. */
    constexpr std::array<const char*, 4> patternWords { "OMNI", "CARD", "HYPER", "FIG 8" };

    /** The widest text a column can show, in its own face, for every microphone the model has. A field
        keeps its text inside its own inset, and a chooser keeps its own room for the chevron, so each
        adds that to the text it holds: the column is as wide as the widest thing it has to say. */
    float contentWidth (int column)
    {
        const auto header = widthOf (headerFont(), headerFor (column));

        switch (column)
        {
            case onColumn:
            case phaseColumn:
            case sideColumn:
            {
                // A switch is narrow: its glyph and the name above it, and no more.
                const auto glyph = column == onColumn ? widthOf (toggleFont(), "OFF")
                                 : (column == sideColumn ? widthOf (toggleFont(), "BCK")
                                                         : widthOf (toggleFont(), oStroke));
                return juce::jmax (header + 8.0f, glyph + 12.0f, 26.0f);
            }

            case modelColumn:
            {
                auto widest = 0.0f;

                for (int i = 0; i < Physics::numMics; ++i)
                    widest = juce::jmax (widest, widthOf (chooserFont(), Mics::shortName (i)));

                // The chooser's text is inset six and the chevron takes eighteen at the right.
                return juce::jmax (header + 8.0f, widest + 32.0f);
            }

            case gainColumn:
            case panColumn:
            case xColumn:
            case yColumn:
            case distanceColumn:
            case angleColumn:
            case elevationColumn:
                return juce::jmax (header + 6.0f, widthOf (numberFont(), sampleFor (column)) + 12.0f);

            case patternColumn:
            {
                auto widest = 0.0f;

                for (const auto* word : patternWords)
                    widest = juce::jmax (widest, widthOf (infoFont(), word));

                return juce::jmax (header + 8.0f, patternGlyph + patternGap + widest + 8.0f);
            }

            case proxColumn:
            {
                // The lift is greatest at the nearest the capsule can stand, so that is the widest it reads.
                auto widest = 0.0f;

                for (int i = 0; i < Physics::numMics; ++i)
                    widest = juce::jmax (widest, widthOf (infoFont(), proxText (Mics::proximityDb (Physics::mics[(size_t) i], 0.03f))));

                return juce::jmax (header + 8.0f, widest + 8.0f);
            }

            default:
            {
                // The capsule the model was drawn from.
                auto widest = 0.0f;

                for (int i = 0; i < Physics::numMics; ++i)
                    widest = juce::jmax (widest, widthOf (infoFont(), juce::String (Physics::mics[(size_t) i].inspiredBy).toUpperCase()));

                return juce::jmax (header + 8.0f, widest + 8.0f);
            }
        }
    }

    /** Where every column sits across the sheet: a label column for the microphone's name, then the
        three groups in order, with the page's gutter between each pair of blocks. The columns take
        what their content needs, and the width that is left over is shared out among the columns that
        hold text or a number, so the toggles stay narrow and the sheet still fills the left half. */
    struct Geometry
    {
        float labelLeft = inner;
        float labelWidth = 0.0f;
        float right = 0.0f;
        std::array<float, columnCount> left {}, width {};
        std::array<float, groupCount> groupLeft {}, groupWidth {};
    };

    Geometry computeGeometry()
    {
        Geometry g;

        auto labelText = 0.0f;

        for (int i = 0; i < rowCount; ++i)
            labelText = juce::jmax (labelText, widthOf (spaced (medium (7.5f), 1.0f), "MIC " + juce::String (i + 1)));

        g.labelWidth = labelText + 2.0f * cellGap;

        // Four blocks side by side, so three gutters between them.
        const auto available = (float) MicSheet::designWidth - 2.0f * inner - g.labelWidth - 3.0f * gutter;

        auto content = 0.0f;
        auto sharers = 0;

        std::array<float, columnCount> natural {};

        for (int c = 0; c < columnCount; ++c)
        {
            natural[(size_t) c] = contentWidth (c);
            content += natural[(size_t) c];

            if (kindOf (c) != Kind::toggle)
                ++sharers;
        }

        const auto share = sharers > 0 ? juce::jmax (0.0f, available - content) / (float) sharers : 0.0f;

        auto x = g.labelLeft + g.labelWidth + gutter;

        for (int group = 0; group < groupCount; ++group)
        {
            g.groupLeft[(size_t) group] = x;

            for (int c = 0; c < columnCount; ++c)
            {
                if (groupOf (c) != (Group) group)
                    continue;

                g.left[(size_t) c] = x;
                g.width[(size_t) c] = natural[(size_t) c] + (kindOf (c) == Kind::toggle ? 0.0f : share);
                x += g.width[(size_t) c];
            }

            g.groupWidth[(size_t) group] = x - g.groupLeft[(size_t) group];
            x += gutter;
        }

        g.right = x - gutter;
        return g;
    }

    const Geometry& geometry()
    {
        // Measured once: the fonts and the microphones' names are constants, so the grid never changes.
        static const auto grid = computeGeometry();
        return grid;
    }

    float rowTop (int row)
    {
        return rowsTop + (float) row * rowHeight;
    }

    juce::Rectangle<float> cellAt (int row, int column)
    {
        const auto& g = geometry();
        return { g.left[(size_t) column], rowTop (row), g.width[(size_t) column], rowHeight };
    }

    juce::Rectangle<float> fieldAt (int row, int column)
    {
        return cellAt (row, column).reduced (cellGap * 0.5f);
    }

    /** The outline of a capsule's polar response, drawn small. It is the curve the model uses, so the
        glyph and the word beside it name the same pattern. */
    void drawPatternGlyph (juce::Graphics& g, juce::Rectangle<float> glyph, float polar, juce::Colour ink)
    {
        const auto centre = glyph.getCentre();
        // Half a pixel in from the box, so the stroke is not cut off at its edge.
        const auto radius = 0.5f * glyph.getWidth() - 0.5f;

        juce::Path curve;

        for (int k = 0; k <= 90; ++k)
        {
            const auto angle = juce::MathConstants<float>::twoPi * (float) k / 90.0f;
            const auto r = std::abs ((1.0f - polar) + polar * std::cos (angle)) * radius;
            const juce::Point<float> at (centre.x + r * std::sin (angle), centre.y - r * std::cos (angle));

            if (k == 0) curve.startNewSubPath (at);
            else        curve.lineTo (at);
        }

        curve.closeSubPath();
        g.setColour (ink);
        g.strokePath (curve, juce::PathStrokeType (1.0f));
    }

    /** The glyph and the pattern's name, each in a column of its own: every row's glyph at one
        place and every row's name left-aligned at another, so the four read down as two straight
        columns rather than as four centred pairs of different widths. */
    void drawPattern (juce::Graphics& g, juce::Rectangle<float> cell, float polar, juce::Colour ink)
    {
        const auto left = cell.getX() + 6.0f;

        drawPatternGlyph (g, { left, cell.getCentreY() - patternGlyph * 0.5f, patternGlyph, patternGlyph }, polar, ink);
        text (g, Mics::patternName (polar), cell.withLeft (left + patternGlyph + patternGap), infoFont(), ink);
    }
    /** A stereo pan cell formatted as L100..C..R100, matching `Ui::NumberBox`'s drag, reset,
        right-click typing and bilateral fill behaviour, with a locked state for Dual Mono. */
    class PanBox : public juce::Component,
                   public juce::SettableTooltipClient
    {
    public:
        PanBox()
        {
            setWantsKeyboardFocus (false);
            setMouseClickGrabsKeyboardFocus (false);
            setRepaintsOnMouseActivity (true);
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        }

        ~PanBox() override
        {
            endTyping (false);
            endDrag();
        }

        void setValue (float next)
        {
            if (dragging)
                return;

            const auto clamped = juce::jlimit (-1.0f, 1.0f, next);

            if (! juce::exactlyEqual (clamped, current))
            {
                current = clamped;
                repaint();
            }
        }

        void setDimmed (bool shouldBeDimmed)
        {
            if (dimmed != shouldBeDimmed)
            {
                dimmed = shouldBeDimmed;
                repaint();
            }
        }

        void setLocked (bool shouldBeLocked)
        {
            if (locked != shouldBeLocked)
            {
                locked = shouldBeLocked;

                if (locked)
                {
                    endTyping (false);
                    endDrag();
                }

                setMouseCursor (locked ? juce::MouseCursor::NormalCursor : juce::MouseCursor::UpDownResizeCursor);
                repaint();
            }
        }

        std::function<void (float)> onChange;
        std::function<void (bool begin)> onGesture;

        static juce::String formatPan (float v)
        {
            const auto amount = juce::roundToInt (std::abs (v) * 100.0f);

            if (amount == 0)
                return "C";

            return (v < 0.0f ? "L" : "R") + juce::String (amount);
        }

        static float parsePan (const juce::String& t)
        {
            const auto trimmed = t.trim();

            if (trimmed.equalsIgnoreCase ("C"))
                return 0.0f;

            const auto amount = trimmed.retainCharacters ("0123456789.").getFloatValue() * 0.01f;
            const auto signedValue = (trimmed.containsIgnoreCase ("L") || trimmed.startsWithChar ('-')) ? -amount : amount;
            return juce::jlimit (-1.0f, 1.0f, std::round (signedValue * 100.0f) * 0.01f);
        }

        void paint (juce::Graphics& g) override
        {
            const auto area = getLocalBounds().toFloat();
            const auto muted = dimmed || locked;

            drawField (g, area, ! locked && isMouseOver(), dragging, muted);

            // Bilateral fill from centre towards left or right.
            const auto innerArea = area.reduced (1.0f);
            const auto mid = innerArea.getCentreX();
            const auto edge = mid + current * (innerArea.getWidth() * 0.5f);

            if (std::abs (edge - mid) >= 0.5f)
            {
                const auto lo = juce::jmin (mid, edge);
                const auto hi = juce::jmax (mid, edge);
                g.setColour (Theme::phFill().withMultipliedAlpha (muted ? 0.35f : 1.0f));
                g.fillRect (juce::Rectangle<float> (lo, innerArea.getY(), hi - lo, innerArea.getHeight()));
            }

            if (typing == nullptr)
            {
                const auto ink = locked ? Theme::phFaint() : (dimmed ? Theme::phDim() : Theme::phInk());
                text (g, formatPan (current), area, mono (9.5f), ink, juce::Justification::centred);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (locked)
                return;

            if (e.mods.isPopupMenu())
            {
                beginTyping();
                return;
            }

            if (e.mods.isAltDown())
            {
                commitSingle (0.0f);
                return;
            }

            dragging = true;
            lastY = e.position.y;

            if (onGesture)
                onGesture (true);

            repaint();
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragging || locked)
                return;

            const auto dy = lastY - e.position.y;
            lastY = e.position.y;

            const auto sensitivity = e.mods.isShiftDown() ? 0.002f : 0.01f;
            const auto next = juce::jlimit (-1.0f, 1.0f, current + dy * sensitivity);
            const auto snapped = std::round (next * 100.0f) * 0.01f;

            if (! juce::exactlyEqual (snapped, current))
            {
                current = snapped;

                if (onChange)
                    onChange (current);

                repaint();
            }
        }

        void mouseUp (const juce::MouseEvent&) override { endDrag(); }

        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            if (! locked)
                commitSingle (0.0f);
        }

        void visibilityChanged() override
        {
            if (! isVisible())
            {
                endTyping (false);
                endDrag();
            }
        }

        void enablementChanged() override
        {
            if (! isEnabled())
            {
                endTyping (false);
                endDrag();
            }
        }

        void resized() override
        {
            if (typing != nullptr)
                typing->setBounds (getLocalBounds().reduced (1));
        }

    private:
        void commitSingle (float v)
        {
            if (onGesture)
                onGesture (true);

            current = v;

            if (onChange)
                onChange (current);

            if (onGesture)
                onGesture (false);

            repaint();
        }

        void endDrag()
        {
            if (! dragging)
                return;

            dragging = false;

            if (onGesture)
                onGesture (false);

            repaint();
        }

        void beginTyping()
        {
            if (typing != nullptr)
                return;

            typing = std::make_unique<juce::TextEditor>();
            typing->setFont (mono (9.5f));
            typing->setJustification (juce::Justification::centred);
            typing->setColour (juce::TextEditor::backgroundColourId, Theme::phWell());
            typing->setColour (juce::TextEditor::textColourId, Theme::phInk());
            typing->setColour (juce::TextEditor::outlineColourId, Theme::accent());
            typing->setColour (juce::TextEditor::focusedOutlineColourId, Theme::accent());
            typing->setText (formatPan (current), false);
            typing->selectAll();
            typing->onReturnKey = [this] { endTyping (true); };
            typing->onEscapeKey = [this] { endTyping (false); };
            typing->onFocusLost = [this] { endTyping (true); };
            addAndMakeVisible (*typing);
            typing->setBounds (getLocalBounds().reduced (1));
            typing->grabKeyboardFocus();
            clickAway = std::make_unique<ClickAway> (*this, [this] { endTyping (true); });
            repaint();
        }

        void endTyping (bool commit)
        {
            if (typing == nullptr)
                return;

            const auto entered = typing->getText();
            clickAway.reset();
            typing.reset();

            if (commit)
                commitSingle (parsePan (entered));
            else
                repaint();
        }

        std::unique_ptr<juce::TextEditor> typing;
        std::unique_ptr<ClickAway> clickAway;
        float current = 0.0f, lastY = 0.0f;
        bool dragging = false, dimmed = false, locked = false;
    };
}

//==============================================================================
struct MicSheet::Row
{
    Row (MicSheet& o, int i);

    MicSheet& owner;
    const int index;

    Ui::Toggle on { "Microphone on" };
    Ui::Chooser model { "Microphone model" };
    Ui::NumberBox gain, x, y, distance, angle, elevation;
    PanBox pan;
    Ui::Toggle invert { "Polarity" };
    Ui::Toggle side { "Microphone side" };
};

MicSheet::Row::Row (MicSheet& o, int i)
    : owner (o), index (i)
{
    const auto n = juce::String (i + 1);

    on.setTooltip ("Toggle microphone " + n);
    on.setGlyph ("OFF");
    on.onClick = [this]
    {
        owner.select (index);
        const auto next = ! on.getToggleState();
        on.setToggleState (next, juce::dontSendNotification);
        owner.value (ParamID::mic[(size_t) index].enabled, next ? 1.0f : 0.0f);
    };

    model.setTooltip ("Select microphone model");
    model.onClick = [this]
    {
        owner.select (index);
        owner.showModelMenu (index);
    };

    // Each number is one of the microphone's parameters, found through its ID table, so the
    // same drag and gesture code serves every row.
    const auto bind = [this] (Ui::NumberBox& box, const char* ParamID::MicIDs::* field, float low, float high,
                              float fallback, int decimals)
    {
        box.setRange (low, high, fallback, decimals);

        box.onGesture = [this, field] (bool begin)
        {
            if (begin)
                owner.select (index);

            owner.gesture (ParamID::mic[(size_t) index].*field, begin);
        };

        box.onChange = [this, field] (float v)
        {
            owner.value (ParamID::mic[(size_t) index].*field, v);
        };
    };

    bind (gain, &ParamID::MicIDs::level, -30.0f, 6.0f, 0.0f, 1);
    bind (x, &ParamID::MicIDs::offsetX, -40.0f, 40.0f, 0.0f, 1);
    bind (y, &ParamID::MicIDs::offsetY, -60.0f, 60.0f, 0.0f, 1);
    bind (distance, &ParamID::MicIDs::distance, 3.0f, 32.0f, 7.0f, 1);
    bind (angle, &ParamID::MicIDs::angle, -60.0f, 60.0f, 0.0f, 0);
    bind (elevation, &ParamID::MicIDs::angleV, -60.0f, 60.0f, 0.0f, 0);

    for (auto* box : { &gain, &x, &y, &distance, &angle, &elevation })
        box->setJustification (juce::Justification::centred);

    pan.setName ("Microphone pan");
    pan.setTooltip ("Pan microphone left or right");
    pan.onGesture = [this] (bool begin)
    {
        if (begin)
            owner.select (index);

        owner.gesture (ParamID::mic[(size_t) index].pan, begin);
    };
    pan.onChange = [this] (float v)
    {
        owner.value (ParamID::mic[(size_t) index].pan, v);
    };

    invert.setGlyph (oStroke);
    invert.setTooltip ("Invert microphone polarity");
    invert.onClick = [this]
    {
        owner.select (index);
        const auto next = ! invert.getToggleState();
        invert.setToggleState (next, juce::dontSendNotification);
        owner.value (ParamID::mic[(size_t) index].invert, next ? 1.0f : 0.0f);
    };

    side.setGlyph ("FRT");
    side.setTooltip ("Place microphone in front of or behind the cabinet");
    side.onClick = [this]
    {
        owner.select (index);
        const auto next = ! side.getToggleState();
        side.setToggleState (next, juce::dontSendNotification);
        side.setGlyph (next ? "BCK" : "FRT");
        owner.value (ParamID::mic[(size_t) index].rear, next ? 1.0f : 0.0f);
    };
}

//==============================================================================
MicSheet::MicSheet()
{
    for (int i = 0; i < rowCount; ++i)
    {
        rows_[(size_t) i] = std::make_unique<Row> (*this, i);
        auto& r = *rows_[(size_t) i];

        // Every microphone has its switch, the first included.
        addAndMakeVisible (r.on);
        addAndMakeVisible (r.model);
        addAndMakeVisible (r.gain);
        addAndMakeVisible (r.pan);
        addAndMakeVisible (r.invert);
        addAndMakeVisible (r.side);
        addAndMakeVisible (r.x);
        addAndMakeVisible (r.y);
        addAndMakeVisible (r.distance);
        addAndMakeVisible (r.angle);
        addAndMakeVisible (r.elevation);
    }

    setTitle ("Microphones");
    setSize (designWidth, designHeight);
}

MicSheet::~MicSheet() = default;

void MicSheet::setState (const PhysicalCabinet::Settings& next, int selectedSlot, bool panLocked)
{
    const auto nextSelected = juce::jlimit (0, rowCount - 1, selectedSlot);
    const auto changed = ! (next == settings) || nextSelected != selected || panLocked != panLocked_;

    settings = next;
    selected = nextSelected;
    panLocked_ = panLocked;

    for (int i = 0; i < rowCount; ++i)
    {
        const auto& mic = settings.mics[(size_t) i];
        auto& r = *rows_[(size_t) i];
        const auto on = mic.enabled;

        r.on.setToggleState (on, juce::dontSendNotification);
        r.on.setGlyph (on ? "ON" : "OFF");

        r.model.setText (Mics::shortName (mic.model));
        r.model.setDimmed (! on);

        r.gain.setValue (mic.levelDb);
        r.pan.setValue (mic.pan);
        r.pan.setDimmed (! on);
        r.pan.setLocked (panLocked_);
        r.pan.setTooltip (panLocked_ ? "Panning is disabled in Dual Mono / mono mode"
                                     : "Pan microphone left or right");
        r.x.setValue (mic.offsetXCm);
        r.y.setValue (mic.offsetYCm);
        r.distance.setValue (mic.distanceCm);
        r.angle.setValue (mic.angleDegrees);
        r.elevation.setValue (mic.elevationDegrees);

        for (auto* box : { &r.gain, &r.x, &r.y, &r.distance, &r.angle, &r.elevation })
            box->setDimmed (! on);

        r.invert.setToggleState (mic.invert, juce::dontSendNotification);
        r.invert.setDimmed (! on);

        r.side.setToggleState (mic.rear, juce::dontSendNotification);
        r.side.setGlyph (mic.rear ? "BCK" : "FRT");
        r.side.setDimmed (! on);
    }

    if (changed)
        repaint();
}

void MicSheet::value (const char* parameterID, float v)
{
    if (onParameter)
        onParameter (parameterID, v);
}

void MicSheet::gesture (const char* parameterID, bool begin)
{
    if (onGesture)
        onGesture (parameterID, begin);
}

void MicSheet::select (int slot)
{
    if (onSelected)
        onSelected (slot);
}

void MicSheet::showModelMenu (int slot)
{
    juce::PopupMenu menu;
    const auto& families = Mics::families();

    for (size_t f = 0; f < families.size(); ++f)
    {
        menu.addSectionHeader (Mics::familyHeadings()[f]);

        for (const auto micIndex : families[f])
        {
            juce::PopupMenu::Item item (Mics::menuLabel (micIndex));
            item.shortcutKeyDescription = Mics::inspiredByLabel (micIndex);
            item.setTicked (micIndex == settings.mics[(size_t) slot].model);
            item.setAction ([this, slot, micIndex] { value (ParamID::mic[(size_t) slot].model, (float) micIndex); });
            menu.addItem (item);
        }
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rows_[(size_t) slot]->model));
}

//==============================================================================
void MicSheet::resized()
{
    for (int i = 0; i < rowCount; ++i)
    {
        auto& r = *rows_[(size_t) i];

        r.on.setBounds (fieldAt (i, onColumn).toNearestInt());
        r.model.setBounds (fieldAt (i, modelColumn).toNearestInt());
        r.gain.setBounds (fieldAt (i, gainColumn).toNearestInt());
        r.pan.setBounds (fieldAt (i, panColumn).toNearestInt());
        r.invert.setBounds (fieldAt (i, phaseColumn).toNearestInt());
        r.side.setBounds (fieldAt (i, sideColumn).toNearestInt());
        r.x.setBounds (fieldAt (i, xColumn).toNearestInt());
        r.y.setBounds (fieldAt (i, yColumn).toNearestInt());
        r.distance.setBounds (fieldAt (i, distanceColumn).toNearestInt());
        r.angle.setBounds (fieldAt (i, angleColumn).toNearestInt());
        r.elevation.setBounds (fieldAt (i, elevationColumn).toNearestInt());
    }
}

void MicSheet::mouseDown (const juce::MouseEvent& e)
{
    // A click on a row's label, a gutter or a TECHNICAL figure selects that microphone. The controls take
    // their own clicks, and a click on a heading selects nothing: the headings name the columns, not a
    // microphone.
    const auto& g = geometry();

    if (e.position.y < rowsTop || e.position.y >= rowsBottom)
        return;

    if (e.position.x < g.labelLeft || e.position.x > g.right)
        return;

    select (juce::jlimit (0, rowCount - 1, (int) ((e.position.y - rowsTop) / rowHeight)));
}

void MicSheet::paint (juce::Graphics& g)
{
    const auto& grid = geometry();

    // No ground of its own: the page paints the inspector's ground, which stays put while the two
    // inspectors fade in and out over it (see PhysicsPanel::updateSidePanels).

    // The group headings. Each spans its columns, and its rule runs under them at the width of the
    // fields, so the rule starts and stops where the first and last field do.
    const std::array<const char*, groupCount> headings { "SIGNAL", "POSITION", "TECHNICAL" };

    for (int group = 0; group < groupCount; ++group)
        Sheet::drawHeading (g, { grid.groupLeft[(size_t) group] + cellGap * 0.5f, groupTop,
                                 grid.groupWidth[(size_t) group] - cellGap, headingHeight },
                            headings[(size_t) group]);

    // The column names, each centred over its column.
    // The labels stand clear of the selection's bar, so the bar marks the row and touches no word.
    constexpr auto labelInset = 8.0f;

    text (g, "MIC", { grid.labelLeft + labelInset, columnTop, grid.labelWidth - labelInset, headingHeight },
          headerFont(), Theme::phLabel());

    for (int c = 0; c < columnCount; ++c)
        text (g, headerFor (c), { grid.left[(size_t) c], columnTop, grid.width[(size_t) c], headingHeight },
              headerFont(), Theme::phLabel(), juce::Justification::centred);

    // The selected microphone's row: a band a step lighter than the ground behind its cells, and a
    // short accent bar at its left edge. Nothing is drawn over a cell or a word, so the selection
    // never sits on top of what it selects.
    {
        const juce::Rectangle<float> row (grid.labelLeft, rowTop (selected), grid.right - grid.labelLeft, rowHeight);
        g.setColour (Theme::phTile());
        g.fillRect (row);
        g.setColour (Theme::accent());
        g.fillRect (row.withWidth (2.0f).reduced (0.0f, 3.0f));
    }

    // The row labels: the microphone's name, in the label column. A disabled microphone's name is
    // faint, as its cells are dimmed, and the selected one is the ink.
    for (int i = 0; i < rowCount; ++i)
    {
        const auto isSelected = i == selected;
        const auto enabled = settings.mics[(size_t) i].enabled;
        const auto ink = isSelected ? Theme::phInk() : (enabled ? Theme::phLabel() : Theme::phFaint());

        text (g, "MIC " + juce::String (i + 1),
              { grid.labelLeft + labelInset, rowTop (i), grid.labelWidth - labelInset, rowHeight },
              headerFont(), ink);
    }

    // The TECHNICAL cells: read-only, so they are text with no field round them, in the faint mono.
    for (int i = 0; i < rowCount; ++i)
    {
        const auto& mic = settings.mics[(size_t) i];
        const auto& spec = Physics::mics[(size_t) juce::jlimit (0, Physics::numMics - 1, mic.model)];
        const auto ink = mic.enabled ? Theme::phDim() : Theme::phFaint();

        drawPattern (g, cellAt (i, patternColumn), spec.polar, ink);

        text (g, proxText (Mics::proximityDb (spec, mic.distanceCm * 0.01f)), cellAt (i, proxColumn), infoFont(), ink,
              juce::Justification::centred);
        text (g, juce::String (spec.inspiredBy).toUpperCase(), cellAt (i, capsuleColumn), infoFont(), ink,
              juce::Justification::centred);
    }
}

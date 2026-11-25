#include "CabBuilder.h"

using namespace Ui;

namespace
{
    const juce::String dot = juce::String::fromUTF8 ("\xc2\xb7");
    const juce::String times = juce::String::fromUTF8 ("\xc3\x97");

    float radiusOf (int size) { return Physics::sizeDiametersM[(size_t) juce::jlimit (0, Physics::numSizes - 1, size)] * 0.5f; }

    /** A speaker's cut-out is a few millimetres wider than the cone; two may not share one. */
    constexpr float clearanceM = 0.004f;

    /** How far past the baffle a speaker has to be dragged to come out. */
    constexpr float removeMarginPx = 18.0f;

    juce::String centimetres (float m) { return juce::String (juce::roundToInt (m * 100.0f)); }
}

//==============================================================================
CabBuilder::CabBuilder()
{
    setTitle ("Cab builder");
    setSize (designWidth, designHeight);
}

void CabBuilder::setLayout (const Physics::CabinetLayout& newLayout, const Description& newDescription)
{
    // A drag in progress owns the picture; what arrives meanwhile is its own edits coming
    // back, and the end of the drag picks the latest up.
    const auto changed = newLayout != layout || newDescription.material != description.material
                      || newDescription.sealed != description.sealed || newDescription.openBack != description.openBack;

    layout = newLayout;
    description = newDescription;

    if (highlighted >= layout.count)
        setHighlight (-1);

    if (changed)
        repaint();
}

void CabBuilder::setPaletteSize (int size)
{
    if (size != paletteSize)
    {
        paletteSize = size;
        repaint();
    }
}

bool CabBuilder::fits (const Physics::CabinetLayout& layout, int size, float x, float y, int except)
{
    const auto r = radiusOf (size);

    if (std::abs (x) + r > layout.widthM * 0.5f + 1.0e-4f || std::abs (y) + r > layout.heightM * 0.5f + 1.0e-4f)
        return false;

    for (int i = 0; i < layout.count; ++i)
    {
        if (i == except)
            continue;

        const auto& other = layout.drivers[(size_t) i];

        if (std::hypot (x - other.x, y - other.y) < r + radiusOf (other.size) + clearanceM - 1.0e-4f)
            return false;
    }

    return true;
}

//==============================================================================
juce::Rectangle<float> CabBuilder::paletteTile (int size) const
{
    return { 12.0f, 40.0f + 60.0f * (float) size, 50.0f, 54.0f };
}

float CabBuilder::pixelsPerMetre() const
{
    if (frozenScale > 0.0f)
        return frozenScale;

    const auto area = baffleArea();
    return juce::jmin (area.getWidth() / juce::jmax (0.1f, layout.widthM), area.getHeight() / juce::jmax (0.1f, layout.heightM));
}

juce::Rectangle<float> CabBuilder::baffleOnScreen() const
{
    const auto scale = pixelsPerMetre();
    const auto area = baffleArea();
    return juce::Rectangle<float> (layout.widthM * scale, layout.heightM * scale).withCentre (area.getCentre());
}

juce::Point<float> CabBuilder::toScreen (float xM, float yM) const
{
    const auto centre = baffleArea().getCentre();
    const auto scale = pixelsPerMetre();
    return { centre.x + xM * scale, centre.y - yM * scale };
}

juce::Point<float> CabBuilder::toMetres (juce::Point<float> p) const
{
    const auto centre = baffleArea().getCentre();
    const auto scale = pixelsPerMetre();
    return { (p.x - centre.x) / scale, (centre.y - p.y) / scale };
}

juce::Rectangle<float> CabBuilder::handle (int index) const
{
    const auto b = baffleOnScreen();
    const juce::Point<float> points[] = { b.getTopLeft(), { b.getCentreX(), b.getY() }, b.getTopRight(),
                                          { b.getRight(), b.getCentreY() }, b.getBottomRight(),
                                          { b.getCentreX(), b.getBottom() }, b.getBottomLeft(),
                                          { b.getX(), b.getCentreY() } };
    return juce::Rectangle<float> (7.0f, 7.0f).withCentre (points[index]);
}

int CabBuilder::handleAt (juce::Point<float> p) const
{
    for (int i = 0; i < 8; ++i)
        if (handle (i).expanded (4.0f).contains (p))
            return i;

    return -1;
}

int CabBuilder::coneAt (juce::Point<float> p) const
{
    const auto m = toMetres (p);

    for (int i = layout.count; --i >= 0;)
    {
        const auto& d = layout.drivers[(size_t) i];

        if (std::hypot (m.x - d.x, m.y - d.y) <= radiusOf (d.size))
            return i;
    }

    return -1;
}

juce::Point<float> CabBuilder::snapped (juce::Point<float> m, int except)
{
    guideX = guideY = false;

    if (! juce::ModifierKeys::currentModifiers.isShiftDown())
        return m;

    // Within a centimetre and a half of a line, onto it: another cone's column or row,
    // or the baffle's own centre lines.
    constexpr float reach = 0.015f;
    auto bestX = reach, bestY = reach;

    const auto consider = [&] (float x, float y)
    {
        if (std::abs (m.x - x) < bestX) { bestX = std::abs (m.x - x); guideX = true; guideXAt = x; }
        if (std::abs (m.y - y) < bestY) { bestY = std::abs (m.y - y); guideY = true; guideYAt = y; }
    };

    consider (0.0f, 0.0f);

    for (int i = 0; i < layout.count; ++i)
        if (i != except)
            consider (layout.drivers[(size_t) i].x, layout.drivers[(size_t) i].y);

    if (guideX) m.x = guideXAt;
    if (guideY) m.y = guideYAt;

    // A position is also snapped to the centimetre, so a snapped layout reads cleanly.
    if (! guideX) m.x = std::round (m.x * 100.0f) / 100.0f;
    if (! guideY) m.y = std::round (m.y * 100.0f) / 100.0f;

    return m;
}

void CabBuilder::emit (const Physics::CabinetLayout& next)
{
    if (onLayoutChanged)
        onLayoutChanged (next);
}

void CabBuilder::setHighlight (int cone)
{
    if (cone != highlighted)
    {
        highlighted = cone;

        if (onHighlightChanged)
            onHighlightChanged();

        repaint();
    }
}

//==============================================================================
void CabBuilder::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto ink = Theme::phInk();

    g.setColour (Theme::phWell());
    g.fillRoundedRectangle (bounds, 2.0f);

    // The dot grid, every 16 px.
    g.setColour (ink.withAlpha (0.12f));

    for (float y = 8.0f; y < bounds.getHeight(); y += 16.0f)
        for (float x = 8.0f; x < bounds.getWidth(); x += 16.0f)
            g.fillEllipse (x - 0.8f, y - 0.8f, 1.6f, 1.6f);

    const auto title = spaced (bold (9.0f), 1.2f);
    text (g, "BUILDER", { 12.0f, 13.0f, 120.0f, 12.0f }, title, Theme::phLabel());
    text (g, "DRAG ONTO THE BAFFLE " + dot + " SHIFT SNAPS", { 140.0f, 13.0f, 288.0f, 12.0f }, title,
          Theme::phIndex(), juce::Justification::centredRight);

    // The palette.
    for (int s = 0; s < Physics::numSizes; ++s)
    {
        const auto tile = paletteTile (s);
        const auto chosen = s == paletteSize;

        g.setColour (juce::Colour (0xff1a1a1a).interpolatedWith (Theme::phTile(), 0.5f));
        g.fillRoundedRectangle (tile, 2.0f);
        g.setColour (chosen ? Theme::accent() : Theme::phControl());
        g.drawRoundedRectangle (tile.reduced (0.5f), 2.0f, chosen ? 1.5f : 1.0f);

        const auto r = 8.5f + 2.0f * (float) s + (s == Physics::size15 ? 1.0f : 0.0f);
        g.setColour (chosen ? Theme::accent() : ink.withAlpha (0.6f));
        g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre ({ tile.getCentreX(), tile.getY() + 22.0f }),
                       chosen ? 1.5f : 1.2f);

        text (g, Physics::sizeNames[(size_t) s], { tile.getX() + 5.0f, tile.getBottom() - 13.0f, 40.0f, 10.0f },
              mono (8.5f), chosen ? Theme::accent() : Theme::phLabel());
    }

    // The baffle, its dimension lines and handles.
    const auto baffle = baffleOnScreen();

    {
        g.setColour (ink.withAlpha (0.35f));
        const auto top = baffle.getY() - 10.0f, left = baffle.getX() - 14.0f;
        g.drawLine (baffle.getX(), top, baffle.getRight(), top, 1.0f);
        g.drawLine (baffle.getX(), top - 4.0f, baffle.getX(), top + 4.0f, 1.0f);
        g.drawLine (baffle.getRight(), top - 4.0f, baffle.getRight(), top + 4.0f, 1.0f);
        g.drawLine (left, baffle.getY(), left, baffle.getBottom(), 1.0f);
        g.drawLine (left - 4.0f, baffle.getY(), left + 4.0f, baffle.getY(), 1.0f);
        g.drawLine (left - 4.0f, baffle.getBottom(), left + 4.0f, baffle.getBottom(), 1.0f);

        text (g, "W " + centimetres (layout.widthM) + " CM",
              juce::Rectangle<float> (120.0f, 10.0f).withCentre ({ baffle.getCentreX(), top - 7.0f }),
              mono (8.5f), Theme::phDim(), juce::Justification::centred);

        juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, left - 6.0f, baffle.getCentreY()));
        text (g, "H " + centimetres (layout.heightM) + " CM",
              juce::Rectangle<float> (120.0f, 10.0f).withCentre ({ left - 6.0f, baffle.getCentreY() }),
              mono (8.5f), Theme::phDim(), juce::Justification::centred);
    }

    g.setColour (ink.withAlpha (0.85f));
    g.drawRect (baffle, 2.0f);

    // The cones.
    const auto scale = pixelsPerMetre();

    for (int i = 0; i < layout.count; ++i)
    {
        if (drag == Drag::cone && i == dragCone)
            continue;

        const auto& d = layout.drivers[(size_t) i];
        const auto c = toScreen (d.x, d.y);
        const auto r = radiusOf (d.size) * scale;
        const auto marked = i == highlighted;

        g.setColour (marked ? Theme::accent() : ink.withAlpha (0.4f));
        g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), marked ? 1.5f : 1.2f);
        g.setColour (ink.withAlpha (0.12f));
        g.fillEllipse (juce::Rectangle<float> (r * 0.54f, r * 0.54f).withCentre (c));

        text (g, juce::String (i + 1).paddedLeft ('0', 2), { c.x - r * 0.98f, c.y - r * 0.98f, 24.0f, 12.0f },
              mono (9.0f), marked ? Theme::accent() : Theme::phLabel());
    }

    // A speaker in the hand: dashed, in the accent; dimmed where it cannot go, and grey,
    // marked REMOVE, where letting go takes it out.
    if (drag == Drag::cone || (drag == Drag::palette && dragShown))
    {
        const auto c = toScreen (dragAt.x, dragAt.y);
        const auto r = radiusOf (dragSize) * scale;
        const auto circle = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c);
        const auto colour = dragOff ? Theme::phLabel() : Theme::accent();
        const auto alpha = dragLegal || dragOff ? 1.0f : 0.4f;

        if (guideX || guideY)
        {
            juce::Path guides, dashed;

            if (guideX) { guides.startNewSubPath (toScreen (guideXAt, layout.heightM * 0.5f)); guides.lineTo (toScreen (guideXAt, -layout.heightM * 0.5f)); }
            if (guideY) { guides.startNewSubPath (toScreen (-layout.widthM * 0.5f, guideYAt)); guides.lineTo (toScreen (layout.widthM * 0.5f, guideYAt)); }

            const float dashes[] = { 3.0f, 3.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, guides, dashes, 2);
            g.setColour (Theme::accent().withAlpha (0.5f));
            g.fillPath (dashed);

            text (g, "SNAP", { c.x + 5.0f, c.y + r + 2.0f, 50.0f, 12.0f }, mono (9.0f), Theme::accent());
        }

        g.setColour (colour.withAlpha (0.08f * alpha));
        g.fillEllipse (circle);

        juce::Path ring, dashed;
        ring.addEllipse (circle);
        const float dashes[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.5f).createDashedStroke (dashed, ring, dashes, 2);
        g.setColour (colour.withAlpha (alpha));
        g.fillPath (dashed);

        g.drawLine (c.x - 5.0f, c.y, c.x + 5.0f, c.y, 1.5f);
        g.drawLine (c.x, c.y - 5.0f, c.x, c.y + 5.0f, 1.5f);

        const auto label = dragOff ? juce::String ("REMOVE")
                                   : juce::String (drag == Drag::cone ? dragCone + 1 : layout.count + 1).paddedLeft ('0', 2);
        text (g, label, { c.x - r * 0.98f, c.y - r * 0.98f, 60.0f, 12.0f }, mono (9.0f), colour.withAlpha (alpha));
    }

    g.setColour (Theme::phWell());

    for (int i = 0; i < 8; ++i)
    {
        g.setColour (Theme::phWell());
        g.fillRect (handle (i));
        g.setColour (ink);
        g.drawRect (handle (i), 1.2f);
    }

    // What the box is, in two lines.
    {
        juce::String counts;

        for (int s = Physics::numSizes; --s >= 0;)
            if (const auto n = layout.conesOfSize (s); n > 0)
                counts << (counts.isEmpty() ? "" : " + ") << n << " " << times << " " << Physics::sizeNames[(size_t) s];

        if (counts.isEmpty())
            counts = "NO SPEAKERS";

        const auto line1 = counts + "  " + dot + "  " + centimetres (layout.widthM) + dot + centimetres (layout.heightM)
                         + dot + centimetres (layout.depthM) + " CM";
        const auto line2 = "18 MM " + description.material.toUpperCase() + " " + dot + " "
                         + (description.sealed ? "SEALED" : "PORTED") + " " + dot + " "
                         + (description.openBack ? "OPEN BACK" : "CLOSED BACK");

        // Centred under the baffle's column, and anchored to the foot of the builder rather than to a
        // height of its own: the builder is as tall as the right half, and the caption moves with it.
        const auto captionTop = (float) (getHeight() - Ui::Space::outer - captionBand);

        text (g, line1, { baffleColumnLeft, captionTop, baffleColumnWidth, (float) captionLineHeight }, mono (9.0f), ink,
              juce::Justification::centred);
        text (g, line2, { baffleColumnLeft, captionTop + (float) (captionLineHeight + Ui::Space::cell), baffleColumnWidth,
                          (float) captionLineHeight }, mono (9.0f), Theme::phLabel(), juce::Justification::centred);
    }
}

//==============================================================================
void CabBuilder::mouseMove (const juce::MouseEvent& e)
{
    const auto h = handleAt (e.position);

    if (h >= 0)
        setMouseCursor (h % 4 == 1 ? juce::MouseCursor::UpDownResizeCursor
                        : h % 4 == 3 ? juce::MouseCursor::LeftRightResizeCursor
                        : (h == 0 || h == 4) ? juce::MouseCursor::TopLeftCornerResizeCursor
                                             : juce::MouseCursor::TopRightCornerResizeCursor);
    else if (coneAt (e.position) >= 0)
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else
    {
        auto overPalette = false;

        for (int s = 0; s < Physics::numSizes; ++s)
            overPalette = overPalette || paletteTile (s).contains (e.position);

        setMouseCursor (overPalette ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
}

void CabBuilder::mouseExit (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void CabBuilder::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    dragOff = false;
    dragShown = false;
    guideX = guideY = false;

    if (const auto cone = coneAt (e.position); cone >= 0)
    {
        setHighlight (cone);

        if (e.mods.isPopupMenu())
        {
            showConeMenu (cone);
            return;
        }

        const auto& d = layout.drivers[(size_t) cone];
        drag = Drag::cone;
        dragCone = cone;
        dragSize = d.size;
        dragAt = { d.x, d.y };
        grabOffset = juce::Point<float> (d.x, d.y) - toMetres (e.position);
        dragLegal = true;

        if (onPaletteChosen)
            onPaletteChosen (d.size);

        repaint();
        return;
    }

    if (const auto h = handleAt (e.position); h >= 0)
    {
        drag = Drag::handle;
        dragHandle = h;
        frozenScale = pixelsPerMetre();
        return;
    }

    for (int s = 0; s < Physics::numSizes; ++s)
        if (paletteTile (s).contains (e.position))
        {
            setPaletteSize (s);

            if (onPaletteChosen)
                onPaletteChosen (s);

            drag = Drag::palette;
            dragSize = s;
            dragCone = -1;
            dragAt = {};
            dragLegal = false;
            grabOffset = {};
            return;
        }

    setHighlight (-1);
}

void CabBuilder::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::handle)
    {
        auto next = layout;
        const auto centre = baffleArea().getCentre();
        const auto scale = pixelsPerMetre();
        const auto horizontal = dragHandle != 1 && dragHandle != 5;
        const auto vertical = dragHandle != 3 && dragHandle != 7;

        if (horizontal)
            next.widthM = juce::jlimit (Physics::minWidthM, Physics::maxWidthM,
                                        std::round (2.0f * std::abs (e.position.x - centre.x) / scale * 100.0f) / 100.0f);

        if (vertical)
            next.heightM = juce::jlimit (Physics::minHeightM, Physics::maxHeightM,
                                         std::round (2.0f * std::abs (e.position.y - centre.y) / scale * 100.0f) / 100.0f);

        // Never smaller than the speakers already on it.
        for (int i = 0; i < next.count; ++i)
        {
            const auto& d = next.drivers[(size_t) i];
            const auto r = radiusOf (d.size);
            next.widthM = juce::jmax (next.widthM, std::ceil ((std::abs (d.x) + r) * 200.0f) / 100.0f);
            next.heightM = juce::jmax (next.heightM, std::ceil ((std::abs (d.y) + r) * 200.0f) / 100.0f);
        }

        next.boxLitres = Physics::internalLitres (next.widthM, next.heightM, next.depthM);

        if (next != layout)
        {
            layout = next;
            emit (next);
            repaint();
        }

        return;
    }

    if (drag != Drag::cone && drag != Drag::palette)
        return;

    const auto baffle = baffleOnScreen();
    dragOff = drag == Drag::cone && ! baffle.expanded (removeMarginPx).contains (e.position);

    const auto wanted = snapped (toMetres (e.position) + grabOffset, dragCone);
    const auto onBaffle = baffle.contains (e.position);

    if (dragOff)
        dragAt = toMetres (e.position) + grabOffset;
    else if (drag == Drag::palette)
    {
        dragAt = wanted;
        dragShown = baffle.expanded (removeMarginPx).contains (e.position);
        dragLegal = onBaffle && layout.count < Physics::maxLayoutDrivers && fits (layout, dragSize, wanted.x, wanted.y, -1);
    }
    else if (fits (layout, dragSize, wanted.x, wanted.y, dragCone))
    {
        // A legal move is shown at once; an illegal one leaves the speaker where it last
        // was legal, so the hand can slide it along another cone's edge.
        dragAt = wanted;
        dragLegal = true;
    }

    repaint();
}

void CabBuilder::mouseUp (const juce::MouseEvent&)
{
    const auto was = drag;
    drag = Drag::none;
    guideX = guideY = false;

    if (was == Drag::handle)
    {
        frozenScale = 0.0f;
        repaint();
        return;
    }

    if (was == Drag::palette && dragLegal)
    {
        auto next = layout;
        next.drivers[(size_t) next.count++] = { dragSize, dragAt.x, dragAt.y };
        setHighlight (next.count - 1);
        emit (next);
    }
    else if (was == Drag::cone)
    {
        auto next = layout;

        if (dragOff)
        {
            for (int i = dragCone; i < next.count - 1; ++i)
                next.drivers[(size_t) i] = next.drivers[(size_t) i + 1];

            next.drivers[(size_t) --next.count] = {};
            setHighlight (-1);
        }
        else
        {
            next.drivers[(size_t) dragCone].x = dragAt.x;
            next.drivers[(size_t) dragCone].y = dragAt.y;
        }

        if (next != layout)
            emit (next);
    }

    dragOff = false;
    dragLegal = false;
    repaint();
}

void CabBuilder::showConeMenu (int cone)
{
    juce::PopupMenu menu;
    const auto current = layout.drivers[(size_t) cone];

    for (int s = 0; s < Physics::numSizes; ++s)
    {
        juce::PopupMenu::Item item (juce::String (Physics::sizeNames[(size_t) s]) + " speaker");
        item.setTicked (s == current.size);
        item.setEnabled (s == current.size || fits (layout, s, current.x, current.y, cone));
        item.setAction ([this, cone, s]
        {
            auto next = layout;
            next.drivers[(size_t) cone].size = s;
            emit (next);
        });
        menu.addItem (item);
    }

    menu.addSeparator();

    juce::PopupMenu::Item remove ("Remove");
    remove.setAction ([this, cone]
    {
        auto next = layout;

        for (int i = cone; i < next.count - 1; ++i)
            next.drivers[(size_t) i] = next.drivers[(size_t) i + 1];

        next.drivers[(size_t) --next.count] = {};
        setHighlight (-1);
        emit (next);
    });
    menu.addItem (remove);

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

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
                      || newDescription.sealed != description.sealed || newDescription.openBack != description.openBack
                      || ! juce::exactlyEqual (newDescription.panelM, description.panelM);

    layout = newLayout;
    description = newDescription;

    if (highlighted >= layout.count)
        setHighlight (-1);

    if (changed)
        repaint();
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

    return Physics::clearOfPorts (layout, size, x, y);
}

//==============================================================================
namespace
{
    /** The scale the two views are drawn at, side by side or one over the other, in an area. */
    float besideScale (const Physics::CabinetLayout& layout, juce::Rectangle<float> area, float gap)
    {
        return juce::jmin ((area.getWidth() - gap) / juce::jmax (0.1f, layout.widthM + layout.depthM),
                           area.getHeight() / juce::jmax (0.1f, layout.heightM));
    }

    float stackedScale (const Physics::CabinetLayout& layout, juce::Rectangle<float> area, float gap)
    {
        return juce::jmin (area.getWidth() / juce::jmax (0.1f, juce::jmax (layout.widthM, layout.depthM)),
                           (area.getHeight() - gap) / juce::jmax (0.1f, 2.0f * layout.heightM));
    }
}

bool CabBuilder::stackedViews() const
{
    if (frozenScale > 0.0f)
        return frozenStacked;

    const auto area = baffleArea();
    return stackedScale (layout, area, stackGap) > besideScale (layout, area, sideGap);
}

float CabBuilder::pixelsPerMetre() const
{
    if (frozenScale > 0.0f)
        return frozenScale;

    // The front and the side at one scale: the width and the depth share the column across, or the
    // two heights share it down.
    const auto area = baffleArea();
    return stackedViews() ? stackedScale (layout, area, stackGap) : besideScale (layout, area, sideGap);
}

juce::Point<float> CabBuilder::frontCentre() const
{
    if (frozenScale > 0.0f)
        return frozenCentre;

    const auto area = baffleArea();
    const auto scale = pixelsPerMetre();

    if (stackedViews())
    {
        const auto pair = 2.0f * layout.heightM * scale + stackGap;
        const auto top = area.getY() + 0.5f * (area.getHeight() - pair);
        return { area.getCentreX(), top + 0.5f * layout.heightM * scale };
    }

    const auto pair = (layout.widthM + layout.depthM) * scale + sideGap;
    const auto left = area.getX() + 0.5f * (area.getWidth() - pair);
    return { left + 0.5f * layout.widthM * scale, area.getCentreY() };
}

juce::Rectangle<float> CabBuilder::baffleOnScreen() const
{
    const auto scale = pixelsPerMetre();
    return juce::Rectangle<float> (layout.widthM * scale, layout.heightM * scale).withCentre (frontCentre());
}

juce::Rectangle<float> CabBuilder::sideOnScreen() const
{
    const auto baffle = baffleOnScreen();
    const auto depth = layout.depthM * pixelsPerMetre();

    if (stackedViews())
        return { baffle.getCentreX() - 0.5f * depth, baffle.getBottom() + stackGap, depth, baffle.getHeight() };

    return { baffle.getRight() + sideGap, baffle.getY(), depth, baffle.getHeight() };
}

juce::Rectangle<float> CabBuilder::depthHandle() const
{
    const auto side = sideOnScreen();
    return juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ side.getRight(), side.getCentreY() });
}

juce::Point<float> CabBuilder::toScreen (float xM, float yM) const
{
    const auto centre = frontCentre();
    const auto scale = pixelsPerMetre();
    return { centre.x + xM * scale, centre.y - yM * scale };
}

juce::Point<float> CabBuilder::toMetres (juce::Point<float> p) const
{
    const auto centre = frontCentre();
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

juce::Rectangle<float> CabBuilder::portOnScreen (const Physics::LayoutPort& port) const
{
    const auto scale = pixelsPerMetre();
    return juce::Rectangle<float> (2.0f * port.halfWidth() * scale, 2.0f * port.halfHeight() * scale)
        .withCentre (toScreen (port.x, port.y));
}

int CabBuilder::portAt (juce::Point<float> p) const
{
    // Only a front port is on the baffle to be picked up; one in the back is moved in the list. With
    // the back open the ports do nothing, and are left alone as the port list leaves them.
    if (description.openBack)
        return -1;

    for (int i = layout.portCount; --i >= 0;)
        if (! layout.ports[(size_t) i].rear && portOnScreen (layout.ports[(size_t) i]).expanded (2.0f).contains (p))
            return i;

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
    g.fillRect (bounds);

    // The dot grid, every 16 px.
    g.setColour (ink.withAlpha (0.12f));

    for (float y = 8.0f; y < bounds.getHeight(); y += 16.0f)
        for (float x = 8.0f; x < bounds.getWidth(); x += 16.0f)
            g.fillEllipse (x - 0.8f, y - 0.8f, 1.6f, 1.6f);

    // The two views, each named over its own left edge, above its dimension line.
    const auto title = spaced (medium (9.0f), 1.2f);
    const auto front = baffleOnScreen(), sideView = sideOnScreen();
    text (g, "FRONT", { front.getX(), front.getY() - 36.0f, 80.0f, 12.0f }, title, Theme::phLabel());
    text (g, "SIDE", { sideView.getX(), sideView.getY() - 36.0f, 80.0f, 12.0f }, title, Theme::phLabel());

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

    // The board, as thick as it is: its inner edge, faint, inside the outline.
    {
        const auto board = description.panelM * pixelsPerMetre();
        g.setColour (ink.withAlpha (0.08f));
        g.fillRect (baffle.withHeight (board));
        g.fillRect (baffle.withTrimmedTop (baffle.getHeight() - board));
        g.fillRect (baffle.withWidth (board));
        g.fillRect (baffle.withTrimmedLeft (baffle.getWidth() - board));
        g.setColour (ink.withAlpha (0.3f));
        g.drawRect (baffle.reduced (board), 1.0f);
    }

    // A slanted front: the fold across the middle, and the angle the top half leans back by.
    if (layout.slantDegrees > 0.0f)
    {
        juce::Path fold, dashed;
        fold.startNewSubPath (baffle.getX(), baffle.getCentreY());
        fold.lineTo (baffle.getRight(), baffle.getCentreY());
        const float dashes[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, fold, dashes, 2);
        g.setColour (ink.withAlpha (0.45f));
        g.fillPath (dashed);

        text (g, "SLANT " + juce::String (juce::roundToInt (layout.slantDegrees)) + juce::String::fromUTF8 ("\xc2\xb0"),
              { baffle.getRight() - 84.0f, baffle.getCentreY() - 13.0f, 80.0f, 11.0f }, mono (8.5f), Theme::phDim(),
              juce::Justification::centredRight);
    }

    // The ports: a front one as the hole it is, a back one dashed, as though seen through the box;
    // all of them faint with the back open, where they do nothing.
    const auto portAlpha = description.openBack ? 0.4f : 1.0f;

    for (int i = 0; i < layout.portCount; ++i)
    {
        if (drag == Drag::port && i == dragPort)
            continue;

        const auto& port = layout.ports[(size_t) i];
        const auto outline = portOnScreen (port);
        juce::Path shape;

        if (port.shape == 0)
            shape.addEllipse (outline);
        else
            shape.addRectangle (outline);

        if (port.rear)
        {
            juce::Path dashed;
            const float dashes[] = { 3.0f, 3.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, shape, dashes, 2);
            g.setColour (ink.withAlpha (0.35f * portAlpha));
            g.fillPath (dashed);
        }
        else
        {
            g.setColour (ink.withAlpha (0.18f * portAlpha));
            g.fillPath (shape);
            g.setColour (ink.withAlpha (0.55f * portAlpha));
            g.strokePath (shape, juce::PathStrokeType (1.2f));
        }

        text (g, "P" + juce::String (i + 1), juce::Rectangle<float> (30.0f, 11.0f).withCentre (outline.getCentre()),
              mono (8.0f), (port.rear || description.openBack) ? Theme::phIndex() : Theme::phLabel(), juce::Justification::centred);
    }

    // A port in the hand: where it would go, dimmed where it cannot.
    if (drag == Drag::port && dragPort >= 0)
    {
        auto port = layout.ports[(size_t) dragPort];
        port.x = dragAt.x;
        port.y = dragAt.y;

        juce::Path shape;

        if (port.shape == 0)
            shape.addEllipse (portOnScreen (port));
        else
            shape.addRectangle (portOnScreen (port));

        g.setColour (Theme::accent().withAlpha (0.12f));
        g.fillPath (shape);
        g.setColour (Theme::accent());
        g.strokePath (shape, juce::PathStrokeType (1.5f));
    }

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
    if (drag == Drag::cone)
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
                                   : juce::String (dragCone + 1).paddedLeft ('0', 2);
        text (g, label, { c.x - r * 0.98f, c.y - r * 0.98f, 60.0f, 12.0f }, mono (9.0f), colour.withAlpha (alpha));
    }

    paintSide (g);

    for (int i = 0; i < 9; ++i)
    {
        const auto box = i < 8 ? handle (i) : depthHandle();
        g.setColour (Theme::phWell());
        g.fillRect (box);
        g.setColour (ink);
        g.drawRect (box, 1.2f);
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
        // The board, then what the box is: an open back is neither sealed nor ported -- it is open,
        // and its ports do nothing. Three lines rather than two: at the page's type size, the board
        // and the box together are wider than the builder.
        const auto line2 = description.material;
        const auto line3 = description.openBack ? juce::String ("OPEN BACK")
                                                : (description.sealed ? juce::String ("SEALED")
                                                                      : "PORTED " + juce::String (juce::roundToInt (layout.tuningHz)) + " HZ")
                                                      + " " + dot + " CLOSED BACK";

        // Centred under the baffle's column, and anchored to the foot of the builder rather than to a
        // height of its own: the builder is as tall as the right half, and the caption moves with it.
        const auto captionTop = (float) (getHeight() - Ui::Space::outer - captionBand);
        const juce::String lines[] { line1, line2, line3 };

        for (int i = 0; i < captionLines; ++i)
            text (g, lines[i], { baffleColumnLeft, captionTop + (float) (i * (captionLineHeight + Ui::Space::cell)), baffleColumnWidth,
                                 (float) captionLineHeight },
                  mono (9.0f), i == 0 ? ink : Theme::phLabel(), juce::Justification::centred);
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
    else if (depthHandle().expanded (4.0f).contains (e.position))
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else if (coneAt (e.position) >= 0 || portAt (e.position) >= 0)
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else
        setMouseCursor (juce::MouseCursor::NormalCursor);
}

void CabBuilder::mouseExit (const juce::MouseEvent&)
{
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void CabBuilder::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    dragOff = false;
    guideX = guideY = false;

    // A port before a cone: a port is drawn over the baffle between the cones, and is the smaller
    // thing to hit.
    if (const auto port = portAt (e.position); port >= 0)
    {
        if (e.mods.isPopupMenu())
        {
            showPortMenu (port);
            return;
        }

        const auto& p = layout.ports[(size_t) port];
        drag = Drag::port;
        dragPort = port;
        dragAt = { p.x, p.y };
        grabOffset = juce::Point<float> (p.x, p.y) - toMetres (e.position);
        dragLegal = true;
        repaint();
        return;
    }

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
        repaint();
        return;
    }

    if (const auto h = handleAt (e.position); h >= 0)
    {
        drag = Drag::handle;
        dragHandle = h;
        frozenCentre = frontCentre();
        frozenStacked = stackedViews();
        frozenScale = pixelsPerMetre();
        return;
    }

    if (depthHandle().expanded (4.0f).contains (e.position))
    {
        drag = Drag::depth;
        frozenCentre = frontCentre();
        frozenStacked = stackedViews();
        frozenScale = pixelsPerMetre();
        return;
    }

    setHighlight (-1);
}

void CabBuilder::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::handle)
    {
        auto next = layout;
        const auto centre = frontCentre();
        const auto scale = pixelsPerMetre();
        const auto horizontal = dragHandle != 1 && dragHandle != 5;
        const auto vertical = dragHandle != 3 && dragHandle != 7;

        if (horizontal)
            next.widthM = juce::jlimit (Physics::minWidthM, Physics::maxWidthM,
                                        std::round (2.0f * std::abs (e.position.x - centre.x) / scale * 100.0f) / 100.0f);

        if (vertical)
            next.heightM = juce::jlimit (Physics::minHeightM, Physics::maxHeightM,
                                         std::round (2.0f * std::abs (e.position.y - centre.y) / scale * 100.0f) / 100.0f);

        // Never smaller than the speakers and the ports already on it.
        for (int i = 0; i < next.count; ++i)
        {
            const auto& d = next.drivers[(size_t) i];
            const auto r = radiusOf (d.size);
            next.widthM = juce::jmax (next.widthM, std::ceil ((std::abs (d.x) + r) * 200.0f) / 100.0f);
            next.heightM = juce::jmax (next.heightM, std::ceil ((std::abs (d.y) + r) * 200.0f) / 100.0f);
        }

        for (int i = 0; i < next.portCount; ++i)
        {
            const auto& port = next.ports[(size_t) i];
            next.widthM = juce::jmax (next.widthM, std::ceil ((std::abs (port.x) + port.halfWidth()) * 200.0f) / 100.0f);
            next.heightM = juce::jmax (next.heightM, std::ceil ((std::abs (port.y) + port.halfHeight()) * 200.0f) / 100.0f);
        }

        next.boxLitres = Physics::internalLitres (next.widthM, next.heightM, next.depthM, next.slantDegrees);

        if (next != layout)
        {
            layout = next;
            emit (next);
            repaint();
        }

        return;
    }

    if (drag == Drag::depth)
    {
        // The back edge of the side view, to the centimetre. The ports' tubes are held to the new
        // depth by the layout's own rule when it is applied.
        auto next = layout;
        const auto side = sideOnScreen();
        next.depthM = juce::jlimit (Physics::minDepthM, Physics::maxDepthM,
                                    std::round ((e.position.x - side.getX()) / pixelsPerMetre() * 100.0f) / 100.0f);
        next.boxLitres = Physics::internalLitres (next.widthM, next.heightM, next.depthM, next.slantDegrees);

        if (next != layout)
        {
            layout = next;
            emit (next);
            repaint();
        }

        return;
    }

    if (drag == Drag::port)
    {
        auto moved = layout.ports[(size_t) dragPort];
        const auto wanted = snapped (toMetres (e.position) + grabOffset, -1);
        moved.x = wanted.x;
        moved.y = wanted.y;

        // As a speaker: a legal place is taken at once, an illegal one leaves the port where it last was.
        if (Physics::portFits (layout, moved, dragPort))
            dragAt = wanted;

        repaint();
        return;
    }

    if (drag != Drag::cone)
        return;

    const auto baffle = baffleOnScreen();
    dragOff = drag == Drag::cone && ! baffle.expanded (removeMarginPx).contains (e.position);

    const auto wanted = snapped (toMetres (e.position) + grabOffset, dragCone);

    if (dragOff)
        dragAt = toMetres (e.position) + grabOffset;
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

    if (was == Drag::handle || was == Drag::depth)
    {
        frozenScale = 0.0f;
        repaint();
        return;
    }

    if (was == Drag::port)
    {
        auto next = layout;
        next.ports[(size_t) dragPort].x = dragAt.x;
        next.ports[(size_t) dragPort].y = dragAt.y;
        dragPort = -1;

        if (next != layout)
            emit (next);
    }
    else if (was == Drag::cone)
    {
        auto next = layout;

        // A cabinet keeps at least one speaker.
        if (dragOff && next.count > 1)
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

    // A cabinet keeps at least one speaker.
    juce::PopupMenu::Item remove ("Remove");
    remove.setEnabled (layout.count > 1);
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

void CabBuilder::showPortMenu (int port)
{
    juce::PopupMenu menu;

    juce::PopupMenu::Item remove ("Remove port");
    remove.setAction ([this, port]
    {
        auto next = layout;

        for (int i = port; i < next.portCount - 1; ++i)
            next.ports[(size_t) i] = next.ports[(size_t) i + 1];

        next.ports[(size_t) --next.portCount] = {};
        emit (next);
    });
    menu.addItem (remove);

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

//==============================================================================
void CabBuilder::paintSide (juce::Graphics& g)
{
    // The box from its right-hand side, the front on the left edge beside the front view, at the
    // front view's scale and level with it: the slant's profile, the speakers' depth behind the
    // baffle, and each port's tube at its length -- what the front view cannot show.
    const auto ink = Theme::phInk();
    const auto side = sideOnScreen();
    const auto scale = pixelsPerMetre();
    const auto h = layout.heightM, d = layout.depthM, mid = 0.5f * h;
    const auto slant = juce::degreesToRadians (layout.slantDegrees);

    /** A point of the profile: `along` metres back from the front, `up` metres from the floor. */
    const auto at = [&] (float along, float up) { return juce::Point<float> (side.getX() + along * scale, side.getBottom() - up * scale); };

    // The dimension line over it, as the front view's width has.
    {
        const auto top = side.getY() - 10.0f;
        g.setColour (ink.withAlpha (0.35f));
        g.drawLine (side.getX(), top, side.getRight(), top, 1.0f);
        g.drawLine (side.getX(), top - 4.0f, side.getX(), top + 4.0f, 1.0f);
        g.drawLine (side.getRight(), top - 4.0f, side.getRight(), top + 4.0f, 1.0f);
        text (g, "D " + juce::String (juce::roundToInt (d * 100.0f)) + " CM",
              juce::Rectangle<float> (120.0f, 10.0f).withCentre ({ side.getCentreX(), top - 7.0f }), mono (8.5f), Theme::phDim(),
              juce::Justification::centred);
    }

    // The profile: the front, folded back above the middle when it is slanted, the top, and the
    // back -- dashed when it is off.
    const auto setbackTop = Physics::slantSetbackM (layout, mid);
    juce::Path outline;
    outline.startNewSubPath (at (d, 0.0f));
    outline.lineTo (at (0.0f, 0.0f));
    outline.lineTo (at (0.0f, mid));
    outline.lineTo (at (setbackTop, h));
    outline.lineTo (at (d, h));

    g.setColour (ink.withAlpha (0.85f));
    g.strokePath (outline, juce::PathStrokeType (2.0f));

    {
        juce::Path back, dashed;
        back.startNewSubPath (at (d, h));
        back.lineTo (at (d, 0.0f));

        if (description.openBack)
        {
            const float dashes[] = { 5.0f, 4.0f };
            juce::PathStrokeType (2.0f).createDashedStroke (dashed, back, dashes, 2);
            g.fillPath (dashed);
        }
        else
        {
            g.strokePath (back, juce::PathStrokeType (2.0f));
        }
    }

    // The board, as thick as it is: the inside of the profile, faint -- every panel this far in,
    // the slanted one along its slope.
    {
        const auto t = description.panelM;
        const auto foldTop = setbackTop + t * std::cos (slant);
        juce::Path inner;
        inner.startNewSubPath (at (d - t, t));
        inner.lineTo (at (t, t));
        inner.lineTo (at (t, mid));
        inner.lineTo (at (juce::jmin (d - t, foldTop), h - t));
        inner.lineTo (at (d - t, h - t));
        inner.closeSubPath();

        juce::Path walls;
        walls.addPath (outline);
        walls.lineTo (at (d, 0.0f));
        walls.closeSubPath();
        walls.addPath (inner);
        walls.setUsingNonZeroWinding (false);

        g.setColour (ink.withAlpha (0.08f));
        g.fillPath (walls);
        g.setColour (ink.withAlpha (0.3f));
        g.strokePath (inner, juce::PathStrokeType (1.0f));
    }

    // The front's directions where a point is on it: up its face, and into the box.
    const auto faceAt = [&] (float y, juce::Point<float>& upFace, juce::Point<float>& into)
    {
        const auto onSlope = layout.slantDegrees > 0.0f && y > 0.0f;
        upFace = onSlope ? juce::Point<float> (std::sin (slant), std::cos (slant)) : juce::Point<float> (0.0f, 1.0f);
        into = onSlope ? juce::Point<float> (std::cos (slant), -std::sin (slant)) : juce::Point<float> (1.0f, 0.0f);
    };

    // The speakers, in profile: the cone from its rim on the baffle to the coil, and the magnet
    // behind it, as deep as they are on a real one of that size.
    for (int i = 0; i < layout.count; ++i)
    {
        const auto& driver = layout.drivers[(size_t) i];
        const auto r = Physics::sizeDiametersM[(size_t) driver.size] * 0.5f;
        const auto z = mid + driver.y;
        juce::Point<float> u, n;
        faceAt (driver.y, u, n);

        const juce::Point<float> centre { Physics::slantSetbackM (layout, driver.y), z };
        const auto point = [&] (float inward, float upward) { return at (centre.x + n.x * inward + u.x * upward, centre.y + n.y * inward + u.y * upward); };

        juce::Path cone;
        cone.startNewSubPath (point (0.0f, r));
        cone.lineTo (point (0.42f * r, 0.18f * r));
        cone.lineTo (point (0.42f * r, -0.18f * r));
        cone.lineTo (point (0.0f, -r));

        juce::Path magnet;
        magnet.startNewSubPath (point (0.42f * r, 0.3f * r));
        magnet.lineTo (point (0.68f * r, 0.3f * r));
        magnet.lineTo (point (0.68f * r, -0.3f * r));
        magnet.lineTo (point (0.42f * r, -0.3f * r));
        magnet.closeSubPath();

        const auto marked = i == highlighted;
        g.setColour (marked ? Theme::accent() : ink.withAlpha (0.4f));
        g.strokePath (cone, juce::PathStrokeType (marked ? 1.5f : 1.2f));
        g.setColour (ink.withAlpha (0.12f));
        g.fillPath (magnet);
        g.setColour (marked ? Theme::accent() : ink.withAlpha (0.4f));
        g.strokePath (magnet, juce::PathStrokeType (1.0f));
    }

    // The ports' tubes, from their panel inwards by their length; faint with the back open, where
    // they do nothing.
    const auto portAlpha = description.openBack ? 0.4f : 1.0f;

    for (int i = 0; i < layout.portCount; ++i)
    {
        const auto& port = layout.ports[(size_t) i];
        const auto hh = port.halfHeight();
        const auto length = juce::jmin (port.lengthM, d - 0.036f);
        juce::Path tube;

        if (port.rear)
        {
            const auto z = mid + port.y;
            tube.addRectangle (juce::Rectangle<float>::leftTopRightBottom (at (d - length, 0.0f).x, at (0.0f, z + hh).y,
                                                                         at (d, 0.0f).x, at (0.0f, z - hh).y));
        }
        else
        {
            juce::Point<float> u, n;
            faceAt (port.y, u, n);
            const juce::Point<float> centre { Physics::slantSetbackM (layout, port.y), mid + port.y };
            const auto point = [&] (float inward, float upward) { return at (centre.x + n.x * inward + u.x * upward, centre.y + n.y * inward + u.y * upward); };

            tube.startNewSubPath (point (0.0f, hh));
            tube.lineTo (point (length, hh));
            tube.lineTo (point (length, -hh));
            tube.lineTo (point (0.0f, -hh));
            tube.closeSubPath();
        }

        g.setColour (ink.withAlpha (0.18f * portAlpha));
        g.fillPath (tube);
        g.setColour (ink.withAlpha (0.55f * portAlpha));
        g.strokePath (tube, juce::PathStrokeType (1.2f));
    }
}

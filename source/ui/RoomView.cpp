#include "RoomView.h"

using namespace Ui;

namespace
{
    /** The room microphone's distance, as the model places it (PhysicalCabinet::rebuildRoom). */
    float roomMicDistance (float roomSize) { return 1.2f + 1.3f * juce::jlimit (0.0f, 1.0f, roomSize); }

    /** The height the model puts the source at, metres. */
    constexpr float sourceHeight = 0.38f;

    juce::Path quad (juce::Point<float> a, juce::Point<float> b, juce::Point<float> c, juce::Point<float> d)
    {
        juce::Path p;
        p.startNewSubPath (a);
        p.lineTo (b);
        p.lineTo (c);
        p.lineTo (d);
        p.closeSubPath();
        return p;
    }

    juce::String patternName (float polar)
    {
        if (polar < 0.3f)  return "OMNI";
        if (polar < 0.58f) return "CARD";
        if (polar < 0.72f) return "HYPER";
        return "FIG 8";
    }

    juce::String metres (float m) { return juce::String (m, 1); }
}

//==============================================================================
RoomView::RoomView()
{
    placement.setOptions ({ "CORNER", "WALL", "FREE" });
    placement.setStyle (false, 10.0f);
    placement.setVertical (true);
    placement.setTitle ("Cabinet in room");
    placement.onSelect = [this] (int index)
    {
        if (onPlacementChosen)
            onPlacementChosen (index);
    };
    addAndMakeVisible (placement);

    setTitle ("Room");
    setSize (designWidth, designHeight);
}

void RoomView::resized()
{
    // The right strip, under its title: three buttons of 26 with 2 between.
    placement.setBounds (designWidth - 12 - 132, 12 + 16, 132, 3 * 26 + 2 * 2);
}

void RoomView::setState (const PhysicalCabinet::Settings& newSettings, const Physics::CabinetLayout& newLayout,
                         Figures newFigures)
{
    const auto changed = ! (newSettings == settings) || newLayout != layout
                      || newFigures.rt60 != figures.rt60 || newFigures.reflections != figures.reflections;

    settings = newSettings;
    layout = newLayout;
    figures = newFigures;
    placement.setSelected (settings.roomPlacement);

    if (changed)
        repaint();
}

//==============================================================================
RoomView::Iso RoomView::projection (const Physics::RoomSpec& room) const
{
    // Fitted to the room's own eight corners, inside the space the two strips and the
    // inset leave: a 2.4 m ceiling and a 6 m floor cannot share a scale chosen by hand.
    Iso unit;
    auto low = juce::Point<float> (1.0e9f, 1.0e9f), high = juce::Point<float> (-1.0e9f, -1.0e9f);

    for (const auto x : { 0.0f, room.width })
        for (const auto y : { 0.0f, room.depth })
            for (const auto z : { 0.0f, room.height })
            {
                const auto p = unit (x, y, z);
                low = { juce::jmin (low.x, p.x), juce::jmin (low.y, p.y) };
                high = { juce::jmax (high.x, p.x), juce::jmax (high.y, p.y) };
            }

    const juce::Rectangle<float> usable { 152.0f, 36.0f, 412.0f, 372.0f };

    Iso iso;
    iso.scale = juce::jmin (usable.getWidth() / (high.x - low.x), usable.getHeight() / (high.y - low.y));
    iso.origin = usable.getCentre() - juce::Point<float> ((low.x + high.x) * 0.5f, (low.y + high.y) * 0.5f) * iso.scale;
    return iso;
}

juce::Rectangle<float> RoomView::baffleInInset() const
{
    const auto box = insetBox();
    const auto scale = juce::jmin (box.getWidth() / layout.widthM, box.getHeight() / layout.heightM);
    return juce::Rectangle<float> (layout.widthM * scale, layout.heightM * scale).withCentre (box.getCentre());
}

juce::Point<float> RoomView::insetPoint (float xM, float yM) const
{
    const auto baffle = baffleInInset();
    const auto scale = baffle.getWidth() / layout.widthM;
    return { baffle.getCentreX() + xM * scale, baffle.getCentreY() - yM * scale };
}

juce::Point<float> RoomView::insetToMetres (juce::Point<float> p) const
{
    const auto baffle = baffleInInset();
    const auto scale = baffle.getWidth() / layout.widthM;
    return { (p.x - baffle.getCentreX()) / scale, (baffle.getCentreY() - p.y) / scale };
}

int RoomView::aimedCone() const
{
    auto best = -1;
    auto bestDistance = 1.0e9f;

    for (int i = 0; i < layout.count; ++i)
    {
        const auto& d = layout.drivers[(size_t) i];
        const auto dx = settings.offsetXCm * 0.01f - d.x, dy = settings.offsetYCm * 0.01f - d.y;
        const auto distance = dx * dx + dy * dy;

        if (distance < bestDistance)
        {
            bestDistance = distance;
            best = i;
        }
    }

    return best;
}

//==============================================================================
void RoomView::paint (juce::Graphics& g)
{
    g.setColour (Theme::phWell());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 2.0f);

    text (g, "ROOM", { 14.0f, 13.0f, 100.0f, 12.0f }, spaced (bold (9.0f), 1.2f), Theme::phLabel());

    drawRoom (g);
    drawInset (g);
    drawStrips (g);
}

void RoomView::drawRoom (juce::Graphics& g)
{
    const auto room = Physics::roomFor (settings.roomSize, settings.roomPlacement);
    const auto p = projection (room);
    const auto ink = Theme::phInk();

    // The two walls the corner leaves visible, then the floor over their feet.
    const auto leftWall = quad (p (0, 0, 0), p (0, room.depth, 0), p (0, room.depth, room.height), p (0, 0, room.height));
    const auto rightWall = quad (p (0, 0, 0), p (room.width, 0, 0), p (room.width, 0, room.height), p (0, 0, room.height));
    const auto floor = quad (p (0, 0, 0), p (room.width, 0, 0), p (room.width, room.depth, 0), p (0, room.depth, 0));

    g.setColour (ink.withAlpha (0.03f));
    g.fillPath (leftWall);
    g.setColour (ink.withAlpha (0.05f));
    g.fillPath (rightWall);
    g.setColour (ink.withAlpha (0.3f));
    g.strokePath (leftWall, juce::PathStrokeType (1.0f));
    g.strokePath (rightWall, juce::PathStrokeType (1.0f));

    g.setColour (Theme::phWell().brighter (0.05f));
    g.fillPath (floor);
    g.setColour (ink.withAlpha (0.85f));
    g.strokePath (floor, juce::PathStrokeType (1.5f));

    // A metre grid, dotted.
    {
        juce::Path grid;

        for (int i = 1; i < (int) std::ceil (room.width); ++i)
        {
            grid.startNewSubPath (p ((float) i, 0, 0));
            grid.lineTo (p ((float) i, room.depth, 0));
        }

        for (int j = 1; j < (int) std::ceil (room.depth); ++j)
        {
            grid.startNewSubPath (p (0, (float) j, 0));
            grid.lineTo (p (room.width, (float) j, 0));
        }

        juce::Path dotted;
        const float dashes[] = { 1.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dotted, grid, dashes, 2);
        g.setColour (ink.withAlpha (0.12f));
        g.fillPath (dotted);
    }

    // The room's three measurements, at the middle of the edges they measure.
    {
        const auto font = mono (9.0f);
        const auto label = [&] (juce::Point<float> at, const juce::String& s, juce::Justification j)
        {
            text (g, s, juce::Rectangle<float> (80.0f, 12.0f).withCentre (at), font, Theme::phDim(), j);
        };

        label (p (room.width * 0.5f, room.depth, 0).translated (12.0f, 14.0f), metres (room.width) + " M", juce::Justification::centred);
        label (p (0, room.depth * 0.5f, 0).translated (-14.0f, 14.0f), metres (room.depth) + " M", juce::Justification::centred);
        label (p (0, 0, room.height * 0.5f).translated (44.0f, 0.0f), metres (room.height) + " M", juce::Justification::centredLeft);
    }

    // The cabinet: against the walls the placement names, as the model places it.
    const auto halfWidth = layout.widthM * 0.5f;
    const auto x0 = juce::jlimit (0.06f, juce::jmax (0.07f, room.width - layout.widthM - 0.06f), room.positionX - halfWidth);
    const auto y0 = juce::jlimit (0.05f, juce::jmax (0.06f, room.depth - layout.depthM - 0.05f), room.positionY);
    const auto x1 = x0 + layout.widthM, y1 = y0 + layout.depthM, z1 = layout.heightM;

    {
        const auto side = quad (p (x1, y0, 0), p (x1, y1, 0), p (x1, y1, z1), p (x1, y0, z1));
        const auto front = quad (p (x0, y1, 0), p (x1, y1, 0), p (x1, y1, z1), p (x0, y1, z1));
        const auto top = quad (p (x0, y0, z1), p (x1, y0, z1), p (x1, y1, z1), p (x0, y1, z1));

        const juce::PathStrokeType edge (1.0f);

        g.setColour (ink.withAlpha (0.35f));
        g.fillPath (side);
        g.setColour (ink.withAlpha (0.6f));
        g.fillPath (front);
        g.setColour (ink.withAlpha (0.9f));
        g.fillPath (top);

        g.setColour (Theme::phWell());

        for (const auto* path : { &side, &front, &top })
            g.strokePath (*path, edge);
    }

    // The cones on the front, the one the microphone is over ringed in the accent.
    const auto aimed = aimedCone();

    for (int i = 0; i < layout.count; ++i)
    {
        const auto& d = layout.drivers[(size_t) i];
        const auto cx = x0 + halfWidth + d.x;
        const auto cz = z1 * 0.5f + d.y;
        const auto r = Physics::sizeDiametersM[(size_t) d.size] * 0.5f;

        juce::Path cone;

        for (int k = 0; k < 16; ++k)
        {
            const auto turn = juce::MathConstants<float>::twoPi * (float) k / 16.0f;
            const auto at = p (cx + r * std::cos (turn), y1, cz + r * std::sin (turn));

            if (k == 0) cone.startNewSubPath (at);
            else        cone.lineTo (at);
        }

        cone.closeSubPath();
        g.setColour (Theme::phWell().withAlpha (0.55f));
        g.fillPath (cone);

        if (i == aimed)
        {
            g.setColour (Theme::accent());
            g.strokePath (cone, juce::PathStrokeType (1.3f));
        }
    }

    // The close microphone, standing off the cloth by its distance.
    {
        const auto micX = juce::jlimit (x0, x1, x0 + halfWidth + settings.offsetXCm * 0.01f);
        const auto micZ = juce::jlimit (0.02f, z1, z1 * 0.5f + settings.offsetYCm * 0.01f);
        const auto micY = y1 + juce::jmax (0.02f, settings.distanceCm * 0.01f);

        const auto capsule = p (micX, micY, micZ);
        const auto foot = p (micX, micY, 0.0f);

        juce::Path stand, dashed;
        stand.startNewSubPath (foot);
        stand.lineTo (capsule);
        const float dashes[] = { 2.0f, 2.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, stand, dashes, 2);
        g.setColour (Theme::accent().withAlpha (0.55f));
        g.fillPath (dashed);

        g.setColour (Theme::accent());
        g.fillEllipse (juce::Rectangle<float> (6.8f, 6.8f).withCentre (capsule));

        // Clear of the cabinet: to the left of its front's nearest corner, at the
        // capsule's height, so the label never sits on the box it is standing at.
        const auto clear = juce::jmin (capsule.x - 8.0f, p (x0, y1, 0.0f).x - 6.0f);
        text (g, "MIC", juce::Rectangle<float> (60.0f, 12.0f).withRightX (clear).withY (capsule.y - 6.0f),
              mono (9.0f), Theme::accent(), juce::Justification::centredRight);
    }

    // The room microphone, out on the floor where the model puts it.
    {
        const auto distance = roomMicDistance (settings.roomSize);
        const auto mx = juce::jlimit (0.1f, room.width - 0.1f, room.positionX + settings.offsetXCm * 0.01f);
        const auto my = juce::jlimit (0.1f, room.depth - 0.1f, room.positionY + distance);
        const auto mz = sourceHeight + settings.offsetYCm * 0.01f;

        const auto capsule = p (mx, my, juce::jmax (0.3f, mz));
        const auto foot = p (mx, my, 0.0f);

        juce::Path stand, dashed;
        stand.startNewSubPath (foot);
        stand.lineTo (capsule);
        const float dashes[] = { 2.0f, 2.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, stand, dashes, 2);
        g.setColour (ink.withAlpha (0.35f));
        g.fillPath (dashed);
        g.fillEllipse (juce::Rectangle<float> (3.2f, 3.2f).withCentre (foot));

        const auto head = juce::Rectangle<float> (10.0f, 10.0f).withCentre (capsule);
        g.setColour (Theme::phWell());
        g.fillEllipse (head);
        g.setColour (ink.withAlpha (0.85f));
        g.drawEllipse (head, 1.5f);

        text (g, "ROOM MIC " + juce::String::fromUTF8 ("\xc2\xb7") + " " + metres (distance) + " M",
              juce::Rectangle<float> (140.0f, 12.0f).withRightX (capsule.x - 9.0f).withY (capsule.y - 4.0f),
              mono (9.0f), Theme::phLabel(), juce::Justification::centredRight);
    }
}

void RoomView::drawInset (juce::Graphics& g)
{
    text (g, "FRONT " + juce::String::fromUTF8 ("\xc2\xb7") + " DRAG MIC", { 14.0f, 42.0f, 140.0f, 10.0f },
          spaced (bold (8.0f), 1.0f), Theme::phFaint());

    const auto baffle = baffleInInset();
    const auto scale = baffle.getWidth() / layout.widthM;

    g.setColour (Theme::phInk().withAlpha (0.85f));
    g.drawRect (baffle, 1.5f);

    const auto aimed = aimedCone();

    for (int i = 0; i < layout.count; ++i)
    {
        const auto& d = layout.drivers[(size_t) i];
        const auto r = Physics::sizeDiametersM[(size_t) d.size] * 0.5f * scale * 0.8f;
        const auto c = insetPoint (d.x, d.y);

        g.setColour (i == aimed ? Theme::accent() : Theme::phInk().withAlpha (0.35f));
        g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), i == aimed ? 1.8f : 1.0f);
    }

    const auto mic = insetPoint (settings.offsetXCm * 0.01f, settings.offsetYCm * 0.01f);
    const auto cross = juce::Point<float> (juce::jlimit (baffle.getX(), baffle.getRight(), mic.x),
                                           juce::jlimit (baffle.getY(), baffle.getBottom(), mic.y));

    {
        juce::Path lines, dashed;
        lines.startNewSubPath (baffle.getX(), cross.y);
        lines.lineTo (baffle.getRight(), cross.y);
        lines.startNewSubPath (cross.x, baffle.getY());
        lines.lineTo (cross.x, baffle.getBottom());
        const float dashes[] = { 2.0f, 2.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, lines, dashes, 2);
        g.setColour (Theme::accent().withAlpha (0.5f));
        g.fillPath (dashed);
    }

    const auto ring = juce::Rectangle<float> (12.0f, 12.0f).withCentre (cross);
    g.setColour (Theme::phWell());
    g.fillEllipse (ring);
    g.setColour (Theme::accent());
    g.drawEllipse (ring, 1.3f);
    g.fillEllipse (juce::Rectangle<float> (5.6f, 5.6f).withCentre (cross));
}

void RoomView::drawStrips (juce::Graphics& g)
{
    const auto& mic = Physics::mics[(size_t) juce::jlimit (0, Physics::numMics - 1, settings.mic)];
    const auto distance = juce::jmax (0.005f, settings.distanceCm * 0.01f);
    const auto boost = 20.0f * std::log10 (1.0f + mic.proximity * 0.035f / distance);

    // Under the inset: the capsule, and where it is.
    {
        auto row = juce::Rectangle<float> (14.0f, 196.0f, 122.0f, 17.0f);
        const auto next = [&row] { auto r = row; row.translate (0.0f, 17.0f); return r; };

        drawReadout (g, next(), "PATTERN", patternName (mic.polar), Theme::phInk());
        drawReadout (g, next(), "PROX", "+" + juce::String (boost, 1) + " DB", Theme::phInk());
        drawReadout (g, next(), "X / Y", juce::String (settings.offsetXCm, 1) + "/" + juce::String (settings.offsetYCm, 1),
                     Theme::phInk());
        drawReadout (g, next(), "DIST", juce::String (settings.distanceCm, 1) + " CM", Theme::accent());
    }

    // The right strip: where the cabinet stands, then the room's own figures.
    {
        const auto x = (float) designWidth - 12.0f - 132.0f;
        drawTitle (g, { x, 12.0f, 132.0f, 12.0f }, "PLACEMENT", 8.5f);

        const auto room = Physics::roomFor (settings.roomSize, settings.roomPlacement);
        const auto times = juce::String::fromUTF8 ("\xc3\x97");

        auto row = juce::Rectangle<float> (x, (float) placement.getBottom() + 8.0f, 132.0f, 17.0f);
        const auto next = [&row] { auto r = row; row.translate (0.0f, 17.0f); return r; };

        drawReadout (g, next(), "SIZE", metres (room.width) + times + metres (room.depth) + times + metres (room.height),
                     Theme::phInk());
        drawReadout (g, next(), "RT60", juce::String (figures.rt60, 2) + " S", Theme::phInk());
        drawReadout (g, next(), "REFL", juce::String (figures.reflections), Theme::phInk());
        drawReadout (g, next(), "ROOM MIC", metres (roomMicDistance (settings.roomSize)) + " M", Theme::phInk());
    }
}

//==============================================================================
void RoomView::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (insetBox().expanded (4.0f).contains (e.position) ? juce::MouseCursor::CrosshairCursor
                                                                      : juce::MouseCursor::NormalCursor);
}

void RoomView::mouseDown (const juce::MouseEvent& e)
{
    if (! insetBox().expanded (4.0f).contains (e.position) || layout.widthM <= 0.0f)
        return;

    dragging = true;

    if (onDragStarted)
        onDragStarted();

    mouseDrag (e);
}

void RoomView::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;

    auto at = insetToMetres (e.position);

    // On the baffle, and snapped to a cone's centre within a centimetre and a half:
    // "dead centre of the cap" is a position people ask for by name.
    at.x = juce::jlimit (-layout.widthM * 0.5f, layout.widthM * 0.5f, at.x);
    at.y = juce::jlimit (-layout.heightM * 0.5f, layout.heightM * 0.5f, at.y);

    for (int i = 0; i < layout.count; ++i)
    {
        const auto& d = layout.drivers[(size_t) i];

        if (std::hypot (at.x - d.x, at.y - d.y) < 0.015f)
            at = { d.x, d.y };
    }

    if (onMicrophoneMoved)
        onMicrophoneMoved (at.x * 100.0f, at.y * 100.0f);
}

void RoomView::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;

    dragging = false;

    if (onDragEnded)
        onDragEnded();
}

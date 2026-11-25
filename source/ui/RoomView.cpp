#include "RoomView.h"

#include "MicStrip.h"
#include "Style.h"

#include "dsp/Room.h"
#include "physics/Rooms.h"

#include <array>
#include <cmath>

using namespace Ui;

namespace
{
    const juce::String dot = juce::String::fromUTF8 ("\xc2\xb7");
    const juce::String times = juce::String::fromUTF8 ("\xc3\x97");

    /** How far the handle stands in front of the cabinet's face, metres. Far enough to grab
        apart from the cabinet, near enough that it reads as the cabinet's own. */
    constexpr float handleStandOffM = 0.45f;

    /** The handle's hit radius on screen, and its size. */
    constexpr float handleRadius = 6.0f, handleHitRadius = 9.0f;

    /** The wavefronts leave at this speed, in cycles per second, and reach this far. */
    constexpr double wavefrontRate = 0.32;
    constexpr float wavefrontReachM = 3.4f;

    /** How fast a pulse runs down a reflection, in cycles per second. */
    constexpr double pulseRate = 0.42;

    /** The cabinet's facing and its right-hand side on the floor, for a yaw in degrees. The
        same axes the model uses to set the room microphone out (see Room.cpp). */
    juce::Point<float> frontOf (float yawDegrees)
    {
        const auto yaw = juce::degreesToRadians (yawDegrees);
        return { std::sin (yaw), std::cos (yaw) };
    }

    juce::Point<float> rightOf (float yawDegrees)
    {
        const auto yaw = juce::degreesToRadians (yawDegrees);
        return { std::cos (yaw), -std::sin (yaw) };
    }

    /** The chooser's index for the preset the cabinet is standing on, or -1 when it has
        been moved off all of them. */
    int presetIndexFor (const PhysicalCabinet::Settings& settings)
    {
        for (int i = 0; i < Physics::numPlacements; ++i)
        {
            const auto& preset = Physics::placementPresets[(size_t) i];

            if (std::abs (preset.x - settings.cabX) < 1.0e-3f
                && std::abs (preset.y - settings.cabY) < 1.0e-3f
                && std::abs (preset.angleDegrees - settings.cabAngleDegrees) < 1.0e-3f)
                return i;
        }

        return -1;
    }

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

    juce::Path dashedLine (juce::Point<float> from, juce::Point<float> to)
    {
        juce::Path line, dashed;
        line.startNewSubPath (from);
        line.lineTo (to);
        const float dashes[] = { 2.0f, 2.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, line, dashes, 2);
        return dashed;
    }

    juce::String metres (float m) { return juce::String (m, 1); }

    /** One of the room's six walls: the axis it stands across and where it stands on that axis. */
    struct Wall
    {
        int axis;
        float value;
    };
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

RoomView::~RoomView() = default;

void RoomView::resized()
{
    // The right strip, under its title: three buttons of 26 with 2 between.
    placement.setBounds (designWidth - 12 - 132, 12 + 16, 132, 3 * 26 + 2 * 2);
}

void RoomView::setState (const PhysicalCabinet::Settings& newSettings, const Physics::CabinetLayout& newLayout,
                         Figures newFigures)
{
    const auto changed = ! (newSettings == settings) || newLayout != layout
                      || ! juce::exactlyEqual (newFigures.rt60, figures.rt60) || newFigures.reflections != figures.reflections;

    settings = newSettings;
    layout = newLayout;
    figures = newFigures;
    placement.setSelected (presetIndexFor (settings));

    if (changed)
        repaint();
}

Physics::RoomSpec RoomView::placed() const
{
    return Physics::placeCabinet (Physics::roomFor (settings.roomSize),
                                  { settings.cabX, settings.cabY, settings.cabAngleDegrees },
                                  layout.widthM, layout.depthM);
}

RoomView::Iso RoomView::projection (const Physics::RoomSpec& room) const
{
    // Fitted to the room's own eight corners, inside the space the strip on the right and
    // the margins leave: a 2.4 m ceiling and a 6 m floor cannot share a scale chosen by hand.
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

//==============================================================================
void RoomView::setPresentation (float scale, float alpha)
{
    if (juce::exactlyEqual (scale, presentationScale) && juce::exactlyEqual (alpha, presentationAlpha))
        return;

    presentationScale = scale;
    presentationAlpha = alpha;

    // The placement buttons are components of their own, drawn outside this paint, so the
    // scope above cannot fade them. Without this they stood at full strength over the
    // crossfade, the one solid thing in a picture that is arriving.
    placement.setAlpha (alpha);
    repaint();
}

void RoomView::paint (juce::Graphics& g)
{
    const Ui::PresentationScope presented (g, getLocalBounds().toFloat(), presentationScale, presentationAlpha);

    g.setColour (Theme::phWell());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 2.0f);

    text (g, "ROOM " + dot + " DRAG THE CABINET", { 14.0f, 13.0f, 300.0f, 12.0f }, spaced (bold (9.0f), 1.2f), Theme::phLabel());

    const auto room = placed();
    const auto iso = projection (room);

    drawRoom (g, room, iso);
    drawWavefronts (g, room, iso);
    drawCabinet (g, room, iso);
    drawReflections (g, room, iso);
    drawMicrophones (g, room, iso);
    drawHandle (g, room, iso);
    drawStrips (g, room);
}

void RoomView::drawRoom (juce::Graphics& g, const Physics::RoomSpec& room, const Iso& p)
{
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
}

void RoomView::drawWavefronts (juce::Graphics& g, const Physics::RoomSpec& room, const Iso& p)
{
    // The sound leaves the front of the cones: the wavefronts start at the front face and
    // are drawn as arcs, bright on the side they leave towards and faint behind.
    const auto front = frontOf (room.yawDegrees), right = rightOf (room.yawDegrees);
    const auto origin = juce::Point<float> (room.positionX, room.positionY) + front * (0.5f * layout.depthM);

    for (int k = 0; k < 3; ++k)
    {
        const auto cycle = std::fmod (time * wavefrontRate + (double) k / 3.0, 1.0);
        const auto radius = (float) cycle * wavefrontReachM;
        const auto fade = std::pow (1.0f - (float) cycle, 1.6f);

        if (fade < 0.01f || radius < 0.05f)
            continue;

        juce::Path facing, behind;

        for (int step = 0; step <= 36; ++step)
        {
            const auto a = juce::MathConstants<float>::pi * ((float) step / 36.0f * 2.0f - 1.0f);
            const auto direction = front * std::cos (a) + right * std::sin (a);
            const auto at = p (origin.x + direction.x * radius, origin.y + direction.y * radius, 0.0f);

            // Half the circle faces the cabinet's front; the other half is its back.
            auto& path = std::cos (a) >= 0.0f ? facing : behind;

            if (path.isEmpty())
                path.startNewSubPath (at);
            else
                path.lineTo (at);
        }

        g.setColour (Theme::phInk().withAlpha (0.42f * fade));
        g.strokePath (facing, juce::PathStrokeType (1.2f));
        g.setColour (Theme::phInk().withAlpha (0.12f * fade));
        g.strokePath (behind, juce::PathStrokeType (1.0f));
    }
}

void RoomView::drawCabinet (juce::Graphics& g, const Physics::RoomSpec& room, const Iso& p)
{
    const auto ink = Theme::phInk();
    const auto front = frontOf (room.yawDegrees), right = rightOf (room.yawDegrees);
    const auto centre = juce::Point<float> (room.positionX, room.positionY);
    const auto w = layout.widthM, d = layout.depthM, h = layout.heightM;

    // A point on the cabinet: `across` along its width, `along` out of its front, `up` from
    // the floor. Every corner, cone and microphone is placed through this one function.
    const auto at = [&] (float across, float along, float up)
    {
        const auto world = centre + right * across + front * along;
        return p (world.x, world.y, up);
    };

    const auto wall = [&] (float a0, float b0, float a1, float b1)
    {
        return quad (at (a0, b0, 0.0f), at (a1, b1, 0.0f), at (a1, b1, h), at (a0, b0, h));
    };

    // The faces facing the camera, which sits over the room's far corner: a face whose
    // outward normal has a positive sum across the floor is one the eye sees.
    struct Face { juce::Path path; juce::Point<float> normal; float shade; };
    const std::array<Face, 4> sides {{
        { wall (-0.5f * w, 0.5f * d, 0.5f * w, 0.5f * d), front, 0.6f },
        { wall (0.5f * w, -0.5f * d, -0.5f * w, -0.5f * d), -front, 0.6f },
        { wall (0.5f * w, -0.5f * d, 0.5f * w, 0.5f * d), right, 0.35f },
        { wall (-0.5f * w, 0.5f * d, -0.5f * w, -0.5f * d), -right, 0.35f }
    }};

    const juce::PathStrokeType edge (1.0f);

    for (const auto& face : sides)
    {
        if (face.normal.x + face.normal.y <= 0.0f)
            continue;

        g.setColour (ink.withAlpha (face.shade));
        g.fillPath (face.path);
        g.setColour (Theme::phWell());
        g.strokePath (face.path, edge);
    }

    const auto top = quad (at (-0.5f * w, -0.5f * d, h), at (0.5f * w, -0.5f * d, h),
                           at (0.5f * w, 0.5f * d, h), at (-0.5f * w, 0.5f * d, h));
    g.setColour (ink.withAlpha (0.9f));
    g.fillPath (top);
    g.setColour (Theme::phWell());
    g.strokePath (top, edge);

    // The cones on the front face, only when the front is the one facing the camera.
    if (front.x + front.y <= 0.0f)
        return;

    for (int i = 0; i < layout.count; ++i)
    {
        const auto& driver = layout.drivers[(size_t) i];
        const auto r = Physics::sizeDiametersM[(size_t) driver.size] * 0.5f;

        juce::Path cone;

        for (int k = 0; k < 16; ++k)
        {
            const auto turn = juce::MathConstants<float>::twoPi * (float) k / 16.0f;
            const auto point = at (driver.x + r * std::cos (turn), 0.5f * d + 0.002f, 0.5f * h + driver.y + r * std::sin (turn));

            if (k == 0) cone.startNewSubPath (point);
            else        cone.lineTo (point);
        }

        cone.closeSubPath();
        g.setColour (Theme::phWell().withAlpha (0.55f));
        g.fillPath (cone);
    }
}

void RoomView::drawReflections (juce::Graphics& g, const Physics::RoomSpec& room, const Iso& p)
{
    // The first reflections, one per wall, found the way the model finds them: each wall's
    // image of the cabinet's source, and the point the line from that image to the room
    // microphone crosses the wall. A reflection that does not cross the wall is not one.
    const auto source = Room::sourcePosition (room);
    const auto mic = Room::roomMicrophonePosition (room, settings.microphoneOffset (0), settings.roomSize);

    const std::array<float, 3> extent { room.width, room.depth, room.height };
    const std::array<float, 3> from { source.x, source.y, source.z };
    const std::array<float, 3> to { mic.x, mic.y, mic.z };

    struct Path
    {
        std::array<std::array<float, 3>, 3> points;
        std::array<float, 2> legs;
        float length = 0.0f;
    };

    std::array<Path, 6> paths {};
    int count = 0;

    for (int wallIndex = 0; wallIndex < 6; ++wallIndex)
    {
        const Wall wall { wallIndex / 2, (wallIndex % 2) != 0 ? extent[(size_t) (wallIndex / 2)] : 0.0f };
        const auto axis = (size_t) wall.axis;

        auto image = from;
        image[axis] = 2.0f * wall.value - from[axis];

        const auto denominator = to[axis] - image[axis];

        if (std::abs (denominator) < 1.0e-4f)
            continue;

        const auto t = (wall.value - image[axis]) / denominator;

        if (t <= 0.0f || t >= 1.0f)
            continue;

        std::array<float, 3> hit {};

        for (size_t k = 0; k < 3; ++k)
            hit[k] = image[k] + t * (to[k] - image[k]);

        hit[axis] = wall.value;

        auto& path = paths[(size_t) count++];
        path.points = { from, hit, to };

        const auto leg = [] (const std::array<float, 3>& a, const std::array<float, 3>& b)
        {
            const auto dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
            return std::sqrt (dx * dx + dy * dy + dz * dz);
        };

        path.legs = { leg (from, hit), leg (hit, to) };
        path.length = path.legs[0] + path.legs[1];
    }

    auto shortest = 1.0e9f;

    for (int i = 0; i < count; ++i)
        shortest = juce::jmin (shortest, paths[(size_t) i].length);

    const auto project = [&p] (const std::array<float, 3>& q) { return p (q[0], q[1], q[2]); };

    for (int i = 0; i < count; ++i)
    {
        const auto& path = paths[(size_t) i];
        const auto a = project (path.points[0]), b = project (path.points[1]), c = project (path.points[2]);

        juce::Path line;
        line.startNewSubPath (a);
        line.lineTo (b);
        line.lineTo (c);

        g.setColour (Theme::phInk().withAlpha (0.16f));
        g.strokePath (line, juce::PathStrokeType (1.0f));

        // A pulse runs down the path, later for a longer path, so the reflections arrive in
        // the order they would in a room.
        auto phase = std::fmod (time * pulseRate - (double) (path.length - shortest) * 0.6, 1.0);

        if (phase < 0.0)
            phase += 1.0;

        const auto distance = (float) phase * path.length;
        const auto firstLeg = distance < path.legs[0];
        const auto along = firstLeg ? distance / juce::jmax (1.0e-4f, path.legs[0])
                                    : (distance - path.legs[0]) / juce::jmax (1.0e-4f, path.legs[1]);
        const auto at = firstLeg ? a + (b - a) * along : b + (c - b) * along;
        const auto brightness = std::sin (juce::MathConstants<float>::pi * (float) phase);

        g.setColour (Theme::phInk().withAlpha (0.25f + 0.6f * brightness));
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (at));
    }
}

void RoomView::drawMicrophones (juce::Graphics& g, const Physics::RoomSpec& room, const Iso& p)
{
    const auto ink = Theme::phInk();
    const auto front = frontOf (room.yawDegrees), right = rightOf (room.yawDegrees);
    const auto centre = juce::Point<float> (room.positionX, room.positionY);

    // The close microphones, as dots on the front face: where the cabinet's own are, not
    // where they can be dragged to -- that is the close view's job.
    if (front.x + front.y > 0.0f)
    {
        for (int i = 0; i < CabinetSettings::maxMics; ++i)
        {
            if (i != 0 && ! settings.mics[(size_t) i].enabled)
                continue;

            const auto offset = settings.microphoneOffset (i);
            const auto world = centre + right * offset.x + front * (0.5f * layout.depthM + 0.01f);
            const auto at = p (world.x, world.y, 0.5f * layout.heightM + offset.y);
            g.setColour (Theme::phInk().withAlpha (0.7f));
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (at));
        }
    }

    // The room microphone, out on the floor where the model puts it.
    const auto mic = Room::roomMicrophonePosition (room, settings.microphoneOffset (0), settings.roomSize);
    const auto capsule = p (mic.x, mic.y, mic.z);
    const auto foot = p (mic.x, mic.y, 0.0f);

    g.setColour (ink.withAlpha (0.35f));
    g.fillPath (dashedLine (foot, capsule));
    g.fillEllipse (juce::Rectangle<float> (3.2f, 3.2f).withCentre (foot));

    const auto head = juce::Rectangle<float> (10.0f, 10.0f).withCentre (capsule);
    g.setColour (Theme::phWell());
    g.fillEllipse (head);
    g.setColour (ink.withAlpha (0.85f));
    g.drawEllipse (head, 1.5f);

    text (g, "ROOM MIC " + dot + " " + metres (Room::microphoneDistance (settings.roomSize)) + " M",
          juce::Rectangle<float> (140.0f, 12.0f).withRightX (capsule.x - 9.0f).withY (capsule.y - 4.0f),
          mono (9.0f), Theme::phLabel(), juce::Justification::centredRight);
}

void RoomView::drawHandle (juce::Graphics& g, const Physics::RoomSpec& room, const Iso& p)
{
    const auto front = frontOf (room.yawDegrees);
    const auto centre = juce::Point<float> (room.positionX, room.positionY);
    const auto faceCentre = centre + front * (0.5f * layout.depthM);
    const auto handle = faceCentre + front * handleStandOffM;

    const auto from = p (faceCentre.x, faceCentre.y, 0.0f);
    const auto at = p (handle.x, handle.y, 0.0f);

    g.setColour (Theme::phInk().withAlpha (0.3f));
    g.fillPath (dashedLine (from, at));

    const auto ring = juce::Rectangle<float> (2.0f * handleRadius, 2.0f * handleRadius).withCentre (at);
    g.setColour (Theme::phWell());
    g.fillEllipse (ring);
    g.setColour (drag == Drag::turn ? Theme::accent() : Theme::phInk().withAlpha (0.85f));
    g.drawEllipse (ring, 1.5f);

    // A centre mark, so the ring reads as a pivot rather than a button.
    g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (at));
}

void RoomView::drawStrips (juce::Graphics& g, const Physics::RoomSpec& room)
{
    // The right strip: where the cabinet stands, then the room's own figures.
    const auto x = (float) designWidth - 12.0f - 132.0f;
    drawTitle (g, { x, 12.0f, 132.0f, 12.0f }, "PLACEMENT", 8.5f);

    auto row = juce::Rectangle<float> (x, (float) placement.getBottom() + 8.0f, 132.0f, 17.0f);
    const auto next = [&row] { auto r = row; row.translate (0.0f, 17.0f); return r; };

    drawReadout (g, next(), "SIZE", metres (room.width) + times + metres (room.depth) + times + metres (room.height),
                 Theme::phInk());
    drawReadout (g, next(), "RT60", juce::String (figures.rt60, 2) + " S", Theme::phInk());
    drawReadout (g, next(), "REFL", juce::String (figures.reflections), Theme::phInk());
    drawReadout (g, next(), "ROOM MIC", metres (Room::microphoneDistance (settings.roomSize)) + " M", Theme::phInk());
}

//==============================================================================
void RoomView::mouseMove (const juce::MouseEvent& e)
{
    const auto room = placed();
    const auto iso = projection (room);
    const auto front = frontOf (room.yawDegrees);
    const auto centre = juce::Point<float> (room.positionX, room.positionY);
    const auto handle = centre + front * (0.5f * layout.depthM + handleStandOffM);

    if (iso (handle.x, handle.y, 0.0f).getDistanceFrom (e.position) <= handleHitRadius)
    {
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
        return;
    }

    const auto offset = iso.floorAt (e.position) - centre;
    const auto right = rightOf (room.yawDegrees);
    const auto inside = std::abs (offset.x * right.x + offset.y * right.y) <= 0.5f * layout.widthM
                     && std::abs (offset.x * front.x + offset.y * front.y) <= 0.5f * layout.depthM;

    setMouseCursor (inside ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void RoomView::mouseDown (const juce::MouseEvent& e)
{
    const auto room = placed();
    const auto iso = projection (room);
    const auto front = frontOf (room.yawDegrees);
    const auto right = rightOf (room.yawDegrees);
    const auto centre = juce::Point<float> (room.positionX, room.positionY);
    const auto handle = centre + front * (0.5f * layout.depthM + handleStandOffM);

    if (iso (handle.x, handle.y, 0.0f).getDistanceFrom (e.position) <= handleHitRadius)
    {
        drag = Drag::turn;
    }
    else
    {
        const auto floorPoint = iso.floorAt (e.position);
        const auto offset = floorPoint - centre;
        const auto inside = std::abs (offset.x * right.x + offset.y * right.y) <= 0.5f * layout.widthM
                         && std::abs (offset.x * front.x + offset.y * front.y) <= 0.5f * layout.depthM;

        if (! inside)
            return;

        drag = Drag::move;
        grabOffset = offset;
    }

    if (onDragGesture)
        onDragGesture (true);
}

void RoomView::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none)
        return;

    const auto room = placed();
    const auto iso = projection (room);
    const auto floorPoint = iso.floorAt (e.position);
    const auto centre = juce::Point<float> (room.positionX, room.positionY);

    if (drag == Drag::move)
    {
        // The cabinet follows the grab point, and the model holds it off the walls: the
        // fractions that come back are the nearest place it may stand.
        const auto target = floorPoint - grabOffset;
        const auto next = Physics::placementAt (room, target.x, target.y, layout.widthM, layout.depthM,
                                                settings.cabAngleDegrees);

        if (onCabinetMoved)
            onCabinetMoved (next.x, next.y);
    }
    else
    {
        // The angle is the bearing of the pointer from the cabinet's centre, measured from
        // the room's +y, which is the yaw the model turns the cabinet to.
        const auto direction = floorPoint - centre;
        const auto degrees = juce::jlimit (-90.0f, 90.0f,
                                           juce::radiansToDegrees (std::atan2 (direction.x, direction.y)));

        if (onCabinetTurned)
            onCabinetTurned (degrees);
    }
}

void RoomView::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::none)
        return;

    drag = Drag::none;

    if (onDragGesture)
        onDragGesture (false);
}

//==============================================================================
void RoomView::advance (double seconds)
{
    time = seconds;

    if (isShowing())
        repaint();
}

void RoomView::updateAnimation()
{
    // The clock runs only while the view is on screen: a hidden room costs nothing, and
    // the editor closing stops it with the window.
    if (isShowing())
    {
        if (vblank == nullptr)
            vblank = std::make_unique<juce::VBlankAttachment> (this, [this] (double seconds) { advance (seconds); });
    }
    else
    {
        vblank.reset();
    }
}

void RoomView::visibilityChanged()
{
    updateAnimation();
}

void RoomView::parentHierarchyChanged()
{
    updateAnimation();
}

#include "Stage.h"

#include "Lean.h"

#include "dsp/Room.h"
#include "physics/Rooms.h"

#include <cmath>

using namespace Ui;

namespace
{
    /** How far the handle stands in front of the cabinet's face, metres: far enough to grab
        apart from the cabinet, near enough that it reads as the cabinet's own. */
    constexpr float handleStandOffM = 0.45f;

    constexpr float handleHitRadius = 9.0f;
    constexpr float micHitRadius = 10.0f;

    /** A microphone dragged within a centimetre and a half of a cone's centre snaps to it:
        "dead centre of the cap" is a position people ask for by name. */
    constexpr float snapRadiusM = 0.015f;

    /** The microphone offsets are held to the parameters' own ranges. */
    constexpr float maxOffsetX = 0.40f, maxOffsetY = 0.60f;

    /** How far in front of the cloth the close view keeps room for, metres: the farthest a
        microphone may stand (32 cm) and its stem. The camera frames the cabinet and this space
        together, so no microphone leaves the picture and none moves the picture either. */
    constexpr float closeReachM = 0.42f;

    /** How far in front of the cabinet's middle the close view is centred, metres. */
    constexpr float closeLeadM = 0.1f;

    /** How far the view is kept from the pane's edges, and from its top where the caption is. */
    constexpr float viewInsetX = 22.0f, viewInsetTop = 30.0f, viewInsetBottom = 14.0f;

    /** How fast a right-drag turns the camera, degrees per pixel, and how far up and down it may
        go: from a little below the cabinet's middle to straight overhead. */
    constexpr float orbitDegreesPerPixel = 0.45f;

    /** How fast the right button aims a held microphone, degrees per pixel, and how far the wheel
        moves one in and out: JUCE's wheel delta is about a quarter for one notch of a mouse wheel,
        so four centimetres a unit is a centimetre a notch. */
    constexpr float aimDegreesPerPixel = 0.5f;
    constexpr float wheelCentimetresPerUnit = 4.0f;
    constexpr float minElevation = -30.0f, maxElevation = 89.0f;

    /** The close microphones are drawn a little larger than life. At the picture's size a true-size
        capsule is a dot; the diagram's proportions are kept, so it still reads as itself. */
    constexpr float closeMicEnlarge = 1.35f;

    float smoothstep (float t) noexcept
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        return t * t * (3.0f - 2.0f * t);
    }

    Scene::Point add (Scene::Point p, Scene::Point d, float k) noexcept
    {
        return { p.x + d.x * k, p.y + d.y * k, p.z + d.z * k };
    }
}

//==============================================================================
Stage::Stage()
{
    setTitle ("Stage");
    setSize (designWidth, designHeight);
}

Stage::~Stage() = default;

void Stage::setState (const PhysicalCabinet::Settings& newSettings, const Physics::CabinetLayout& newLayout,
                      int selectedSlot)
{
    const auto next = juce::jlimit (0, PhysicalCabinet::Settings::maxMics - 1, selectedSlot);
    const auto changed = ! (newSettings == settings) || newLayout != layout || next != selectedMic;

    settings = newSettings;
    layout = newLayout;
    selectedMic = next;

    if (changed)
        repaint();
}

float Stage::getEased() const noexcept
{
    return smoothstep (progress);
}

//==============================================================================
Physics::RoomSpec Stage::placed() const
{
    return Physics::placeCabinet (Physics::roomFor (settings.roomSize),
                                  { settings.cabX, settings.cabY, settings.cabAngleDegrees, settings.cabTiltDegrees },
                                  layout.widthM, layout.depthM, layout.soundHeightM());
}

juce::Rectangle<float> Stage::viewArea() const
{
    return getLocalBounds().toFloat()
        .withTrimmedTop (viewInsetTop)
        .reduced (viewInsetX, viewInsetBottom);
}

Scene::Camera Stage::roomCamera (const Physics::RoomSpec& room, juce::Rectangle<float> area) const
{
    // Fitted to the room's own eight corners, so a 2.4 m ceiling and a 6 m floor are both in
    // the picture at a scale that suits both.
    Scene::Camera camera;
    camera.focus = { room.width * 0.5f, room.depth * 0.5f, room.height * 0.5f };
    camera.scale = Scene::fitScale ({ 0.0f, 0.0f, 0.0f }, { room.width, room.depth, room.height }, area);
    camera.yawDegrees = room.yawDegrees;
    camera.tiltDegrees = room.tiltDegrees;
    return camera;
}

Scene::Camera Stage::closeCamera (const Physics::RoomSpec& room, juce::Rectangle<float> area) const
{
    // A sphere round the cabinet, standing level and square, and the space in front of its cloth
    // where the microphones stand. Framing a sphere rather than what is drawn keeps the cabinet in
    // one place and at one size whatever the microphones do and whichever way the camera is turned.
    const StageArt::Pose pose { room.positionX, room.positionY, 0.0f, 0.0f, 0.5f * layout.depthM };
    const auto hw = 0.5f * layout.widthM, hd = 0.5f * layout.depthM, h = layout.heightM;

    // Centred on the cabinet, nudged a little towards its front, where the microphones are: the
    // cabinet is what the eye looks for in the middle, and the space in front of it is mostly air.
    const auto centre = StageArt::cabinetPoint (pose, 0.0f, closeLeadM, 0.5f * h);

    // Big enough for the farthest corner of the cabinet and of the space in front of it. Not all
    // of them can be at the edge of the picture at once, so a share of that is enough.
    auto radius = 0.0f;

    for (const auto across : { -hw, hw })
        for (const auto along : { -hd, hd + closeReachM })
            for (const auto up : { 0.0f, h })
            {
                const auto corner = StageArt::cabinetPoint (pose, across, along, up);
                const auto dx = corner.x - centre.x, dy = corner.y - centre.y, dz = corner.z - centre.z;
                radius = juce::jmax (radius, std::sqrt (dx * dx + dy * dy + dz * dz));
            }

    radius *= 0.82f;

    return Scene::orbit (centre, radius, area, closeAzimuth, closeElevation);
}

Scene::Camera Stage::cameraNow() const
{
    const auto room = placed();
    const auto area = viewArea();

    return Scene::lerp (closeCamera (room, area), roomCamera (room, area), getEased());
}

Scene::Projection Stage::projection() const
{
    return Scene::Projection (cameraNow(), viewArea().getCentre());
}

StageArt::Pose Stage::poseFor (const Physics::RoomSpec& room, const Scene::Camera& camera) const
{
    return { room.positionX, room.positionY, camera.yawDegrees, camera.tiltDegrees, 0.5f * layout.depthM };
}

Scene::Point Stage::closeMicPoint (const StageArt::Pose& pose, int slot) const
{
    const auto offset = settings.microphoneOffset (slot);
    const auto& mic = settings.mics[(size_t) slot];
    const auto distance = mic.distanceCm * 0.01f;

    if (mic.rear)
        return StageArt::cabinetPoint (pose, offset.x, -0.5f * layout.depthM - distance, 0.5f * layout.heightM + offset.y);

    // Front: distance is counted from the cones, which sit the grille's depth behind the cloth.
    const auto cones = 0.5f * layout.depthM - layout.grilleDepthM;
    return StageArt::cabinetPoint (pose, offset.x, cones + distance, 0.5f * layout.heightM + offset.y);
}

Scene::Point Stage::closeMicAxis (const StageArt::Pose& pose, int slot) const
{
    // Front mic faces -front (into the baffle); rear mic stands behind the back panel and faces +front.
    const auto front = StageArt::frontAxis (pose), right = StageArt::rightAxis (pose), up = StageArt::upAxis (pose);
    const auto& mic = settings.mics[(size_t) slot];
    const auto h = juce::degreesToRadians (mic.angleDegrees);
    const auto v = juce::degreesToRadians (mic.elevationDegrees);
    const auto across = std::sin (h) * std::cos (v), lift = std::sin (v), into = std::cos (h) * std::cos (v);
    const auto sign = mic.rear ? 1.0f : -1.0f;

    return { right.x * across + up.x * lift + sign * front.x * into,
             right.y * across + up.y * lift + sign * front.y * into,
             right.z * across + up.z * lift + sign * front.z * into };
}

Scene::Point Stage::closeFootprint (const StageArt::Pose& pose, int slot) const
{
    const auto offset = settings.microphoneOffset (slot);

    if (settings.mics[(size_t) slot].rear)
        return StageArt::cabinetPoint (pose, offset.x, -0.5f * layout.depthM, 0.5f * layout.heightM + offset.y);

    // On the cloth, which on a slanted front's upper half is set back by the slant.
    return StageArt::cabinetPoint (pose, offset.x, 0.5f * layout.depthM - Physics::slantSetbackM (layout, offset.y),
                                   0.5f * layout.heightM + offset.y);
}

Scene::Point Stage::closeAimLanding (const StageArt::Pose& pose, int slot) const
{
    const auto& mic = settings.mics[(size_t) slot];
    const auto cosine = juce::jmax (0.05f, std::cos (juce::degreesToRadians (mic.angleDegrees))
                                          * std::cos (juce::degreesToRadians (mic.elevationDegrees)));
    const auto gap = mic.rear
                   ? juce::jmax (0.0f, mic.distanceCm * 0.01f)
                   : juce::jmax (0.0f, mic.distanceCm * 0.01f - layout.grilleDepthM
                                       + Physics::slantSetbackM (layout, settings.microphoneOffset (slot).y));

    return add (closeMicPoint (pose, slot), closeMicAxis (pose, slot), gap / cosine);
}

StageArt::MicGlyph Stage::closeGlyph (const StageArt::Pose& pose, int slot) const
{
    StageArt::MicGlyph glyph;
    glyph.head = closeMicPoint (pose, slot);
    glyph.aim = closeMicAxis (pose, slot);
    glyph.model = settings.mics[(size_t) slot].model;
    glyph.label = juce::String (slot + 1);
    glyph.selected = slot == selectedMic;
    glyph.enlarge = closeMicEnlarge;
    return glyph;
}

int Stage::roomMicCount() const noexcept
{
    return settings.roomMicMode == 1 ? 2 : 1;
}

int Stage::closeMicAt (juce::Point<float> p, const Physics::RoomSpec& room, const Scene::Projection& P) const
{
    // Only at rest in CLOSE, where the cabinet is drawn level and square.
    const auto pose = poseFor (room, closeCamera (room, viewArea()));
    int found = -1;

    for (int i = 0; i < PhysicalCabinet::Settings::maxMics; ++i)
    {
        if (! settings.mics[(size_t) i].enabled)
            continue;

        if (P.project (closeMicPoint (pose, i)).getDistanceFrom (p) <= micHitRadius)
            if (found < 0 || i == selectedMic)
                found = i;
    }

    return found;
}

int Stage::roomMicAt (juce::Point<float> p, const Physics::RoomSpec& room, const Scene::Projection& P) const
{
    for (int slot = 0; slot < roomMicCount(); ++slot)
    {
        const auto mic = Room::roomMicrophone (room, settings.roomMics[(size_t) slot]).position;

        // Either the capsule or its foot on the floor grabs the microphone.
        if (P.project (mic).getDistanceFrom (p) <= micHitRadius
            || P.project ({ mic.x, mic.y, 0.0f }).getDistanceFrom (p) <= micHitRadius)
            return slot;
    }

    return -1;
}

bool Stage::cabinetAt (juce::Point<float> screen, const Physics::RoomSpec& room, const Scene::Projection& P) const
{
    // The pointer is on the cabinet where the cabinet is drawn, not where the floor under it is:
    // a point on the front of a tall cabinet is over a floor point well behind it. So the test is
    // the cabinet's projected extent.
    std::vector<Scene::Point> points;
    StageArt::cabinetExtent (poseFor (room, cameraNow()), layout, points);

    return Scene::screenBounds (points, P).contains (screen);
}

juce::Point<float> Stage::handleOf (const Physics::RoomSpec& room) const
{
    const auto front = StageArt::frontOf (room.yawDegrees);
    const auto centre = juce::Point<float> (room.positionX, room.positionY);
    return centre + front * (0.5f * layout.depthM + handleStandOffM);
}

juce::Point<float> Stage::micScreenPosition (int slot) const
{
    const auto room = placed();
    const auto camera = cameraNow();
    const Scene::Projection P (camera, viewArea().getCentre());

    return P.project (closeMicPoint (poseFor (room, camera), slot));
}

juce::Point<float> Stage::cabinetScreenPosition() const
{
    const auto room = placed();
    const auto camera = cameraNow();
    const Scene::Projection P (camera, viewArea().getCentre());

    return P.project (StageArt::cabinetPoint (poseFor (room, camera), 0.0f, 0.0f, 0.5f * layout.heightM));
}

juce::Rectangle<float> Stage::cabinetScreenBounds() const
{
    const auto room = placed();
    const auto camera = cameraNow();
    const Scene::Projection P (camera, viewArea().getCentre());

    std::vector<Scene::Point> points;
    StageArt::cabinetExtent (poseFor (room, camera), layout, points);
    return Scene::screenBounds (points, P);
}

//==============================================================================
void Stage::setMode (Mode next, bool animate)
{
    if (next == mode)
        return;

    mode = next;
    target = mode == Mode::room ? 1.0f : 0.0f;
    lastStep = -1.0;

    // Coming back to CLOSE comes back to the angle the cabinet is always first seen from. The
    // camera turned on the last visit has done its job; arriving somewhere odd would not.
    if (mode == Mode::close)
    {
        closeAzimuth = Scene::isoAzimuthDegrees;
        closeElevation = Scene::isoElevationDegrees;
    }

    if (! animate)
        progress = target;

    updateAnimation();
    repaint();

    if (onMove)
        onMove (getEased());
}

void Stage::advance (double seconds)
{
    if (lastStep < 0.0)
        lastStep = seconds;

    // A frame that was late by more than a quarter of a second is not stepped over in one go.
    const auto elapsed = juce::jlimit (0.0, 0.25, seconds - lastStep);
    lastStep = seconds;

    const auto moving = ! atRest();

    if (moving)
    {
        const auto step = (float) (elapsed / transitionSeconds);
        progress = progress < target ? juce::jmin (target, progress + step) : juce::jmax (target, progress - step);

        repaint();

        if (onMove)
            onMove (getEased());
    }

    // The clock is let go once a move has landed. Released from its own callback it would be
    // freed while running, so it is done on the next message.
    if (moving && atRest())
    {
        lastStep = -1.0;
        scheduleAnimationUpdate();
    }
}

void Stage::updateAnimation()
{
    // The clock runs while a move is going. A hidden page, or a settled camera, costs nothing.
    const auto needed = isShowing() && ! atRest();

    if (needed)
    {
        if (frames == nullptr)
        {
            juce::Component::SafePointer<Stage> safe (this);
            frames = std::make_unique<juce::VBlankAttachment> (this, [safe] (double seconds)
            {
                if (safe != nullptr)
                    safe->advance (seconds);
            });
        }
    }
    else
    {
        frames.reset();
    }
}

void Stage::scheduleAnimationUpdate()
{
    juce::Component::SafePointer<Stage> safe (this);

    juce::MessageManager::callAsync ([safe]
    {
        if (safe != nullptr)
            safe->updateAnimation();
    });
}

void Stage::visibilityChanged()
{
    updateAnimation();
}

void Stage::parentHierarchyChanged()
{
    updateAnimation();
}

//==============================================================================
void Stage::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (Theme::phWell());
    g.fillRect (bounds);

    const auto room = placed();
    const auto camera = cameraNow();
    const Scene::Projection P (camera, viewArea().getCentre());
    const auto e = getEased();
    const auto pose = poseFor (room, camera);

    text (g, e < 0.5f ? "CABINET" : "ROOM", { 14.0f, 10.0f, bounds.getWidth() - 28.0f, 12.0f },
          spaced (medium (9.0f), 1.2f), Theme::phLabel());

    // The room is drawn only while it is part of the picture, so a close view is the cabinet
    // alone, with nothing of the room behind it.
    if (e > 0.005f)
        StageArt::drawRoomSurfaces (g, room, P, settings.roomDamping, e);

    // What stands behind the cabinet is drawn before it, so the cabinet covers it: the room
    // microphones farther from the camera than the cabinet, and the close microphones when the
    // camera has been turned round to the cabinet's back.
    const auto cabinetDepth = P.depthOf (StageArt::cabinetPoint (pose, 0.0f, 0.0f, 0.5f * layout.heightM));
    const auto frontTurnedAway = ! P.faces (StageArt::frontAxis (pose));

    if (e > 0.005f)
        drawRoomMics (g, room, P, e, true, cabinetDepth);

    // Draw whichever side of the cabinet faces away from the camera before the cabinet so the
    // box occludes it, then draw the side facing the camera in front of the cabinet.
    drawCloseMics (g, pose, P, 1.0f - e, ! frontTurnedAway);

    const auto& board = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, settings.material)];
    StageArt::drawCabinet (g, pose, layout, P, settings.openBack, board.thicknessM);

    drawCloseMics (g, pose, P, 1.0f - e, frontTurnedAway);

    if (e > 0.005f)
    {
        drawRoomMics (g, room, P, e, false, cabinetDepth);
        drawHandle (g, room, P, e);
    }
}

void Stage::drawCloseMics (juce::Graphics& g, const StageArt::Pose& pose, const Scene::Projection& P, float closeAmount, bool rearSide)
{
    const auto right = StageArt::rightAxis (pose), up = StageArt::upAxis (pose);

    for (int i = 0; i < PhysicalCabinet::Settings::maxMics; ++i)
    {
        if (! settings.mics[(size_t) i].enabled || settings.mics[(size_t) i].rear != rearSide)
            continue;

        const auto selected = i == selectedMic;

        // Where it points is drawn while the view is close, and fades with it: always, so where the
        // capsule is aimed on the cloth is never a guess. A microphone turned off the square also
        // shows where it stands, straight back from the capsule, so the two can be told apart.
        if (closeAmount > 0.005f)
        {
            const auto head = closeMicPoint (pose, i);
            const auto& mic = settings.mics[(size_t) i];

            if (std::abs (mic.angleDegrees) > 0.5f || std::abs (mic.elevationDegrees) > 0.5f)
                StageArt::drawFootprint (g, P, head, closeFootprint (pose, i), right, up, false, 0.6f * closeAmount);

            StageArt::drawAim (g, P, head, closeAimLanding (pose, i), right, up, selected, closeAmount);
        }

        // In the room the close microphones are part of the cabinet, too small to number; their
        // badges come with the close view.
        auto glyph = closeGlyph (pose, i);

        if (closeAmount < 0.5f)
            glyph.label = {};

        // Smaller and quieter as the camera pulls back: in the room they are a detail of the
        // cabinet, not something to look at.
        glyph.enlarge *= 0.45f + 0.55f * closeAmount;
        glyph.alpha = 0.55f + 0.45f * closeAmount;

        StageArt::drawMicrophone (g, P, glyph);
    }
}

void Stage::drawRoomMics (juce::Graphics& g, const Physics::RoomSpec& room, const Scene::Projection& P, float alpha,
                          bool behindCabinet, float cabinetDepth)
{
    for (int slot = 0; slot < roomMicCount(); ++slot)
    {
        const auto mic = Room::roomMicrophone (room, settings.roomMics[(size_t) slot]);

        // Drawn in the pass that matches where it stands: behind the cabinet or in front of it.
        if ((P.depthOf (mic.position) < cabinetDepth) != behindCabinet)
            continue;

        StageArt::drawStand (g, P, mic.position, mic.axis, alpha);

        StageArt::MicGlyph glyph;
        glyph.head = mic.position;
        glyph.aim = mic.axis;
        glyph.model = StageArt::roomMicModel;
        glyph.label = slot == 0 ? juce::String ("A") : juce::String ("B");
        glyph.selected = drag == Drag::roomMic && dragSlot == slot;
        // Grown in with the room: sized by the camera, a room microphone would be enormous while
        // the camera is still close to the cabinet.
        glyph.enlarge = StageArt::roomMicEnlarge * alpha;
        glyph.alpha = alpha;

        StageArt::drawMicrophone (g, P, glyph);
    }
}

void Stage::drawHandle (juce::Graphics& g, const Physics::RoomSpec& room, const Scene::Projection& P, float alpha)
{
    const auto front = StageArt::frontOf (room.yawDegrees);
    const auto centre = juce::Point<float> (room.positionX, room.positionY);
    const auto faceCentre = centre + front * (0.5f * layout.depthM);
    const auto handle = handleOf (room);

    const auto from = P.project ({ faceCentre.x, faceCentre.y, 0.0f });
    const auto at = P.project ({ handle.x, handle.y, 0.0f });

    g.setColour (StageArt::fade (Theme::phInk(), 0.3f * alpha));
    g.fillPath (StageArt::dashedLine (from, at));

    const auto ring = juce::Rectangle<float> (12.0f, 12.0f).withCentre (at);
    g.setColour (StageArt::fade (Theme::phWell(), alpha));
    g.fillEllipse (ring);
    g.setColour (drag == Drag::turn ? Theme::accent() : StageArt::fade (Theme::phInk(), 0.85f * alpha));
    g.drawEllipse (ring, 1.5f);

    // A centre mark, so the ring reads as a pivot rather than a button.
    g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (at));
}

//==============================================================================
void Stage::mouseMove (const juce::MouseEvent& e)
{
    if (! atRest())
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        return;
    }

    const auto room = placed();
    const auto P = projection();

    if (mode == Mode::close)
    {
        setMouseCursor (closeMicAt (e.position, room, P) >= 0 ? juce::MouseCursor::PointingHandCursor
                                                              : juce::MouseCursor::NormalCursor);
        return;
    }

    if (roomMicAt (e.position, room, P) >= 0)
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    else if (P.project ({ handleOf (room).x, handleOf (room).y, 0.0f }).getDistanceFrom (e.position) <= handleHitRadius)
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
    else if (cabinetAt (e.position, room, P))
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else
        setMouseCursor (juce::MouseCursor::NormalCursor);
}

void Stage::mouseDown (const juce::MouseEvent& e)
{
    // Nothing is dragged while the camera is moving: the place a grab is taken from is not
    // where it will be when the move lands.
    if (! atRest())
        return;

    const auto room = placed();
    const auto P = projection();

    if (mode == Mode::close)
    {
        const auto slot = closeMicAt (e.position, room, P);

        // The right button on a microphone steers its aim like a joystick; anywhere else it turns
        // the camera round the cabinet.
        if (e.mods.isPopupMenu())
        {
            if (slot >= 0)
            {
                drag = Drag::aimMic;
                dragSlot = slot;
                aimFrom = e.position;
                aimAngleFrom = settings.mics[(size_t) slot].angleDegrees;
                aimElevationFrom = settings.mics[(size_t) slot].elevationDegrees;
                heldDistanceCm = settings.mics[(size_t) slot].distanceCm;

                if (onMicSelected)
                    onMicSelected (slot);

                if (onMicGesture)
                    onMicGesture (slot, true);

                return;
            }

            drag = Drag::orbit;
            orbitFrom = { closeAzimuth, closeElevation };
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            return;
        }

        if (slot < 0)
            return;

        // The grab is taken on the plane the capsule stands in, so the capsule follows the
        // pointer from wherever it was grabbed rather than jumping to its centre.
        const auto pose = poseFor (room, closeCamera (room, viewArea()));
        const auto mic = closeMicPoint (pose, slot);
        const auto hit = P.onPlaneY (e.position, mic.y);

        drag = Drag::closeMic;
        dragSlot = slot;
        grabPlaneY = mic.y;
        grab = { hit.x - mic.x, hit.z - mic.z };
        aiming = false;
        heldDistanceCm = settings.mics[(size_t) slot].distanceCm;

        if (onMicSelected)
            onMicSelected (slot);

        if (onMicGesture)
            onMicGesture (slot, true);

        return;
    }

    if (e.mods.isPopupMenu())
        return;

    const auto slot = roomMicAt (e.position, room, P);

    if (slot >= 0)
    {
        const auto mic = Room::roomMicrophone (room, settings.roomMics[(size_t) slot]).position;
        const auto floorPoint = P.onFloor (e.position);

        drag = Drag::roomMic;
        dragSlot = slot;
        grab = { floorPoint.x - mic.x, floorPoint.y - mic.y };

        if (onRoomMicGesture)
            onRoomMicGesture (slot, true);

        return;
    }

    const auto handle = handleOf (room);
    const auto floorPoint = P.onFloor (e.position);
    const auto onHandle = P.project ({ handle.x, handle.y, 0.0f }).getDistanceFrom (e.position) <= handleHitRadius;

    if (onHandle)
    {
        drag = Drag::turn;

        if (onCabinetGesture)
            onCabinetGesture (true);
    }
    else if (cabinetAt (e.position, room, P))
    {
        drag = Drag::cabinet;
        grab = juce::Point<float> (floorPoint.x, floorPoint.y) - juce::Point<float> (room.positionX, room.positionY);

        if (onCabinetGesture)
            onCabinetGesture (true);
    }
}

void Stage::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! atRest() || e.mods.isPopupMenu())
        return;

    const auto room = placed();
    const auto P = projection();

    // In CLOSE, a double-click away from the microphones steps back out to the room.
    if (mode == Mode::close)
    {
        if (closeMicAt (e.position, room, P) < 0 && onModeRequested)
            onModeRequested (Mode::room);

        return;
    }

    // In ROOM, a double-click on the cabinet asks for the close view. A room microphone is not the
    // cabinet, so a double-click on one does nothing; neither does one on the floor round it.
    if (roomMicAt (e.position, room, P) >= 0)
        return;

    if (cabinetAt (e.position, room, P) && onModeRequested)
        onModeRequested (Mode::close);
}

void Stage::steerAim (juce::Point<float> pointer)
{
    // Like a joystick: across the screen turns the capsule across the baffle, up the screen tips it
    // up. The angles are the parameters' own range.
    const auto moved = pointer - aimFrom;
    const auto angle = juce::jlimit (-60.0f, 60.0f, aimAngleFrom + moved.x * aimDegreesPerPixel);
    const auto elevation = juce::jlimit (-60.0f, 60.0f, aimElevationFrom - moved.y * aimDegreesPerPixel);

    if (onMicAimed)
        onMicAimed (dragSlot, angle, elevation);
}

void Stage::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    // While a microphone is held, the wheel moves it in and out: up towards the cone, down away
    // from it, a centimetre a notch, within the parameter's range.
    if ((drag == Drag::closeMic || drag == Drag::aimMic) && dragSlot >= 0)
    {
        const auto step = (wheel.isReversed ? -1.0f : 1.0f) * wheel.deltaY;
        heldDistanceCm = juce::jlimit (3.0f, 32.0f, heldDistanceCm - step * wheelCentimetresPerUnit);

        if (onMicDistance)
            onMicDistance (dragSlot, heldDistanceCm);

        return;
    }

    juce::Component::mouseWheelMove (e, wheel);
}

void Stage::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none)
        return;

    const auto room = placed();
    const auto P = projection();

    switch (drag)
    {
        case Drag::orbit:
        {
            const auto moved = e.getOffsetFromDragStart().toFloat();
            closeAzimuth = orbitFrom.x - moved.x * orbitDegreesPerPixel;
            closeElevation = juce::jlimit (minElevation, maxElevation, orbitFrom.y + moved.y * orbitDegreesPerPixel);
            repaint();
            break;
        }

        case Drag::aimMic:
        {
            steerAim (e.position);
            break;
        }

        case Drag::closeMic:
        {
            // The right button pressed while the microphone is held steers its aim instead of moving
            // it; let go of it and the microphone follows the pointer again from where it is now.
            if (e.mods.isRightButtonDown())
            {
                if (! aiming)
                {
                    aiming = true;
                    aimFrom = e.position;
                    aimAngleFrom = settings.mics[(size_t) dragSlot].angleDegrees;
                    aimElevationFrom = settings.mics[(size_t) dragSlot].elevationDegrees;
                }

                steerAim (e.position);
                break;
            }

            if (aiming)
            {
                aiming = false;

                const auto pose = poseFor (room, closeCamera (room, viewArea()));
                const auto mic = closeMicPoint (pose, dragSlot);
                const auto hit = P.onPlaneY (e.position, mic.y);
                grabPlaneY = mic.y;
                grab = { hit.x - mic.x, hit.z - mic.z };
            }

            // Back onto the baffle's own axes: the cabinet is level and square while close.
            const auto hit = P.onPlaneY (e.position, grabPlaneY);
            auto x = hit.x - grab.x - room.positionX;
            auto y = (hit.z - grab.y) - 0.5f * layout.heightM;

            x = juce::jlimit (-maxOffsetX, maxOffsetX, x);
            y = juce::jlimit (-maxOffsetY, maxOffsetY, y);

            for (int i = 0; i < layout.count; ++i)
            {
                const auto& driver = layout.drivers[(size_t) i];

                if (std::hypot (x - driver.x, y - driver.y) < snapRadiusM)
                {
                    x = driver.x;
                    y = driver.y;
                }
            }

            if (onMicMoved)
                onMicMoved (dragSlot, x * 100.0f, y * 100.0f);

            break;
        }

        case Drag::roomMic:
        {
            const auto floorPoint = P.onFloor (e.position);
            const auto goal = juce::Point<float> (floorPoint.x, floorPoint.y) - grab;
            const auto fractions = Physics::roomMicFractions (room, goal.x, goal.y);

            if (onRoomMicMoved)
                onRoomMicMoved (dragSlot, fractions.x, fractions.y);

            break;
        }

        case Drag::cabinet:
        {
            const auto floorPoint = P.onFloor (e.position);
            const auto goal = juce::Point<float> (floorPoint.x, floorPoint.y) - grab;

            // The model holds the cabinet off the walls, so the placement that comes back is the
            // nearest place it may stand.
            const auto next = Physics::placementAt (room, goal.x, goal.y, layout.widthM, layout.depthM,
                                                    settings.cabAngleDegrees);

            if (onCabinetMoved)
                onCabinetMoved (next.x, next.y);

            break;
        }

        case Drag::turn:
        {
            // The angle is the bearing of the pointer from the cabinet's centre, measured from
            // the room's +y, which is the yaw the model turns the cabinet to.
            const auto floorPoint = P.onFloor (e.position);
            const auto direction = juce::Point<float> (floorPoint.x, floorPoint.y)
                                 - juce::Point<float> (room.positionX, room.positionY);
            const auto degrees = juce::jlimit (-90.0f, 90.0f,
                                               juce::radiansToDegrees (std::atan2 (direction.x, direction.y)));

            if (onCabinetTurned)
                onCabinetTurned (degrees);

            break;
        }

        case Drag::none:
            break;
    }
}

void Stage::mouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::none)
        return;

    const auto ended = drag;
    const auto slot = dragSlot;
    drag = Drag::none;
    dragSlot = -1;

    switch (ended)
    {
        case Drag::orbit:
            // A right-click that did not turn anything puts the camera back where it started.
            if (! e.mouseWasDraggedSinceMouseDown())
            {
                closeAzimuth = Scene::isoAzimuthDegrees;
                closeElevation = Scene::isoElevationDegrees;
                repaint();
            }

            setMouseCursor (juce::MouseCursor::NormalCursor);
            break;

        case Drag::closeMic:
        case Drag::aimMic:
            aiming = false;

            if (onMicGesture)
                onMicGesture (slot, false);
            break;

        case Drag::roomMic:
            if (onRoomMicGesture)
                onRoomMicGesture (slot, false);
            break;

        case Drag::cabinet:
        case Drag::turn:
            if (onCabinetGesture)
                onCabinetGesture (false);
            break;

        case Drag::none:
            break;
    }
}

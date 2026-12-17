#pragma once

#include "StageArt.h"
#include "StageCamera.h"
#include "dsp/PhysicalCabinet.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

/**
    The stage: the room, the cabinet standing in it, and the microphones, as one scene with a
    camera. CLOSE and ROOM are two places the camera can be, and moving between them is a
    zoom into the cabinet that turns it to face the viewer.

    **What is drawn is the model.** The room is `Physics::roomFor`, the cabinet is placed by
    `Physics::placeCabinet`, the close microphones are the settings' offsets and distances, and
    the room microphones are `Room::roomMicrophone`. The same functions place the sound, so a
    microphone drawn in front of the cone is where the model hears it from.

    **The two places.** In CLOSE the camera keeps a fixed sphere round the cabinet and the space
    in front of it where microphones stand, so the cabinet is centred and stays where it is
    whatever the microphones do, and turning the view (right-drag) turns it round the cabinet
    without zooming. The cabinet is drawn level and at a yaw of zero whatever its pose in the
    room, so the microphones are placed on a baffle that is square to them.
    In ROOM the camera is fitted to the room's eight corners and the cabinet is drawn at its
    placed position, turned by its yaw. The walls and the floor fade out as the camera closes in.
    Moving between the two takes `transitionSeconds`, eased with a smoothstep, and interpolates
    the camera and the yaw together (`Scene::lerp`), so the cabinet turns as the camera arrives.

    The vertical-blank clock runs only while a move is going; a hidden page or a settled camera
    costs nothing.

    Editing is done where the thing is drawn. In CLOSE the microphones are dragged across the
    front of the baffle; in ROOM the cabinet is dragged, turned by its handle, and the room
    microphones are dragged across the floor. Nothing here writes a parameter: each edit is
    reported through a callback and the page writes it.

    **Changing the view.** The stage never changes its own mode. A double-click on the cabinet in
    ROOM, and a double-click anywhere but on a microphone in CLOSE, ask for the other mode through
    `onModeRequested`, and the page calls `setMode`. A right-drag in CLOSE turns the camera round
    the cabinet; a right-click without a drag puts it back.
*/
class Stage : public juce::Component
{
public:
    enum class Mode { close, room };

    Stage();
    ~Stage() override;

    /** Shows `settings` and `layout`, with `selectedSlot` as the microphone being edited. */
    void setState (const PhysicalCabinet::Settings&, const Physics::CabinetLayout&, int selectedSlot);

    /** Moves the camera to CLOSE or ROOM. With `animate`, the move takes `transitionSeconds`;
        without it, it is a cut. */
    void setMode (Mode, bool animate);
    Mode getMode() const noexcept { return mode; }

    /** How far the move has got, eased: 0 at CLOSE, 1 at ROOM. */
    float getEased() const noexcept;

    /** Advances the move to `seconds` on the monotonic clock. The vertical-blank attachment
        calls this while it runs; a test calls it to step through a move by hand. */
    void advance (double seconds);

    /** How long a move between the two places takes, seconds. */
    static constexpr double transitionSeconds = 0.45;

    std::function<void (int slot)> onMicSelected;
    std::function<void (int slot, bool begin)> onMicGesture;
    std::function<void (int slot, float xCm, float yCm)> onMicMoved;

    /** A held microphone's distance, changed with the wheel, in centimetres. */
    std::function<void (int slot, float distanceCm)> onMicDistance;

    /** A microphone aimed with the right button, like a joystick: the angle across the baffle and
        the elevation, in degrees. */
    std::function<void (int slot, float angleDegrees, float elevationDegrees)> onMicAimed;
    std::function<void (int slot, bool begin)> onRoomMicGesture;
    std::function<void (int slot, float fractionX, float fractionY)> onRoomMicMoved;
    std::function<void (bool begin)> onCabinetGesture;
    std::function<void (float cabX, float cabY)> onCabinetMoved;
    std::function<void (float degrees)> onCabinetTurned;

    /** Asks for a view: CLOSE when the cabinet is double-clicked in ROOM, ROOM when CLOSE is
        double-clicked away from the microphones. The stage does not change its own mode for
        either; the page answers with `setMode`. */
    std::function<void (Mode)> onModeRequested;

    /** Called whenever the move changes, with its eased position, so the page can bring its
        side panel in and out with it. */
    std::function<void (float eased)> onMove;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

    /** Where close microphone `slot` is drawn now, in this component's pixels, at rest in CLOSE. */
    juce::Point<float> micScreenPosition (int slot) const;

    /** Where the middle of the cabinet is drawn now, in this component's pixels. */
    juce::Point<float> cabinetScreenPosition() const;

    /** The cabinet's bounds as drawn now, in this component's pixels. */
    juce::Rectangle<float> cabinetScreenBounds() const;

    /** The CLOSE camera's direction, degrees: where a right-drag has turned it. */
    float getCloseAzimuth() const noexcept { return closeAzimuth; }
    float getCloseElevation() const noexcept { return closeElevation; }

    /** The pane's size in the design, which the page lays it out at. */
    static constexpr int designWidth = 434, designHeight = 560;

private:
    /** The camera at the two ends of a move, and the one it is at now. */
    Scene::Camera closeCamera (const Physics::RoomSpec&, juce::Rectangle<float> area) const;
    Scene::Camera roomCamera (const Physics::RoomSpec&, juce::Rectangle<float> area) const;
    Scene::Camera cameraNow() const;
    Scene::Projection projection() const;
    juce::Rectangle<float> viewArea() const;

    /** The room the cabinet stands in, with the cabinet placed in it as the settings say. */
    Physics::RoomSpec placed() const;

    /** The cabinet's pose as the camera draws it: its place in the room, and the yaw and lean
        the camera gives it. */
    StageArt::Pose poseFor (const Physics::RoomSpec&, const Scene::Camera&) const;

    /** A close microphone as it is drawn on a cabinet in `pose`. */
    StageArt::MicGlyph closeGlyph (const StageArt::Pose&, int slot) const;

    /** Where a close microphone's capsule is, the way its axis points, where it stands on the
        cloth (its footprint) and where its axis meets the cloth (where its aim lands). */
    Scene::Point closeMicPoint (const StageArt::Pose&, int slot) const;
    Scene::Point closeMicAxis (const StageArt::Pose&, int slot) const;
    Scene::Point closeFootprint (const StageArt::Pose&, int slot) const;
    Scene::Point closeAimLanding (const StageArt::Pose&, int slot) const;
    int closeMicAt (juce::Point<float>, const Physics::RoomSpec&, const Scene::Projection&) const;
    int roomMicAt (juce::Point<float>, const Physics::RoomSpec&, const Scene::Projection&) const;
    bool cabinetAt (juce::Point<float> screen, const Physics::RoomSpec&, const Scene::Projection&) const;
    juce::Point<float> handleOf (const Physics::RoomSpec&) const;
    int roomMicCount() const noexcept;

    /** Whether the move has landed: the camera is at one of the two places, not between them. */
    bool atRest() const noexcept { return juce::exactlyEqual (progress, target); }

    /** The room microphones on the side of the cabinet `behindCabinet` names, so the cabinet can be
        drawn between the two passes and cover the ones behind it. */
    /** Steers the held microphone's aim from where the steering started to `pointer`. */
    void steerAim (juce::Point<float> pointer);

    void drawRoomMics (juce::Graphics&, const Physics::RoomSpec&, const Scene::Projection&, float alpha,
                       bool behindCabinet, float cabinetDepth);
    void drawCloseMics (juce::Graphics&, const StageArt::Pose&, const Scene::Projection&, float closeAmount, bool rearSide);
    void drawHandle (juce::Graphics&, const Physics::RoomSpec&, const Scene::Projection&, float alpha);

    void updateAnimation();
    void scheduleAnimationUpdate();

    PhysicalCabinet::Settings settings;
    Physics::CabinetLayout layout;
    int selectedMic = 0;

    Mode mode = Mode::close;

    /** The move: `progress` runs from 0 (CLOSE) to 1 (ROOM) and `target` is where it is going. */
    float progress = 0.0f, target = 0.0f;
    double lastStep = -1.0;
    std::unique_ptr<juce::VBlankAttachment> frames;

    /** Where the CLOSE camera looks from. Turned by a right-drag; back to the isometric angles by
        a right-click, and whenever the view comes back to CLOSE. */
    float closeAzimuth = Scene::isoAzimuthDegrees;
    float closeElevation = Scene::isoElevationDegrees;
    juce::Point<float> orbitFrom;

    enum class Drag { none, cabinet, turn, closeMic, aimMic, roomMic, orbit };
    Drag drag = Drag::none;

    /** A held microphone's aim, while the right button steers it: where the steering started on
        the screen and the angles it started from. `aiming` is set while it is being steered during a
        left-button hold, so the position stops following the pointer until the right button lets go. */
    juce::Point<float> aimFrom;
    float aimAngleFrom = 0.0f, aimElevationFrom = 0.0f;
    bool aiming = false;

    /** The held microphone's distance as the wheel has set it, so a quick run of wheel steps adds up
        rather than each starting from a parameter that has not caught up. */
    float heldDistanceCm = 7.0f;
    int dragSlot = -1;
    juce::Point<float> grab;
    float grabPlaneY = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Stage)
};

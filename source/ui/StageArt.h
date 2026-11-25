#pragma once

#include "StageCamera.h"
#include "physics/CabinetLayout.h"
#include "physics/Microphones.h"
#include "physics/Rooms.h"

#include <juce_graphics/juce_graphics.h>

#include <vector>

/**
    What the stage is drawn with: the cabinet, the microphones and their stands, and the room's
    surfaces. Each is drawn through a `Scene::Projection`, so the same code serves the close view
    and the room view at any scale and from any direction the camera is turned to.

    **Which surfaces show is decided from their normals**, against the direction to the viewer
    the projection gives, not from a view the code assumes. The cabinet is a box, so its faces
    that are turned to the camera never overlap one another and are drawn in any order.

    **The microphones are diagrams, not portraits.** A capsule is a ball, round on the screen
    from any angle, with its family's mark on it; a stem runs back from it along the
    microphone's axis, which is what shows the way it points. Where it stands is drawn as a line
    back to its footprint on the cloth, so its depth reads as a length and its X and Y as where
    that line lands.

    Nothing here knows about a component or a parameter. The geometry is given and the colours
    are the theme's, read at paint time, so a theme change reaches the next paint.
*/
namespace StageArt
{
    /** A cabinet's pose: the centre of its footprint on the floor, the way its front faces, how
        far it is leaned back, and half its depth, which is where it pivots when it leans: on
        the bottom edge of its back, as a cabinet on a tilt-back stand does. */
    struct Pose
    {
        float centreX = 0.0f;
        float centreY = 0.0f;
        float yawDegrees = 0.0f;
        float tiltDegrees = 0.0f;
        float halfDepth = 0.18f;
    };

    /** The cabinet's front and its right-hand side on the floor, for a yaw in degrees. The same
        axes the model turns the cabinet to (see Room.cpp). */
    juce::Point<float> frontOf (float yawDegrees) noexcept;
    juce::Point<float> rightOf (float yawDegrees) noexcept;

    /** The cabinet's own three axes in the room, lean included: out of its front, to its right,
        and up its face. */
    Scene::Point frontAxis (const Pose&) noexcept;
    Scene::Point rightAxis (const Pose&) noexcept;
    Scene::Point upAxis (const Pose&) noexcept;

    /** A point on the cabinet: `across` along its width, `along` out of its front and `up` from
        the floor, measured on the cabinet, and placed in the room by its pose. */
    Scene::Point cabinetPoint (const Pose&, float across, float along, float up) noexcept;

    /** The cabinet's corners and its handle, for the camera to frame and the pointer to find. */
    void cabinetExtent (const Pose&, const Physics::CabinetLayout&, std::vector<Scene::Point>& out);

    /** The cabinet, with its back taken off when `backOpen` says so -- as much of it as the layout's
        openness -- and its panels `boardM` thick where a cut shows them. */
    void drawCabinet (juce::Graphics&, const Pose&, const Physics::CabinetLayout&, const Scene::Projection&,
                      bool backOpen, float boardM = 0.018f);

    /** A microphone as it is drawn: its capsule, the way its axis points, and its badge. */
    struct MicGlyph
    {
        /** The capsule, in room metres. */
        Scene::Point head;

        /** The microphone's axis as a unit vector, from the capsule towards the source. The stem
            runs back from the capsule, away from the source. */
        Scene::Point aim;

        /** An index into `Physics::mics`: its family decides the mark in the capsule. */
        int model = 0;

        /** What the badge says: a number for a close microphone, a letter for a room one. */
        juce::String label;

        /** The accent capsule and accent badge, for the microphone being edited. */
        bool selected = false;

        /** How much larger than life the glyph is drawn: the room's microphones are drawn larger
            so they read at room scale. */
        float enlarge = 1.0f;

        float alpha = 1.0f;
    };

    /** Draws the microphone: its stem along its axis, its capsule, the family's mark, and its badge. */
    void drawMicrophone (juce::Graphics&, const Scene::Projection&, const MicGlyph&);

    /** Where a close microphone stands, drawn on the cloth: a line from the capsule straight back
        to its footprint, and a square mark there, drawn in the cloth's plane. `right` and `up` are
        that plane's two directions. The line's length is the microphone's depth and the mark is
        its X and Y. */
    void drawFootprint (juce::Graphics&, const Scene::Projection&, Scene::Point head, Scene::Point foot,
                        Scene::Point right, Scene::Point up, bool selected, float alpha);

    /** The aim of a close microphone turned off the square: a dotted line from its capsule along
        its axis to `landing`, where the axis meets the cloth, and a cross drawn in that plane. */
    void drawAim (juce::Graphics&, const Scene::Projection&, Scene::Point head, Scene::Point landing,
                  Scene::Point right, Scene::Point up, bool selected, float alpha);

    /** A room microphone's stand: a pole on the floor under the capsule, an arm out to the
        stem, and a tripod at the foot of the pole. */
    void drawStand (juce::Graphics&, const Scene::Projection&, Scene::Point head, Scene::Point aim, float alpha);

    /** The room's surfaces that face the camera -- walls and floor -- with the floor's planks, the
        skirting, and the absorbers the damping control stands for: the more damping, the more of
        the walls are covered. */
    void drawRoomSurfaces (juce::Graphics&, const Physics::RoomSpec&, const Scene::Projection&,
                           float damping, float alpha);

    /** A square badge with a label in it, for numbering a microphone. */
    void drawBadge (juce::Graphics&, juce::Point<float> centre, const juce::String& label, bool selected, float alpha);

    /** A dashed line of `on` pixels and gaps of `off`, one pixel wide. */
    juce::Path dashedLine (juce::Point<float> from, juce::Point<float> to, float on = 2.0f, float off = 2.0f);

    inline juce::Colour fade (juce::Colour colour, float alpha) noexcept
    {
        return colour.withMultipliedAlpha (juce::jlimit (0.0f, 1.0f, alpha));
    }

    /** The model a room's microphones are drawn as: a condenser, which is what a room is recorded
        with. It is the look, not one of the close microphones' models. */
    inline constexpr int roomMicModel = 2;

    /** How much larger the room's microphones are drawn than the close ones, so they read at
        room scale. */
    inline constexpr float roomMicEnlarge = 2.4f;
}

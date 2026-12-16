#pragma once

#include "dsp/Room.h"

#include <juce_graphics/juce_graphics.h>

#include <vector>

/**
    The stage's camera: where it looks from, what point of the room the view is centred on,
    how many pixels a metre is, and how the cabinet is posed in the picture.

    **The projection is orthographic, from any direction.** The camera stands at an azimuth
    round the vertical and an elevation above the floor. At the default -- 45 degrees round
    and 35.26 up, the isometric angles -- it is exactly the projection the room has always
    been drawn in: the room's x and y axes run down the screen at 30 degrees either side of
    the vertical and z is straight up. Turning the camera is what right-dragging the close
    view does, so the cabinet and its microphones can be looked at from the side or from
    above when a microphone's depth or angle is what needs seeing.

    Orthographic means there is no perspective to invert: a screen point is a line through
    the room along the view direction, and a drag is taken back into the room by meeting that
    line with a plane -- the floor, or the plane a microphone stands in.

    Nothing here knows about a component, so the camera and its inverses are tested on their
    own (tests/StageCameraTests.cpp).
*/
namespace Scene
{
    using Point = Room::Point3;

    /** The isometric view's direction: where the camera stands when nobody has turned it. */
    inline constexpr float isoAzimuthDegrees = 45.0f;
    inline constexpr float isoElevationDegrees = 35.264389f;

    struct Camera
    {
        /** The room point at the centre of the view, metres. */
        Point focus;

        /** Pixels per metre. */
        float scale = 100.0f;

        /** The pose the cabinet is drawn at, degrees. In the room these are the cabinet's own
            yaw and lean; close up they are zero, the front turned to the viewer and standing
            level, so the microphones are placed on a baffle that is square to them. */
        float yawDegrees = 0.0f;
        float tiltDegrees = 0.0f;

        /** Where the camera looks from: round the vertical from the room's +x towards -y, and
            up from the floor. */
        float azimuthDegrees = isoAzimuthDegrees;
        float elevationDegrees = isoElevationDegrees;
    };

    /** The camera a move of `t` between `from` (0) and `to` (1) is at. The ends are returned
        exactly, so the views at rest are the cameras they were made from. The scale is
        interpolated in its logarithm, so a zoom reads as steady rather than as a rush at the
        far end; the azimuth goes the short way round; everything else is a straight line. */
    Camera lerp (const Camera& from, const Camera& to, float t) noexcept;

    /** The projection a camera makes into a view whose centre is `viewCentre`, in pixels. */
    class Projection
    {
    public:
        Projection (const Camera& camera, juce::Point<float> viewCentre) noexcept;

        /** Where a room point is on the screen. */
        juce::Point<float> project (Point) const noexcept;

        /** The point drawn at `screen` that lies on the plane `normal . p = offset`. A plane
            seen edge-on has no such point; the nearest the line comes is returned instead,
            which is the point at the focus's depth. */
        Point onPlane (juce::Point<float> screen, Point normal, float offset) const noexcept;

        /** The point on the plane y = `y` that is drawn at `screen`. */
        Point onPlaneY (juce::Point<float> screen, float y) const noexcept;

        /** The point on the floor, z = 0, that is drawn at `screen`. */
        Point onFloor (juce::Point<float> screen) const noexcept;

        /** The unit vector from the room towards the camera. A surface whose outward normal
            has a positive dot product with it faces the viewer. */
        Point toViewer() const noexcept { return d; }

        /** How far towards the viewer a point is, metres: larger is nearer. */
        float depthOf (Point p) const noexcept { return p.x * d.x + p.y * d.y + p.z * d.z; }

        /** Whether a surface with outward normal `n` is turned to the viewer. */
        bool faces (Point n) const noexcept { return depthOf (n) > 0.0f; }

        /** How many pixels a metre is across the screen, whichever way the camera looks: the
            size a round thing is drawn at so that turning the camera does not squash it. */
        float pixelsPerMetre() const noexcept { return pixels; }

    private:
        juce::Point<float> centre;
        Point focus;

        /** Pixels per metre along the screen axes, the isometric factor included. */
        float pixels = 100.0f;

        /** The screen's right and down directions in the room, and the direction to the viewer. */
        Point r, u, d;
    };

    /** The largest scale at which the box from `low` to `high` fits inside `area`, pixels
        per metre, as the camera at `azimuth`/`elevation` sees it: the screen's bounding box of
        the box is what has to fit. */
    float fitScale (Point low, Point high, juce::Rectangle<float> area,
                    float azimuthDegrees = isoAzimuthDegrees, float elevationDegrees = isoElevationDegrees) noexcept;

    /** The camera that puts the points round the middle of `area` and fits them to it, for a
        camera at `azimuth`/`elevation`. The centre is the middle of the points' projected
        bounding box, not of any one of them. The focus is placed on the plane y = `focusY`
        where the view allows it; any point along the view line projects the same. */
    Camera frame (const std::vector<Point>& points, juce::Rectangle<float> area, float focusY, float yawDegrees,
                  float azimuthDegrees = isoAzimuthDegrees, float elevationDegrees = isoElevationDegrees);

    /** The camera that keeps a sphere of `radius` round `centre` in `area`, from any direction.
        The scale and the centre do not change as the camera turns, which is what makes turning
        the view round a cabinet look like turning the cabinet, not like zooming. */
    Camera orbit (Point centre, float radius, juce::Rectangle<float> area,
                  float azimuthDegrees, float elevationDegrees) noexcept;

    /** The bounding box of `points` as `projection` draws them, in pixels. */
    juce::Rectangle<float> screenBounds (const std::vector<Point>& points, const Projection& projection);
}

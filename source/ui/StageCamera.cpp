#include "StageCamera.h"

#include <cmath>

namespace Scene
{
    namespace
    {
        /** How many screen units a metre is along the screen's axes at a scale of one. The
            isometric drawing the room was first drawn in stretched an orthographic view by the
            square root of one and a half -- that is what makes a room axis run at exactly
            cos 30 across the screen per metre -- and keeping the factor keeps every picture
            drawn before the camera could turn where it was. */
        const float isoStretch = std::sqrt (1.5f);

        float dot (Point a, Point b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }

        Point add (Point a, Point b, float k) noexcept { return { a.x + b.x * k, a.y + b.y * k, a.z + b.z * k }; }

        /** The screen's right and down directions in the room, and the direction to the viewer,
            for a camera at `azimuth` round the vertical and `elevation` above the floor. */
        struct Basis
        {
            Point r, u, d;
        };

        Basis basisFor (float azimuthDegrees, float elevationDegrees) noexcept
        {
            const auto a = juce::degreesToRadians (azimuthDegrees);
            const auto e = juce::degreesToRadians (elevationDegrees);
            const auto sa = std::sin (a), ca = std::cos (a), se = std::sin (e), ce = std::cos (e);

            return { { ca, -sa, 0.0f },
                     { sa * se, ca * se, -ce },
                     { sa * ce, ca * ce, se } };
        }

        /** The box `points` make on the screen's two axes, metres, before scale and centre. */
        juce::Rectangle<float> extentOn (const std::vector<Point>& points, const Basis& basis) noexcept
        {
            auto minimum = juce::Point<float> (1.0e9f, 1.0e9f);
            auto maximum = juce::Point<float> (-1.0e9f, -1.0e9f);

            for (const auto& point : points)
            {
                const auto p = juce::Point<float> (dot (point, basis.r), dot (point, basis.u));
                minimum = { juce::jmin (minimum.x, p.x), juce::jmin (minimum.y, p.y) };
                maximum = { juce::jmax (maximum.x, p.x), juce::jmax (maximum.y, p.y) };
            }

            return juce::Rectangle<float>::leftTopRightBottom (minimum.x, minimum.y, maximum.x, maximum.y);
        }
    }

    Camera lerp (const Camera& from, const Camera& to, float t) noexcept
    {
        if (t <= 0.0f)
            return from;

        if (t >= 1.0f)
            return to;

        const auto line = [t] (float a, float b) { return a + (b - a) * t; };

        Camera out;
        out.focus = { line (from.focus.x, to.focus.x), line (from.focus.y, to.focus.y), line (from.focus.z, to.focus.z) };

        // Both scales are positive, so their logarithms exist. Interpolating the logarithm is
        // what makes equal steps of t look like equal steps of zoom.
        out.scale = std::exp (std::log (from.scale) * (1.0f - t) + std::log (to.scale) * t);
        out.yawDegrees = line (from.yawDegrees, to.yawDegrees);
        out.tiltDegrees = line (from.tiltDegrees, to.tiltDegrees);

        // A camera turned three quarters of the way round comes back the short way, not the long.
        const auto turn = std::remainder (to.azimuthDegrees - from.azimuthDegrees, 360.0f);
        out.azimuthDegrees = from.azimuthDegrees + turn * t;
        out.elevationDegrees = line (from.elevationDegrees, to.elevationDegrees);
        return out;
    }

    Projection::Projection (const Camera& camera, juce::Point<float> viewCentre) noexcept
        : centre (viewCentre),
          focus (camera.focus),
          pixels (camera.scale * isoStretch)
    {
        const auto basis = basisFor (camera.azimuthDegrees, camera.elevationDegrees);
        r = basis.r;
        u = basis.u;
        d = basis.d;
    }

    juce::Point<float> Projection::project (Point p) const noexcept
    {
        const Point q { p.x - focus.x, p.y - focus.y, p.z - focus.z };
        return centre + juce::Point<float> (dot (q, r), dot (q, u)) * pixels;
    }

    Point Projection::onPlane (juce::Point<float> screen, Point normal, float offset) const noexcept
    {
        // The screen point is a line through the room along the view direction. Its point at the
        // focus's depth is found by undoing the projection on the two screen axes; the line is
        // then followed towards or away from the viewer until it meets the plane.
        const auto s = (screen - centre) / pixels;
        const auto onLine = add (add (focus, r, s.x), u, s.y);
        const auto along = dot (normal, d);

        if (std::abs (along) < 1.0e-5f)
            return onLine;

        return add (onLine, d, (offset - dot (normal, onLine)) / along);
    }

    Point Projection::onPlaneY (juce::Point<float> screen, float y) const noexcept
    {
        return onPlane (screen, { 0.0f, 1.0f, 0.0f }, y);
    }

    Point Projection::onFloor (juce::Point<float> screen) const noexcept
    {
        return onPlane (screen, { 0.0f, 0.0f, 1.0f }, 0.0f);
    }

    float fitScale (Point low, Point high, juce::Rectangle<float> area, float azimuthDegrees, float elevationDegrees) noexcept
    {
        std::vector<Point> corners;

        for (const auto x : { low.x, high.x })
            for (const auto y : { low.y, high.y })
                for (const auto z : { low.z, high.z })
                    corners.push_back ({ x, y, z });

        const auto box = extentOn (corners, basisFor (azimuthDegrees, elevationDegrees));
        const auto width = juce::jmax (1.0e-4f, box.getWidth() * isoStretch);
        const auto height = juce::jmax (1.0e-4f, box.getHeight() * isoStretch);

        return juce::jmin (area.getWidth() / width, area.getHeight() / height);
    }

    Camera frame (const std::vector<Point>& points, juce::Rectangle<float> area, float focusY, float yawDegrees,
                  float azimuthDegrees, float elevationDegrees)
    {
        Camera camera;
        camera.yawDegrees = yawDegrees;
        camera.azimuthDegrees = azimuthDegrees;
        camera.elevationDegrees = elevationDegrees;
        camera.focus = { 0.0f, focusY, 0.0f };

        if (points.empty())
            return camera;

        const auto basis = basisFor (azimuthDegrees, elevationDegrees);
        const auto box = extentOn (points, basis);
        const auto middle = box.getCentre();

        // The focus is a point whose screen position is the middle of the box. Any point on its
        // view line will do; the one on the plane y = focusY is taken where the view crosses it.
        auto focus = add (add (Point { 0.0f, 0.0f, 0.0f }, basis.r, middle.x), basis.u, middle.y);

        if (std::abs (basis.d.y) > 1.0e-4f)
            focus = add (focus, basis.d, (focusY - focus.y) / basis.d.y);

        camera.focus = focus;
        camera.scale = juce::jmin (area.getWidth() / juce::jmax (1.0e-4f, box.getWidth() * isoStretch),
                                   area.getHeight() / juce::jmax (1.0e-4f, box.getHeight() * isoStretch));
        return camera;
    }

    Camera orbit (Point centre, float radius, juce::Rectangle<float> area,
                  float azimuthDegrees, float elevationDegrees) noexcept
    {
        Camera camera;
        camera.focus = centre;
        camera.azimuthDegrees = azimuthDegrees;
        camera.elevationDegrees = elevationDegrees;
        camera.scale = juce::jmin (area.getWidth(), area.getHeight())
                     / juce::jmax (1.0e-4f, 2.0f * radius * isoStretch);
        return camera;
    }

    juce::Rectangle<float> screenBounds (const std::vector<Point>& points, const Projection& projection)
    {
        if (points.empty())
            return {};

        auto minimum = juce::Point<float> (1.0e9f, 1.0e9f);
        auto maximum = juce::Point<float> (-1.0e9f, -1.0e9f);

        for (const auto& point : points)
        {
            const auto p = projection.project (point);
            minimum = { juce::jmin (minimum.x, p.x), juce::jmin (minimum.y, p.y) };
            maximum = { juce::jmax (maximum.x, p.x), juce::jmax (maximum.y, p.y) };
        }

        return juce::Rectangle<float>::leftTopRightBottom (minimum.x, minimum.y, maximum.x, maximum.y);
    }
}

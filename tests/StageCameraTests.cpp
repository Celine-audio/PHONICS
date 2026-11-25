#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <ui/StageCamera.h>

#include <cmath>

/*
    The stage's camera and its inverses. The stage is drawn through `Scene::Projection`, and
    the drags on it are taken back into the room through its two inverses, so these cases are
    what keeps a microphone where it was grabbed: a projection that does not invert to the
    point it came from would move everything the user drags by the error.
*/

namespace
{
    Scene::Camera camera (float fx, float fy, float fz, float scale, float yaw)
    {
        Scene::Camera c;
        c.focus = { fx, fy, fz };
        c.scale = scale;
        c.yawDegrees = yaw;
        return c;
    }
}

TEST_CASE ("A moving camera is exactly the cameras it moves between at its ends", "[stage]")
{
    const auto from = camera (0.5f, 1.2f, 0.4f, 120.0f, 0.0f);
    const auto to = camera (2.0f, 2.5f, 0.9f, 310.0f, -30.0f);

    const auto start = Scene::lerp (from, to, 0.0f);
    const auto end = Scene::lerp (from, to, 1.0f);

    REQUIRE (juce::exactlyEqual (start.focus.x, from.focus.x));
    REQUIRE (juce::exactlyEqual (start.focus.y, from.focus.y));
    REQUIRE (juce::exactlyEqual (start.focus.z, from.focus.z));
    REQUIRE (juce::exactlyEqual (start.scale, from.scale));
    REQUIRE (juce::exactlyEqual (start.yawDegrees, from.yawDegrees));

    REQUIRE (juce::exactlyEqual (end.focus.x, to.focus.x));
    REQUIRE (juce::exactlyEqual (end.focus.y, to.focus.y));
    REQUIRE (juce::exactlyEqual (end.focus.z, to.focus.z));
    REQUIRE (juce::exactlyEqual (end.scale, to.scale));
    REQUIRE (juce::exactlyEqual (end.yawDegrees, to.yawDegrees));
}

TEST_CASE ("A moving camera's yaw interpolates in a straight line", "[stage]")
{
    const auto from = camera (0.0f, 0.0f, 0.0f, 100.0f, 60.0f);
    const auto to = camera (0.0f, 0.0f, 0.0f, 100.0f, -30.0f);

    for (int step = 0; step <= 10; ++step)
    {
        const auto t = (float) step / 10.0f;
        const auto mid = Scene::lerp (from, to, t);

        INFO ("t " << t);
        REQUIRE_THAT (mid.yawDegrees, Catch::Matchers::WithinAbs (60.0 + (-30.0 - 60.0) * t, 1.0e-4));
    }

    // Halfway round is halfway through the yaw, and the scale is the geometric mean of the two.
    const auto halfway = Scene::lerp (from, to, 0.5f);
    REQUIRE_THAT (halfway.yawDegrees, Catch::Matchers::WithinAbs (15.0, 1.0e-4));

    const auto a = camera (0.0f, 0.0f, 0.0f, 50.0f, 0.0f);
    const auto b = camera (0.0f, 0.0f, 0.0f, 200.0f, 0.0f);
    REQUIRE_THAT (Scene::lerp (a, b, 0.5f).scale, Catch::Matchers::WithinAbs (100.0, 1.0e-3));
}

TEST_CASE ("A point on a plane parallel to the baffle is found again from the screen", "[stage]")
{
    const auto viewCentre = juce::Point<float> (220.0f, 290.0f);

    for (const auto scale : { 60.0f, 310.0f })
        for (const auto focusY : { -0.4f, 0.0f, 1.3f })
        {
            const auto view = camera (1.1f, focusY, 0.6f, scale, 24.0f);
            const Scene::Projection projection (view, viewCentre);

            for (const auto planeY : { focusY - 0.5f, focusY, focusY + 0.7f })
                for (const auto x : { -0.4f, 0.0f, 0.37f })
                    for (const auto z : { 0.0f, 0.2f, 1.1f })
                    {
                        const Scene::Point point { x, planeY, z };
                        const auto screen = projection.project (point);
                        const auto back = projection.onPlaneY (screen, planeY);

                        INFO ("scale " << scale << " plane " << planeY << " x " << x << " z " << z);
                        REQUIRE_THAT (back.x, Catch::Matchers::WithinAbs (x, 1.0e-3));
                        REQUIRE_THAT (back.y, Catch::Matchers::WithinAbs (planeY, 1.0e-6));
                        REQUIRE_THAT (back.z, Catch::Matchers::WithinAbs (z, 1.0e-3));
                    }
        }
}

TEST_CASE ("A point on the floor is found again from the screen", "[stage]")
{
    const auto viewCentre = juce::Point<float> (220.0f, 290.0f);

    for (const auto scale : { 60.0f, 310.0f })
        for (const auto yaw : { 0.0f, 30.0f, -60.0f })
        {
            const auto view = camera (2.2f, 2.6f, 1.2f, scale, yaw);
            const Scene::Projection projection (view, viewCentre);

            for (const auto x : { 0.1f, 2.2f, 4.5f })
                for (const auto y : { 0.2f, 2.6f, 5.0f })
                {
                    const Scene::Point point { x, y, 0.0f };
                    const auto back = projection.onFloor (projection.project (point));

                    INFO ("scale " << scale << " yaw " << yaw << " x " << x << " y " << y);
                    REQUIRE_THAT (back.x, Catch::Matchers::WithinAbs (x, 1.0e-3));
                    REQUIRE_THAT (back.y, Catch::Matchers::WithinAbs (y, 1.0e-3));
                    REQUIRE_THAT (back.z, Catch::Matchers::WithinAbs (0.0, 1.0e-6));
                }
        }
}

TEST_CASE ("The focus is at the centre of the view", "[stage]")
{
    const auto viewCentre = juce::Point<float> (200.0f, 150.0f);
    const auto view = camera (1.5f, 2.0f, 0.7f, 90.0f, 0.0f);
    const Scene::Projection projection (view, viewCentre);

    const auto centre = projection.project (view.focus);
    REQUIRE_THAT (centre.x, Catch::Matchers::WithinAbs (viewCentre.x, 1.0e-3));
    REQUIRE_THAT (centre.y, Catch::Matchers::WithinAbs (viewCentre.y, 1.0e-3));
}

TEST_CASE ("A room is fitted to a view so every corner is inside it", "[stage]")
{
    const juce::Rectangle<float> area (22.0f, 30.0f, 390.0f, 516.0f);
    const Scene::Point low { 0.0f, 0.0f, 0.0f };
    const Scene::Point high { 4.6f, 5.3f, 2.7f };

    const auto scale = Scene::fitScale (low, high, area);

    Scene::Camera view;
    view.focus = { 2.3f, 2.65f, 1.35f };
    view.scale = scale;

    const Scene::Projection projection (view, area.getCentre());

    auto inside = 0;
    auto touching = 0;

    for (const auto x : { low.x, high.x })
        for (const auto y : { low.y, high.y })
            for (const auto z : { low.z, high.z })
            {
                const auto p = projection.project ({ x, y, z });

                if (area.expanded (0.01f).contains (p))
                    ++inside;

                // At least one corner reaches each side of the fit, so it is the largest one.
                if (std::abs (p.x - area.getX()) < 0.5f || std::abs (p.x - area.getRight()) < 0.5f
                    || std::abs (p.y - area.getY()) < 0.5f || std::abs (p.y - area.getBottom()) < 0.5f)
                    ++touching;
            }

    REQUIRE (inside == 8);
    REQUIRE (touching >= 2);
}

TEST_CASE ("A framed box is centred on the view by its projected bounds, and fits inside it", "[stage]")
{
    const juce::Rectangle<float> area (22.0f, 30.0f, 672.0f, 386.0f);

    // A box with a point standing well out from one side, as a microphone does: the centre is
    // the middle of the points, not of the baffle.
    const std::vector<Scene::Point> points {
        { 0.00f, 0.00f, 0.00f }, { 0.78f, 0.00f, 0.00f }, { 0.00f, 0.36f, 0.00f }, { 0.78f, 0.36f, 0.00f },
        { 0.00f, 0.00f, 0.78f }, { 0.78f, 0.00f, 0.78f }, { 0.00f, 0.36f, 0.78f }, { 0.78f, 0.36f, 0.78f },
        { -0.22f, 0.52f, 0.60f }
    };

    for (const auto yaw : { 0.0f, 30.0f })
    {
        const auto view = Scene::frame (points, area, 0.36f, yaw);
        const Scene::Projection projection (view, area.getCentre());
        const auto bounds = Scene::screenBounds (points, projection);

        INFO ("yaw " << yaw);
        REQUIRE_THAT (bounds.getCentreX(), Catch::Matchers::WithinAbs (area.getCentreX(), 2.0));
        REQUIRE_THAT (bounds.getCentreY(), Catch::Matchers::WithinAbs (area.getCentreY(), 2.0));
        REQUIRE (area.expanded (0.5f).contains (bounds));

        // The scale is the largest that fits, so one side of the box reaches the area's edge.
        const auto touches = std::abs (bounds.getX() - area.getX()) < 1.0f || std::abs (bounds.getRight() - area.getRight()) < 1.0f
                          || std::abs (bounds.getY() - area.getY()) < 1.0f || std::abs (bounds.getBottom() - area.getBottom()) < 1.0f;
        REQUIRE (touches);
    }
}

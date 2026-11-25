#include "StageArt.h"

#include "Style.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

using namespace Ui;

namespace StageArt
{
    namespace
    {
        using P2 = juce::Point<float>;
        using V3 = Scene::Point;

        /** How far in from the cabinet's edge the baffle's recess is, metres: the lip of the frame. */
        constexpr float frameM = 0.03f;

        /** The corner protectors: how far along each edge from the corner they reach, metres. */
        constexpr float cornerCapM = 0.04f;

        /** The strap handle: how high its arch stands over the top, and how wide the strap is. */
        constexpr float strapRiseM = 0.035f;
        constexpr float strapHalfWidthM = 0.014f;

        /** The spacing of the cloth's threads, metres. */
        constexpr float clothWeaveM = 0.012f;

        /** The logo plate, metres: wide enough to read as a plate, not as a label. */
        constexpr float logoHalfWidthM = 0.045f;

        /** A baffle narrower than this on the screen is drawn without its fine detail. */
        constexpr float detailMinPx = 150.0f;

        constexpr int coneSegments = 40;

        /** A close microphone's capsule and stem, life size, metres. Drawn as a diagram, so these
            are the sizes that read, not a particular microphone's. */
        constexpr float stemLengthM = 0.15f;

        /** The marks on the cloth: half the footprint square and half the aim's cross, metres. */
        constexpr float footprintHalfM = 0.011f;
        constexpr float crossHalfM = 0.016f;

        /** How far the three feet of a room microphone's stand stand from its pole, and how high
            its tripod is joined to the pole, metres. */
        constexpr float standLegM = 0.2f;
        constexpr float standHubM = 0.25f;

        /** The absorbers on the walls: a panel's size, how thick it stands off the wall, and the
            pitch they are hung at, metres. */
        constexpr float absorberSideM = 0.6f;
        constexpr float absorberDepthM = 0.07f;
        constexpr float absorberPitchM = 0.95f;

        V3 add (V3 p, V3 d, float k) noexcept { return { p.x + d.x * k, p.y + d.y * k, p.z + d.z * k }; }
        V3 scaled (V3 d, float k) noexcept { return { d.x * k, d.y * k, d.z * k }; }
        float dot (V3 a, V3 b) noexcept { return a.x * b.x + a.y * b.y + a.z * b.z; }

        V3 cross (V3 a, V3 b) noexcept
        {
            return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
        }

        V3 unitOf (V3 p) noexcept
        {
            const auto length = std::sqrt (dot (p, p));
            return length > 1.0e-6f ? scaled (p, 1.0f / length) : V3 { 0.0f, 0.0f, 1.0f };
        }

        juce::Path quad (P2 a, P2 b, P2 c, P2 d)
        {
            juce::Path p;
            p.startNewSubPath (a);
            p.lineTo (b);
            p.lineTo (c);
            p.lineTo (d);
            p.closeSubPath();
            return p;
        }

        juce::Path polygonOf (const std::vector<P2>& points)
        {
            juce::Path p;

            for (size_t i = 0; i < points.size(); ++i)
            {
                if (i == 0) p.startNewSubPath (points[i]);
                else        p.lineTo (points[i]);
            }

            p.closeSubPath();
            return p;
        }

        /** A circle of `radius` round `centre`, in the plane of `a` and `b`, projected: an ellipse
            when the plane is seen at an angle, a line when it is seen edge-on. */
        juce::Path circleIn (const Scene::Projection& P, V3 centre, V3 a, V3 b, float radius, int segments = coneSegments)
        {
            std::vector<P2> points;

            for (int k = 0; k < segments; ++k)
            {
                const auto turn = juce::MathConstants<float>::twoPi * (float) k / (float) segments;
                points.push_back (P.project (add (add (centre, a, radius * std::cos (turn)), b, radius * std::sin (turn))));
            }

            return polygonOf (points);
        }

        /** The light the cabinet's faces are shaded by: high, from the left and a little from
            behind the viewer, fixed in the room so that turning the camera turns the shading with
            the cabinet rather than with the screen. */
        V3 lightDirection() noexcept
        {
            return unitOf ({ -0.35f, 0.3f, 0.88f });
        }

        /** The tolex for a face turned by `normal`: lit faces lighter, faces in shade towards the
            well. One grey, told apart by light, so it reads as a covered box and not as plastic. */
        juce::Colour tolexFor (V3 normal)
        {
            const auto lit = juce::jlimit (0.0f, 1.0f, 0.5f + 0.5f * dot (normal, lightDirection()));
            return Theme::phControl().interpolatedWith (Theme::phWell(), 0.7f * (1.0f - lit)).brighter (0.2f * lit * lit);
        }

        /** One face of the cabinet: its centre and two half-axes on the cabinet, in the cabinet's
            own coordinates (across, along, up), and its outward normal in the room. */
        struct Face
        {
            V3 centre, axisA, axisB;
            V3 normal;
            bool shown = false;
        };

        /** The front is two faces: the lower half, and the upper half that a slanted cabinet leans
            back. A straight cabinet's upper front has no area and is never shown; its lower front
            is the whole front. */
        enum FaceIndex { faceFront, faceBack, faceRight, faceLeft, faceTop, faceBottom, faceUpperFront, numFaces };

        //==============================================================================
        /** What a capsule is marked with, by family: a dynamic's solid disc, a condenser's
            diaphragm ring, a ribbon's slot. Read from the family the table names each microphone by. */
        enum class Family { dynamic, condenser, ribbon };

        Family familyOf (const Physics::MicSpec& spec) noexcept
        {
            const auto kind = juce::String (spec.kind);

            if (kind == "Ribbon")    return Family::ribbon;
            if (kind == "Condenser") return Family::condenser;
            return Family::dynamic;
        }
    }

    namespace
    {
        /** A short cylinder from `front` back to `back`: the outline a round body makes on the
            screen -- its two end ellipses and the two straight sides between them -- filled and
            shaded across its width, with the end turned to the camera drawn as a cap over it. Seen
            from the side it is a bar, seen end-on a disc, and in between both, which is what
            shows which way it points and how far it reaches towards the viewer. */
        struct Cylinder
        {
            V3 front, back;
            float radius = 0.01f;
            juce::Colour colour;
            juce::Colour cap;
        };

        void drawCylinder (juce::Graphics& g, const Scene::Projection& P, const Cylinder& c, float alpha,
                           juce::Path* silhouetteOut = nullptr)
        {
            const auto axis = unitOf ({ c.front.x - c.back.x, c.front.y - c.back.y, c.front.z - c.back.z });
            const auto helper = std::abs (axis.z) < 0.9f ? V3 { 0.0f, 0.0f, 1.0f } : V3 { 1.0f, 0.0f, 0.0f };
            const auto u = unitOf (cross (axis, helper));
            const auto v = unitOf (cross (axis, u));

            const auto a = P.project (c.front), b = P.project (c.back);
            const auto radiusPx = c.radius * P.pixelsPerMetre();
            const auto along = b - a;
            const auto length = along.getDistanceFromOrigin();
            const auto normal = length > 0.5f ? P2 (-along.y, along.x) / length : P2 (0.0f, 1.0f);

            juce::Path body;
            body.addPath (circleIn (P, c.front, u, v, c.radius, 24));
            body.addPath (circleIn (P, c.back, u, v, c.radius, 24));
            body.addPath (quad (a + normal * radiusPx, b + normal * radiusPx, b - normal * radiusPx, a - normal * radiusPx));
            body.setUsingNonZeroWinding (true);

            // The light is from the top left of the screen, so the side of the body facing it is lit.
            const auto towardsLight = (-normal.x - normal.y) >= 0.0f ? normal : -normal;
            const auto middle = (a + b) * 0.5f;

            g.setGradientFill (juce::ColourGradient (fade (c.colour.brighter (0.35f), alpha), middle + towardsLight * radiusPx,
                                                     fade (c.colour.darker (0.45f), alpha), middle - towardsLight * radiusPx, false));
            g.fillPath (body);

            // The end turned to the camera is a flat cap, a shade apart from the side.
            const auto frontShown = P.faces (axis);
            g.setColour (fade (c.cap, alpha));
            g.fillPath (circleIn (P, frontShown ? c.front : c.back, u, v, c.radius, 24));

            if (silhouetteOut != nullptr)
                *silhouetteOut = body;
        }
    }

    //==============================================================================
    juce::Point<float> frontOf (float yawDegrees) noexcept
    {
        const auto yaw = juce::degreesToRadians (yawDegrees);
        return { std::sin (yaw), std::cos (yaw) };
    }

    juce::Point<float> rightOf (float yawDegrees) noexcept
    {
        const auto yaw = juce::degreesToRadians (yawDegrees);
        return { std::cos (yaw), -std::sin (yaw) };
    }

    Scene::Point frontAxis (const Pose& pose) noexcept
    {
        const auto front = frontOf (pose.yawDegrees);
        const auto tilt = juce::degreesToRadians (pose.tiltDegrees);
        return { front.x * std::cos (tilt), front.y * std::cos (tilt), std::sin (tilt) };
    }

    Scene::Point rightAxis (const Pose& pose) noexcept
    {
        const auto right = rightOf (pose.yawDegrees);
        return { right.x, right.y, 0.0f };
    }

    Scene::Point upAxis (const Pose& pose) noexcept
    {
        const auto front = frontOf (pose.yawDegrees);
        const auto tilt = juce::degreesToRadians (pose.tiltDegrees);
        return { -front.x * std::sin (tilt), -front.y * std::sin (tilt), std::cos (tilt) };
    }

    Scene::Point cabinetPoint (const Pose& pose, float across, float along, float up) noexcept
    {
        // Leaned back about the bottom edge of its back: measured from that edge, a point is
        // turned in the plane of the front and the vertical, so the front lifts and the back
        // stays on the floor.
        const auto tilt = juce::degreesToRadians (pose.tiltDegrees);
        const auto fromBack = along + pose.halfDepth;
        const auto turnedAlong = -pose.halfDepth + fromBack * std::cos (tilt) - up * std::sin (tilt);
        const auto turnedUp = fromBack * std::sin (tilt) + up * std::cos (tilt);

        const auto front = frontOf (pose.yawDegrees), right = rightOf (pose.yawDegrees);

        return { pose.centreX + right.x * across + front.x * turnedAlong,
                 pose.centreY + right.y * across + front.y * turnedAlong,
                 turnedUp };
    }

    void cabinetExtent (const Pose& pose, const Physics::CabinetLayout& layout, std::vector<Scene::Point>& out)
    {
        const auto hw = 0.5f * layout.widthM, hd = 0.5f * layout.depthM, h = layout.heightM;

        for (const auto across : { -hw, hw })
            for (const auto along : { -hd, hd })
                for (const auto up : { 0.0f, h })
                    out.push_back (cabinetPoint (pose, across, along, up));

        out.push_back (cabinetPoint (pose, 0.0f, 0.0f, h + strapRiseM));
    }

    void drawCabinet (juce::Graphics& g, const Pose& pose, const Physics::CabinetLayout& layout, const Scene::Projection& P,
                      bool backOpen, float boardM)
    {
        const auto hw = 0.5f * layout.widthM, hd = 0.5f * layout.depthM, h = layout.heightM;
        const auto front = frontAxis (pose), right = rightAxis (pose), up = upAxis (pose);
        const auto piping = Theme::phWell();

        // A slanted front: above the middle the front leans back, by `slantTan` metres per metre
        // of height, to `setbackTop` at the top. Straight, both are zero and nothing below moves.
        const auto slanted = layout.slantDegrees > 0.0f;
        const auto slantRad = juce::degreesToRadians (layout.slantDegrees);
        const auto slantTan = std::tan (slantRad);
        const auto mid = 0.5f * h;
        const auto setbackTop = mid * slantTan;

        /** How far back the front is at a height: zero below the middle. */
        const auto setbackAt = [&] (float z) { return slanted ? juce::jmax (0.0f, z - mid) * slantTan : 0.0f; };

        /** The upper front's own directions: up its slope, and out of it. */
        const auto upSlope = unitOf (add (scaled (up, std::cos (slantRad)), front, -std::sin (slantRad)));
        const auto upperNormal = unitOf (add (scaled (front, std::cos (slantRad)), up, std::sin (slantRad)));

        const auto at = [&] (float across, float along, float upM) { return P.project (cabinetPoint (pose, across, along, upM)); };

        /** A point on the front at a height, `offset` out of it (negative is behind the face). */
        const auto atFront = [&] (float across, float offset, float upM) { return at (across, hd - setbackAt (upM) + offset, upM); };
        const auto onFace = [&] (const Face& face, float s, float t)
        {
            return at (face.centre.x + face.axisA.x * s + face.axisB.x * t,
                       face.centre.y + face.axisA.y * s + face.axisB.y * t,
                       face.centre.z + face.axisA.z * s + face.axisB.z * t);
        };

        // The faces, each as a centre and two half-axes in the cabinet's own coordinates. Slanted,
        // the front is split at the middle and the top is shallower by the setback; the sides are
        // then five-sided, and drawn from their corners (`sideOutline`) rather than as these.
        const auto frontHalf = slanted ? 0.25f * h : 0.5f * h;
        const auto topDepth = hd - 0.5f * setbackTop;

        std::array<Face, numFaces> faces {{
            { { 0.0f,  hd, frontHalf }, { hw, 0.0f, 0.0f }, { 0.0f, 0.0f, frontHalf }, front },
            { { 0.0f, -hd, 0.5f * h }, { -hw, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.5f * h }, scaled (front, -1.0f) },
            { {  hw, 0.0f, 0.5f * h }, { 0.0f, -hd, 0.0f }, { 0.0f, 0.0f, 0.5f * h }, right },
            { { -hw, 0.0f, 0.5f * h }, { 0.0f, hd, 0.0f }, { 0.0f, 0.0f, 0.5f * h }, scaled (right, -1.0f) },
            { { 0.0f, -0.5f * setbackTop, h }, { hw, 0.0f, 0.0f }, { 0.0f, topDepth, 0.0f }, up },
            { { 0.0f, 0.0f, 0.0f }, { hw, 0.0f, 0.0f }, { 0.0f, -hd, 0.0f }, scaled (up, -1.0f) },
            { { 0.0f, hd - 0.5f * setbackTop, 0.75f * h }, { hw, 0.0f, 0.0f }, { 0.0f, -0.5f * setbackTop, 0.25f * h }, upperNormal }
        }};

        for (auto& face : faces)
            face.shown = P.faces (face.normal);

        faces[faceUpperFront].shown = slanted && faces[faceUpperFront].shown;

        // The front's two halves, as one: what is drawn on the front is drawn where either half shows.
        const auto lowerShown = faces[faceFront].shown;
        const auto upperShown = slanted ? faces[faceUpperFront].shown : lowerShown;

        /** A side of a slanted cabinet, five corners: back foot, front foot, the fold, the top front, the top back. */
        const auto sideOutline = [&] (float side)
        {
            return polygonOf ({ at (side, -hd, 0.0f), at (side, hd, 0.0f), at (side, hd, mid),
                                at (side, hd - setbackTop, h), at (side, -hd, h) });
        };

        const auto outline = [&] (const Face& face)
        {
            return quad (onFace (face, -1.0f, -1.0f), onFace (face, 1.0f, -1.0f), onFace (face, 1.0f, 1.0f), onFace (face, -1.0f, 1.0f));
        };

        // Detail is for a cabinet that is big on the screen, measured by its longest edge as drawn
        // so that a cabinet seen from the side, whose baffle is foreshortened to a sliver, keeps it.
        const auto largestPx = juce::jmax (at (-hw, hd, 0.0f).getDistanceFrom (at (hw, hd, 0.0f)),
                                           at (-hw, hd, 0.0f).getDistanceFrom (at (-hw, hd, h)),
                                           at (-hw, hd, 0.0f).getDistanceFrom (at (-hw, -hd, 0.0f)));
        const auto detailed = largestPx >= detailMinPx;

        // A small solid box on the cabinet, in its own coordinates: its centre, its half sizes
        // across, along and up. Its faces turned to the camera are drawn, so it is a block with
        // sides from any angle rather than a flat plate.
        const auto drawBlock = [&] (V3 centre, V3 half, juce::Colour colour)
        {
            const std::array<std::pair<V3, std::array<V3, 4>>, 5> sides {{
                { up,                    {{ { -1, -1,  1 }, {  1, -1,  1 }, {  1,  1,  1 }, { -1,  1,  1 } }} },
                { front,                 {{ { -1,  1, -1 }, {  1,  1, -1 }, {  1,  1,  1 }, { -1,  1,  1 } }} },
                { scaled (front, -1.0f), {{ { -1, -1, -1 }, {  1, -1, -1 }, {  1, -1,  1 }, { -1, -1,  1 } }} },
                { right,                 {{ {  1, -1, -1 }, {  1,  1, -1 }, {  1,  1,  1 }, {  1, -1,  1 } }} },
                { scaled (right, -1.0f), {{ { -1, -1, -1 }, { -1,  1, -1 }, { -1,  1,  1 }, { -1, -1,  1 } }} }
            }};

            for (const auto& [normal, corners] : sides)
            {
                if (! P.faces (normal))
                    continue;

                std::vector<P2> points;

                for (const auto& c : corners)
                    points.push_back (at (centre.x + c.x * half.x, centre.y + c.y * half.y, centre.z + c.z * half.z));

                const auto path = polygonOf (points);
                const auto lit = juce::jlimit (0.0f, 1.0f, 0.5f + 0.5f * dot (normal, lightDirection()));
                g.setColour (colour.interpolatedWith (Theme::phWell(), 0.6f * (1.0f - lit)));
                g.fillPath (path);
                g.setColour (piping);
                g.strokePath (path, juce::PathStrokeType (0.7f));
            }
        };

        // The strap handle on the top: a leather strap arching a little off the tolex, its ends
        // tucked under two metal brackets. The strap is a ribbon with a width of its own, with a
        // floor of a couple of pixels so it never thins to nothing seen along its length; the
        // brackets are drawn over its ends, so the strap goes into them rather than stopping short.
        // With the top turned to the camera it is drawn over the box; with the top turned away it
        // is drawn first, so the box covers all but what rises over it.
        const auto drawHandle = [&]
        {
            const auto reach = juce::jmin (0.2f, 0.25f * layout.widthM);
            const auto topCentre = -0.5f * setbackTop;
            const auto bracket = V3 { 0.028f, 0.024f, 0.012f };
            const auto lift = h + 0.004f;

            std::vector<P2> nearEdge, farEdge;
            juce::Path spine;
            constexpr int steps = 20;

            for (int k = 0; k <= steps; ++k)
            {
                const auto t = (float) k / (float) steps;
                const auto x = -reach + 2.0f * reach * t;
                const auto z = lift + strapRiseM * std::sin (juce::MathConstants<float>::pi * t);

                nearEdge.push_back (at (x, topCentre - strapHalfWidthM, z));
                farEdge.push_back (at (x, topCentre + strapHalfWidthM, z));

                if (k == 0) spine.startNewSubPath (at (x, topCentre, z));
                else        spine.lineTo (at (x, topCentre, z));
            }

            std::vector<P2> band (nearEdge);
            band.insert (band.end(), farEdge.rbegin(), farEdge.rend());

            const auto strapColour = piping.brighter (0.1f);
            g.setColour (strapColour);
            g.fillPath (polygonOf (band));
            g.strokePath (spine, juce::PathStrokeType (2.0f));
            g.setColour (Theme::phRule().brighter (0.15f));
            g.strokePath (polygonOf (band), juce::PathStrokeType (0.7f));

            for (const auto side : { -1.0f, 1.0f })
                drawBlock ({ side * reach, topCentre, h + bracket.z }, bracket, Theme::phTrack().brighter (0.35f));
        };

        if (! faces[faceTop].shown)
            drawHandle();

        // A box is convex, so the faces turned to the camera never cover one another and are
        // drawn in any order; the ones turned away are simply not drawn.
        for (int index = 0; index < numFaces; ++index)
        {
            const auto& face = faces[(size_t) index];

            if (! face.shown)
                continue;

            const auto isSide = index == faceRight || index == faceLeft;
            const auto path = slanted && isSide ? sideOutline (index == faceRight ? hw : -hw) : outline (face);
            g.setColour (tolexFor (face.normal));
            g.fillPath (path);
            g.setColour (piping);
            g.strokePath (path, juce::PathStrokeType (1.4f));
        }

        // The front: a frame of tolex round an opening, the cloth stretched flush across the opening,
        // and the cones set back behind the cloth by the grille's depth -- which is the gap the model
        // counts a microphone's distance across. Everything in the opening is clipped to it, so the
        // cones and the recess's walls shift behind the frame as the camera turns.
        if (lowerShown || upperShown)
        {
            const auto iw = hw - frameM;

            // The part of the front drawn: both halves, or the one turned to the camera.
            const auto lo = lowerShown ? frameM : mid, hi = upperShown ? h - frameM : mid;
            const auto face = 0.0005f;
            const auto back = -juce::jmax (0.005f, layout.grilleDepthM);

            /** The front's outline at an offset out of it, from `lo` to `hi`: a quad, or six corners
                with the fold between them where a slanted front is drawn across its middle. */
            const auto frontPanel = [&] (float iwidth, float offset)
            {
                if (slanted && lo < mid && hi > mid)
                    return polygonOf ({ atFront (-iwidth, offset, lo), atFront (iwidth, offset, lo), atFront (iwidth, offset, mid),
                                        atFront (iwidth, offset, hi), atFront (-iwidth, offset, hi), atFront (-iwidth, offset, mid) });

                return quad (atFront (-iwidth, offset, lo), atFront (iwidth, offset, lo), atFront (iwidth, offset, hi),
                             atFront (-iwidth, offset, hi));
            };

            const auto opening = frontPanel (iw, face);

            {
                juce::Graphics::ScopedSaveState state (g);
                g.reduceClipRegion (opening);

                // The back of the recess, the baffle the cones are on.
                g.setColour (piping);
                g.fillPath (frontPanel (iw, back));

                // The front ports, on the baffle beside the cones: a dark mouth with the tube's lip
                // round it, so the cloth over them reads as covering a hole.
                for (int i = 0; i < layout.portCount; ++i)
                {
                    const auto& port = layout.ports[(size_t) i];

                    if (port.rear)
                        continue;

                    const auto z = mid + port.y;
                    const auto onSlope = slanted && port.y > 0.0f;
                    const auto centre = cabinetPoint (pose, port.x, hd - setbackAt (z) + back, z);
                    const auto upward = onSlope ? upSlope : up;
                    const auto mouth = port.shape == 0
                                         ? circleIn (P, centre, right, upward, port.halfWidth())
                                         : polygonOf ({ P.project (add (add (centre, right, -port.halfWidth()), upward, -port.halfHeight())),
                                                        P.project (add (add (centre, right, port.halfWidth()), upward, -port.halfHeight())),
                                                        P.project (add (add (centre, right, port.halfWidth()), upward, port.halfHeight())),
                                                        P.project (add (add (centre, right, -port.halfWidth()), upward, port.halfHeight())) });

                    g.setColour (Theme::phWell().darker (0.6f));
                    g.fillPath (mouth);
                    g.setColour (Theme::phTrack().brighter (0.1f));
                    g.strokePath (mouth, juce::PathStrokeType (1.2f));
                }

                // The cones: the frame round each, the surround, the cone, and a dust cap, all in the
                // baffle's plane so they are foreshortened with it -- on a slanted front, the upper
                // ones in the slope's plane.
                for (int i = 0; i < layout.count; ++i)
                {
                    const auto& driver = layout.drivers[(size_t) i];
                    const auto r = Physics::sizeDiametersM[(size_t) driver.size] * 0.5f;
                    const auto z = mid + driver.y;
                    const auto centre = cabinetPoint (pose, driver.x, hd - setbackAt (z) + back, z);
                    const auto upward = slanted && driver.y > 0.0f ? upSlope : up;
                    const auto circle = [&] (float radius) { return circleIn (P, centre, right, upward, radius); };

                    g.setColour (Theme::phTrack().darker (0.1f));
                    g.fillPath (circle (r));
                    g.setColour (piping);
                    g.fillPath (circle (0.92f * r));

                    if (detailed)
                    {
                        const auto c = P.project (centre);
                        const auto edge = P.project (add (centre, right, 0.86f * r));

                        g.setGradientFill (juce::ColourGradient (Theme::phTrack().brighter (0.04f), c,
                                                                 Theme::phWell().brighter (0.05f), edge, true));
                        g.fillPath (circle (0.86f * r));

                        g.setColour (Theme::phRule());
                        g.strokePath (circle (0.86f * r), juce::PathStrokeType (1.0f));

                        g.setColour (Theme::phTrack().brighter (0.12f));
                        g.fillPath (circle (0.32f * r));
                    }
                    else
                    {
                        g.setColour (Theme::phTrack().darker (0.05f));
                        g.fillPath (circle (0.86f * r));
                    }
                }

                // The recess's four inner walls, the ones turned to the camera: they are what shows
                // the cones are set back, a band of shade inside the frame on the far sides.
                const auto sideWall = [&] (float x)
                {
                    if (slanted && lo < mid && hi > mid)
                        return polygonOf ({ atFront (x, back, lo), atFront (x, back, mid), atFront (x, back, hi),
                                            atFront (x, face, hi), atFront (x, face, mid), atFront (x, face, lo) });

                    return quad (atFront (x, back, lo), atFront (x, back, hi), atFront (x, face, hi), atFront (x, face, lo));
                };

                const std::array<std::pair<V3, juce::Path>, 4> walls {{
                    { scaled (upperShown && slanted ? upSlope : up, -1.0f),
                      quad (atFront (-iw, back, hi), atFront (iw, back, hi), atFront (iw, face, hi), atFront (-iw, face, hi)) },
                    { up,                    quad (atFront (-iw, back, lo), atFront (iw, back, lo), atFront (iw, face, lo), atFront (-iw, face, lo)) },
                    { scaled (right, -1.0f), sideWall (iw) },
                    { right,                 sideWall (-iw) }
                }};

                for (const auto& [normal, path] : walls)
                {
                    if (! P.faces (normal))
                        continue;

                    g.setColour (tolexFor (normal).darker (0.5f));
                    g.fillPath (path);
                }

                // The cloth, flush with the face: translucent, so the cones show through it, with its
                // weave where the weave can be seen.
                g.setColour (fade (piping, 0.32f));
                g.fillPath (opening);

                if (detailed)
                {
                    juce::Path weave;

                    for (float x = -iw; x <= iw; x += clothWeaveM)
                    {
                        weave.startNewSubPath (atFront (x, face, lo));

                        if (slanted && lo < mid && hi > mid)
                            weave.lineTo (atFront (x, face, mid));

                        weave.lineTo (atFront (x, face, hi));
                    }

                    for (float z = lo; z <= hi; z += clothWeaveM)
                    {
                        weave.startNewSubPath (atFront (-iw, face, z));
                        weave.lineTo (atFront (iw, face, z));
                    }

                    g.setColour (Theme::phInk().withAlpha (0.06f));
                    g.strokePath (weave, juce::PathStrokeType (1.0f));
                }
            }

            g.setColour (piping);
            g.strokePath (opening, juce::PathStrokeType (1.2f));

            // The logo plate, on the cloth low in the frame where a maker puts one.
            if (detailed && lowerShown)
            {
                const auto logo = quad (atFront (-logoHalfWidthM, face, lo + 0.012f), atFront (logoHalfWidthM, face, lo + 0.012f),
                                        atFront (logoHalfWidthM, face, lo + 0.032f), atFront (-logoHalfWidthM, face, lo + 0.032f));
                g.setColour (Theme::phTrack().brighter (0.35f));
                g.fillPath (logo);
                g.setColour (piping);
                g.strokePath (logo, juce::PathStrokeType (0.8f));
            }
        }

        // The back, when it is turned to the camera. Closed, it is a panel let into the frame, plain:
        // a jack plate there said nothing and sat where a back port goes. Open, the panel is cut away across the middle -- as much of it as
        // the cabinet's openness says -- and the backs of the speakers show through the hole: each
        // basket, and its magnet standing out behind the cone.
        if (faces[faceBack].shown)
        {
            const auto iw = hw - frameM, back = -hd - 0.0005f;
            const auto panel = quad (at (-iw, back, frameM), at (iw, back, frameM), at (iw, back, h - frameM), at (-iw, back, h - frameM));

            g.setColour (piping.brighter (0.04f));
            g.fillPath (panel);
            g.setColour (Theme::phRule());
            g.strokePath (panel, juce::PathStrokeType (1.0f));

            // The ports in the back, at the place the builder shows them through the box (its x is the
            // cabinet's own, so seen from behind it is on the other hand). Not with the back off: the
            // panel they would be cut in is mostly gone, and a port without a closed box is no port.
            for (int i = 0; i < layout.portCount; ++i)
            {
                const auto& port = layout.ports[(size_t) i];

                if (! port.rear || backOpen)
                    continue;

                const auto centre = cabinetPoint (pose, port.x, -hd - 0.001f, mid + port.y);
                const auto mouth = port.shape == 0
                                     ? circleIn (P, centre, right, up, port.halfWidth())
                                     : polygonOf ({ P.project (add (add (centre, right, -port.halfWidth()), up, -port.halfHeight())),
                                                    P.project (add (add (centre, right, port.halfWidth()), up, -port.halfHeight())),
                                                    P.project (add (add (centre, right, port.halfWidth()), up, port.halfHeight())),
                                                    P.project (add (add (centre, right, -port.halfWidth()), up, port.halfHeight())) });

                g.setColour (Theme::phWell().darker (0.6f));
                g.fillPath (mouth);
                g.setColour (Theme::phTrack().brighter (0.1f));
                g.strokePath (mouth, juce::PathStrokeType (1.2f));
            }

            if (backOpen)
            {
                // As much of the back is open as the cabinet's openness says: an AC30's is half.
                const auto inner = h - 2.0f * frameM;
                const auto openHeight = inner * juce::jlimit (0.05f, 1.0f, layout.openBack);
                const auto bottom = frameM + 0.5f * (inner - openHeight), top = bottom + openHeight;
                const auto hole = quad (at (-iw, back, bottom), at (iw, back, bottom), at (iw, back, top), at (-iw, back, top));

                juce::Graphics::ScopedSaveState state (g);
                g.reduceClipRegion (hole);

                // The inside of the box, a shade darker than the tolex, and the speakers' backs: the
                // baffle they are bolted to, each basket narrowing from the cone's rim to the magnet,
                // and the magnet as a short drum standing out behind it.
                const auto cones = hd - juce::jmax (0.005f, layout.grilleDepthM);

                g.setColour (Theme::phWell().brighter (0.03f));
                g.fillPath (hole);

                g.setColour (Theme::phTile());
                g.fillPath (quad (at (-iw, cones, frameM), at (iw, cones, frameM), at (iw, cones, h - frameM), at (-iw, cones, h - frameM)));

                // The box's inner walls, the ones turned to the camera, from the back to the baffle,
                // the board's thickness in from the outside. Behind everything inside: the sightline
                // comes in through the hole, and in a box nothing inside can be hidden by its own
                // walls, so they are the ground the speakers' backs and the ports' tubes are seen
                // against. Drawn over them, they hid both.
                const auto board = juce::jlimit (0.006f, 0.03f, boardM);
                const auto lo = board, hi = h - board;
                const auto wall = hw - board;
                const std::array<std::pair<V3, juce::Path>, 4> inside {{
                    { scaled (right, -1.0f), quad (at (wall, back, lo), at (wall, cones, lo), at (wall, cones, hi), at (wall, back, hi)) },
                    { right,                 quad (at (-wall, back, lo), at (-wall, cones, lo), at (-wall, cones, hi), at (-wall, back, hi)) },
                    { scaled (up, -1.0f),    quad (at (-wall, back, hi), at (wall, back, hi), at (wall, cones, hi), at (-wall, cones, hi)) },
                    { up,                    quad (at (-wall, back, lo), at (wall, back, lo), at (wall, cones, lo), at (-wall, cones, lo)) }
                }};

                for (const auto& [normal, path] : inside)
                {
                    if (! P.faces (normal))
                        continue;

                    g.setColour (tolexFor (normal).darker (0.35f));
                    g.fillPath (path);
                    g.setColour (piping);
                    g.strokePath (path, juce::PathStrokeType (0.8f));
                }

                for (int i = 0; i < layout.count; ++i)
                {
                    const auto& driver = layout.drivers[(size_t) i];
                    const auto radius = Physics::sizeDiametersM[(size_t) driver.size] * 0.5f;
                    const auto y = 0.5f * h + driver.y;
                    const auto set = setbackAt (y);
                    const auto rim = cabinetPoint (pose, driver.x, cones - set - 0.004f, y);
                    const auto magnetFront = cabinetPoint (pose, driver.x, cones - set - 0.09f, y);
                    const auto magnetBack = cabinetPoint (pose, driver.x, cones - set - 0.13f, y);

                    // The basket: the rim, and the cone of struts from it to the magnet.
                    g.setColour (Theme::phTrack());
                    g.fillPath (circleIn (P, rim, right, up, 0.95f * radius));
                    g.setColour (Theme::phTrack().darker (0.35f));
                    g.fillPath (circleIn (P, magnetFront, right, up, 0.45f * radius, 28));

                    juce::Path struts;

                    for (int k = 0; k < 4; ++k)
                    {
                        const auto turn = juce::MathConstants<float>::halfPi * (float) k + 0.4f;
                        const auto c = std::cos (turn), sn = std::sin (turn);
                        struts.startNewSubPath (P.project (add (add (rim, right, 0.9f * radius * c), up, 0.9f * radius * sn)));
                        struts.lineTo (P.project (add (add (magnetFront, right, 0.42f * radius * c), up, 0.42f * radius * sn)));
                    }

                    g.setColour (Theme::phDim().darker (0.3f));
                    g.strokePath (struts, juce::PathStrokeType (1.2f));

                    // The magnet: a drum, its side and the face turned to the camera.
                    const Cylinder drum { magnetFront, magnetBack, 0.3f * radius,
                                          Theme::phDim().darker (0.25f), Theme::phDim() };
                    drawCylinder (g, P, drum, 1.0f);
                }

                // The front ports, from inside: each tube standing back from the baffle by its length,
                // its inner mouth dark. A round one is a cylinder, a slot a flat box.
                for (int i = 0; i < layout.portCount; ++i)
                {
                    const auto& port = layout.ports[(size_t) i];

                    if (port.rear)
                        continue;

                    const auto z = mid + port.y;
                    const auto baffle = cones - setbackAt (z);
                    const auto length = juce::jmin (port.lengthM, baffle + hd - 0.02f);

                    if (port.shape == 0)
                    {
                        const Cylinder tube { cabinetPoint (pose, port.x, baffle, z), cabinetPoint (pose, port.x, baffle - length, z),
                                              port.halfWidth(), Theme::phTrack().brighter (0.05f), Theme::phWell().darker (0.5f) };
                        drawCylinder (g, P, tube, 1.0f);
                    }
                    else
                    {
                        drawBlock ({ port.x, baffle - 0.5f * length, z },
                                   { port.halfWidth(), 0.5f * length, port.halfHeight() }, Theme::phTrack().brighter (0.05f));
                    }
                }

                // The cut: the hole goes through a board, and its edges show how thick it is -- a
                // band at the top and the bottom of the opening, the board's thickness deep, where
                // the camera can see it.
                {
                    const auto cutIw = hw - frameM;
                    const auto through = back + board;
                    const std::array<std::pair<V3, juce::Path>, 2> cuts {{
                        { scaled (up, -1.0f), quad (at (-cutIw, back, top), at (cutIw, back, top), at (cutIw, through, top), at (-cutIw, through, top)) },
                        { up,                 quad (at (-cutIw, back, bottom), at (cutIw, back, bottom), at (cutIw, through, bottom), at (-cutIw, through, bottom)) }
                    }};

                    for (const auto& [normal, path] : cuts)
                    {
                        if (! P.faces (normal))
                            continue;

                        g.setColour (Theme::phTrack().brighter (0.3f));
                        g.fillPath (path);
                        g.setColour (piping);
                        g.strokePath (path, juce::PathStrokeType (0.6f));
                    }
                }

            }

        }

        // The corner protectors: a small metal plate in each face's plane at each of its corners,
        // so they sit on the box at whatever angle it is seen from rather than floating over it.
        if (detailed)
        {
            for (int index = 0; index < numFaces; ++index)
            {
                const auto& face = faces[(size_t) index];

                // A slanted cabinet's sides and fronts meet at the fold, which is not a corner a
                // protector goes on: those are left plain.
                if (! face.shown || (slanted && (index == faceRight || index == faceLeft || index == faceFront || index == faceUpperFront)))
                    continue;

                const auto lengthA = std::sqrt (dot (face.axisA, face.axisA));
                const auto lengthB = std::sqrt (dot (face.axisB, face.axisB));
                const auto reachA = juce::jmin (0.4f, cornerCapM / juce::jmax (1.0e-4f, lengthA));
                const auto reachB = juce::jmin (0.4f, cornerCapM / juce::jmax (1.0e-4f, lengthB));

                for (const auto s : { -1.0f, 1.0f })
                    for (const auto t : { -1.0f, 1.0f })
                    {
                        const auto plate = quad (onFace (face, s, t), onFace (face, s - s * reachA, t),
                                                 onFace (face, s - s * reachA, t - t * reachB), onFace (face, s, t - t * reachB));

                        g.setColour (Theme::phTrack().brighter (0.3f).interpolatedWith (tolexFor (face.normal), 0.35f));
                        g.fillPath (plate);
                        g.setColour (piping);
                        g.strokePath (plate, juce::PathStrokeType (0.8f));
                    }
            }
        }

        if (faces[faceTop].shown)
            drawHandle();
    }

    //==============================================================================
    void drawMicrophone (juce::Graphics& g, const Scene::Projection& P, const MicGlyph& glyph)
    {
        const auto& spec = Physics::mics[(size_t) juce::jlimit (0, Physics::numMics - 1, glyph.model)];
        const auto family = familyOf (spec);
        const auto alpha = glyph.alpha;
        const auto k = glyph.enlarge;
        const auto aim = unitOf (glyph.aim);

        // The proportions by family: a dynamic's slim body and a grille ball a little proud of it, a
        // condenser's fat body and long basket, a ribbon's broad block. Diagram sizes, not a
        // particular microphone's, chosen to read at the picture's size.
        const auto headRadius = (family == Family::condenser ? 0.022f : family == Family::ribbon ? 0.02f : 0.016f) * k;
        const auto bodyRadius = (family == Family::condenser ? 0.019f : family == Family::ribbon ? 0.017f : 0.011f) * k;
        const auto headLength = (family == Family::condenser ? 0.05f : family == Family::ribbon ? 0.045f : 0.032f) * k;
        const auto bodyLength = 0.1f * k;
        const auto tailLength = 0.016f * k;

        const auto at = [&] (float back) { return add (glyph.head, aim, -back); };

        const Cylinder head { at (0.0f), at (headLength), headRadius,
                              family == Family::condenser ? Theme::phTrack().brighter (0.25f) : Theme::phTrack().darker (0.15f),
                              Theme::phWell().brighter (0.1f) };
        const Cylinder body { at (headLength), at (headLength + bodyLength), bodyRadius,
                              Theme::phDim().darker (0.2f), Theme::phDim() };
        const Cylinder tail { at (headLength + bodyLength), at (headLength + bodyLength + tailLength), bodyRadius * 0.92f,
                              Theme::phWell().brighter (0.08f), Theme::phWell() };

        const auto drawHead = [&]
        {
            juce::Path silhouette;
            drawCylinder (g, P, head, alpha, &silhouette);

            // The grille: a mesh across the head where it is big enough on the screen to show one,
            // and a ribbon's slots along it.
            const auto headPx = headRadius * P.pixelsPerMetre();

            if (headPx >= 4.0f)
            {
                juce::Graphics::ScopedSaveState state (g);
                g.reduceClipRegion (silhouette);

                const auto centre = P.project (at (0.5f * headLength));
                const auto pitch = juce::jmax (2.0f, headPx * 0.45f);
                juce::Path mesh;

                if (family == Family::ribbon)
                {
                    const auto a = P.project (at (0.0f)), b = P.project (at (headLength));
                    const auto along = b - a;
                    const auto normal = along.getDistanceFromOrigin() > 0.5f ? P2 (-along.y, along.x) / along.getDistanceFromOrigin() : P2 (0.0f, 1.0f);

                    for (int n = -1; n <= 1; ++n)
                    {
                        mesh.startNewSubPath (a + normal * ((float) n * headPx * 0.45f) + along * 0.15f);
                        mesh.lineTo (a + normal * ((float) n * headPx * 0.45f) + along * 0.85f);
                    }

                    g.setColour (fade (Theme::phWell(), 0.9f * alpha));
                    g.strokePath (mesh, juce::PathStrokeType (juce::jmax (1.0f, headPx * 0.14f)));
                }
                else
                {
                    for (int n = -8; n <= 8; ++n)
                    {
                        const auto offset = (float) n * pitch;
                        mesh.startNewSubPath (centre + P2 (offset - 3.0f * headPx, -3.0f * headPx));
                        mesh.lineTo (centre + P2 (offset + 3.0f * headPx, 3.0f * headPx));
                        mesh.startNewSubPath (centre + P2 (offset - 3.0f * headPx, 3.0f * headPx));
                        mesh.lineTo (centre + P2 (offset + 3.0f * headPx, -3.0f * headPx));
                    }

                    g.setColour (fade (family == Family::condenser ? Theme::phWell() : Theme::phTrack().brighter (0.2f), 0.55f * alpha));
                    g.strokePath (mesh, juce::PathStrokeType (0.7f));
                }
            }

            // The ring where the head meets the body: the microphone being edited wears it in the
            // accent, the others in a light grey. A band round the microphone, not a fill over it.
            const auto axis = aim;
            const auto helper = std::abs (axis.z) < 0.9f ? V3 { 0.0f, 0.0f, 1.0f } : V3 { 1.0f, 0.0f, 0.0f };
            const auto u = unitOf (cross (axis, helper));
            const auto v = unitOf (cross (axis, u));

            g.setColour (fade (glyph.selected ? Theme::accent() : Theme::phDim(), alpha));
            g.strokePath (circleIn (P, at (headLength), u, v, juce::jmax (headRadius, bodyRadius) * 1.02f, 24),
                          juce::PathStrokeType (glyph.selected ? 2.0f : 1.0f));
        };

        // Back to front, so the nearer part covers the farther: a microphone pointing at the camera
        // shows its head over its body, one pointing away shows its cable end first.
        if (P.faces (aim))
        {
            drawCylinder (g, P, tail, alpha);
            drawCylinder (g, P, body, alpha);
            drawHead();
        }
        else
        {
            drawHead();
            drawCylinder (g, P, body, alpha);
            drawCylinder (g, P, tail, alpha);
        }

        if (glyph.label.isNotEmpty())
        {
            const auto headPx = juce::jmax (4.0f, headRadius * P.pixelsPerMetre());
            drawBadge (g, P.project (glyph.head) + P2 (headPx + 8.0f, -headPx - 8.0f), glyph.label, glyph.selected, alpha);
        }
    }

    void drawFootprint (juce::Graphics& g, const Scene::Projection& P, Scene::Point head, Scene::Point foot,
                        Scene::Point right, Scene::Point up, bool selected, float alpha)
    {
        const auto colour = selected ? fade (Theme::accent(), 0.75f * alpha) : fade (Theme::phDim(), 0.55f * alpha);

        juce::Path depth;
        depth.startNewSubPath (P.project (head));
        depth.lineTo (P.project (foot));
        g.setColour (colour);
        g.strokePath (depth, juce::PathStrokeType (1.0f));

        const auto mark = quad (P.project (add (add (foot, right, -footprintHalfM), up, -footprintHalfM)),
                                P.project (add (add (foot, right, footprintHalfM), up, -footprintHalfM)),
                                P.project (add (add (foot, right, footprintHalfM), up, footprintHalfM)),
                                P.project (add (add (foot, right, -footprintHalfM), up, footprintHalfM)));
        g.strokePath (mark, juce::PathStrokeType (1.0f));
    }

    void drawAim (juce::Graphics& g, const Scene::Projection& P, Scene::Point head, Scene::Point landing,
                  Scene::Point right, Scene::Point up, bool selected, float alpha)
    {
        const auto colour = selected ? fade (Theme::accent(), 0.9f * alpha) : fade (Theme::phDim(), 0.7f * alpha);

        // The line along the axis, from the capsule to where it meets the cloth: where the
        // microphone is pointed, whatever the angle.
        juce::Path line;
        line.startNewSubPath (P.project (head));
        line.lineTo (P.project (landing));
        g.setColour (colour);
        g.strokePath (line, juce::PathStrokeType (1.0f));

        // A ring and a cross in the cloth's plane, so they lie on the face with its foreshortening.
        juce::Path marks;
        marks.startNewSubPath (P.project (add (landing, right, -crossHalfM)));
        marks.lineTo (P.project (add (landing, right, crossHalfM)));
        marks.startNewSubPath (P.project (add (landing, up, -crossHalfM)));
        marks.lineTo (P.project (add (landing, up, crossHalfM)));
        marks.addPath (circleIn (P, landing, right, up, 0.7f * crossHalfM, 24));

        g.strokePath (marks, juce::PathStrokeType (selected ? 1.4f : 1.0f));
    }

    void drawStand (juce::Graphics& g, const Scene::Projection& P, Scene::Point head, Scene::Point aim, float alpha)
    {
        const V3 foot { head.x, head.y, 0.0f };
        const auto mount = add (head, unitOf (aim), -0.6f * stemLengthM * roomMicEnlarge);
        const V3 top { foot.x, foot.y, mount.z };
        const V3 hub { foot.x, foot.y, standHubM };

        juce::Path pole;
        pole.startNewSubPath (P.project (foot));
        pole.lineTo (P.project (top));
        pole.lineTo (P.project (mount));

        g.setColour (fade (Theme::phDim(), 0.7f * alpha));
        g.strokePath (pole, juce::PathStrokeType (1.5f));

        juce::Path legs;

        for (int k = 0; k < 3; ++k)
        {
            const auto turn = juce::MathConstants<float>::twoPi * (float) k / 3.0f + 0.5f;
            const V3 ground { foot.x + standLegM * std::cos (turn), foot.y + standLegM * std::sin (turn), 0.0f };

            legs.startNewSubPath (P.project (hub));
            legs.lineTo (P.project (ground));
        }

        g.setColour (fade (Theme::phDim(), 0.55f * alpha));
        g.strokePath (legs, juce::PathStrokeType (1.2f));
    }

    //==============================================================================
    void drawRoomSurfaces (juce::Graphics& g, const Physics::RoomSpec& room, const Scene::Projection& P,
                           float damping, float alpha)
    {
        const auto w = room.width, d = room.depth, h = room.height;
        const auto p = [&P] (V3 point) { return P.project (point); };

        // A wall: where it starts, the way it runs along the floor, how long it is, and the way
        // into the room. A wall is drawn when its inside is turned to the camera -- the two the
        // corner leaves in view, from the default angle -- and the others are left open so the
        // room can be seen into.
        struct Wall
        {
            V3 origin, along;
            float length;
            V3 inward;
        };

        const std::array<Wall, 4> walls {{
            { { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, d, {  1.0f, 0.0f, 0.0f } },
            { {    w, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, d, { -1.0f, 0.0f, 0.0f } },
            { { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, w, { 0.0f,  1.0f, 0.0f } },
            { { 0.0f,    d, 0.0f }, { 1.0f, 0.0f, 0.0f }, w, { 0.0f, -1.0f, 0.0f } }
        }};

        const V3 vertical { 0.0f, 0.0f, 1.0f };
        const auto onWall = [&] (const Wall& wall, float s, float z, float off)
        {
            return add (add (add (wall.origin, wall.along, s), vertical, z), wall.inward, off);
        };

        const auto floor = quad (p ({ 0.0f, 0.0f, 0.0f }), p ({ w, 0.0f, 0.0f }), p ({ w, d, 0.0f }), p ({ 0.0f, d, 0.0f }));
        const auto floorShown = P.faces (vertical);

        if (floorShown)
        {
            g.setColour (fade (Theme::phWell().brighter (0.05f), alpha));
            g.fillPath (floor);

            // The boards: planks along the room's y axis, every other one a shade lighter, with a
            // seam between planks and a butt joint in each at a different place along it.
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (floor);

            constexpr float plankM = 0.13f;
            int index = 0;

            for (float x0 = 0.0f; x0 < w; x0 += plankM, ++index)
            {
                const auto x1 = juce::jmin (w, x0 + plankM);

                if ((index & 1) != 0)
                {
                    g.setColour (fade (Theme::phInk(), 0.025f * alpha));
                    g.fillPath (quad (p ({ x0, 0.0f, 0.0f }), p ({ x1, 0.0f, 0.0f }), p ({ x1, d, 0.0f }), p ({ x0, d, 0.0f })));
                }

                const auto phase = (float) index * 0.618034f;
                const auto joint = d * (0.15f + 0.7f * (phase - std::floor (phase)));

                juce::Path seams;
                seams.startNewSubPath (p ({ x0, 0.0f, 0.0f }));
                seams.lineTo (p ({ x0, d, 0.0f }));
                seams.startNewSubPath (p ({ x0, joint, 0.0f }));
                seams.lineTo (p ({ x1, joint, 0.0f }));

                g.setColour (fade (Theme::phInk(), 0.06f * alpha));
                g.strokePath (seams, juce::PathStrokeType (1.0f));
            }
        }

        for (const auto& wall : walls)
        {
            if (! P.faces (wall.inward))
                continue;

            const auto surface = quad (p (onWall (wall, 0.0f, 0.0f, 0.0f)), p (onWall (wall, wall.length, 0.0f, 0.0f)),
                                       p (onWall (wall, wall.length, h, 0.0f)), p (onWall (wall, 0.0f, h, 0.0f)));

            g.setColour (fade (Theme::phWell(), alpha));
            g.fillPath (surface);

            // The skirting along the wall's foot.
            constexpr float skirtM = 0.09f;
            const auto skirt = quad (p (onWall (wall, 0.0f, 0.0f, 0.0f)), p (onWall (wall, wall.length, 0.0f, 0.0f)),
                                     p (onWall (wall, wall.length, skirtM, 0.0f)), p (onWall (wall, 0.0f, skirtM, 0.0f)));
            g.setColour (fade (Theme::phTile(), alpha));
            g.fillPath (skirt);
            g.setColour (fade (Theme::phInk(), 0.1f * alpha));
            g.strokePath (skirt, juce::PathStrokeType (1.0f));

            // The absorbers. The damping control is how much of the room's surface absorbs, so it
            // is drawn as how much of the wall is covered: hung at a regular pitch in two rows,
            // and put up in an order that spreads them across the wall rather than filling it
            // from one end, so a little damping is a few panels evenly spaced.
            const auto columns = juce::jmax (1, (int) std::floor ((wall.length - 0.3f) / absorberPitchM));
            const auto rows = h > 2.6f ? 2 : 1;
            const auto slots = columns * rows;
            const auto shown = juce::roundToInt (juce::jlimit (0.0f, 1.0f, damping) * (float) slots);
            const auto start = 0.5f * (wall.length - (float) (columns - 1) * absorberPitchM);

            std::vector<std::pair<float, int>> order;

            for (int k = 0; k < slots; ++k)
            {
                const auto spread = (float) k * 0.618034f;
                order.push_back ({ spread - std::floor (spread), k });
            }

            std::sort (order.begin(), order.end());

            for (int n = 0; n < shown; ++n)
            {
                const auto k = order[(size_t) n].second;
                const auto column = k % columns, row = k / columns;
                const auto centreS = start + (float) column * absorberPitchM;
                const auto centreZ = rows == 2 ? (row == 0 ? 0.95f : 1.75f) : 1.3f;

                const auto s0 = centreS - 0.5f * absorberSideM, s1 = centreS + 0.5f * absorberSideM;
                const auto z0 = centreZ - 0.5f * absorberSideM, z1 = centreZ + 0.5f * absorberSideM;
                const auto t = absorberDepthM;

                // The edges of the panel that are turned to the camera, then its face.
                const std::array<std::pair<V3, juce::Path>, 4> edges {{
                    { wall.along,             quad (p (onWall (wall, s1, z0, 0.0f)), p (onWall (wall, s1, z1, 0.0f)), p (onWall (wall, s1, z1, t)), p (onWall (wall, s1, z0, t))) },
                    { scaled (wall.along, -1.0f), quad (p (onWall (wall, s0, z0, 0.0f)), p (onWall (wall, s0, z1, 0.0f)), p (onWall (wall, s0, z1, t)), p (onWall (wall, s0, z0, t))) },
                    { vertical,               quad (p (onWall (wall, s0, z1, 0.0f)), p (onWall (wall, s1, z1, 0.0f)), p (onWall (wall, s1, z1, t)), p (onWall (wall, s0, z1, t))) },
                    { scaled (vertical, -1.0f), quad (p (onWall (wall, s0, z0, 0.0f)), p (onWall (wall, s1, z0, 0.0f)), p (onWall (wall, s1, z0, t)), p (onWall (wall, s0, z0, t))) }
                }};

                for (const auto& [normal, path] : edges)
                {
                    if (! P.faces (normal))
                        continue;

                    g.setColour (fade (Theme::phWell().brighter (0.02f), alpha));
                    g.fillPath (path);
                }

                const auto face = quad (p (onWall (wall, s0, z0, t)), p (onWall (wall, s1, z0, t)),
                                        p (onWall (wall, s1, z1, t)), p (onWall (wall, s0, z1, t)));

                // Egg-crate foam: a checker of pyramids, each lit on one side and shaded on the
                // other. Close in tone to the wall, so the panels read as soft material hung on it
                // and not as openings in it.
                constexpr int cells = 4;
                const auto ds = (s1 - s0) / (float) cells, dz = (z1 - z0) / (float) cells;

                for (int i = 0; i < cells; ++i)
                    for (int j = 0; j < cells; ++j)
                    {
                        const auto a = s0 + ds * (float) i, b = z0 + dz * (float) j;
                        const auto lit = ((i + j) & 1) == 0;

                        g.setColour (fade (lit ? Theme::phTile().brighter (0.04f) : Theme::phWell().brighter (0.06f), alpha));
                        g.fillPath (quad (p (onWall (wall, a, b, t)), p (onWall (wall, a + ds, b, t)),
                                          p (onWall (wall, a + ds, b + dz, t)), p (onWall (wall, a, b + dz, t))));
                    }

                g.setColour (fade (Theme::phWell(), 0.8f * alpha));
                g.strokePath (face, juce::PathStrokeType (1.0f));
            }

            g.setColour (fade (Theme::phInk(), 0.22f * alpha));
            g.strokePath (surface, juce::PathStrokeType (1.0f));
        }

        if (floorShown)
        {
            g.setColour (fade (Theme::phInk(), 0.22f * alpha));
            g.strokePath (floor, juce::PathStrokeType (1.0f));
        }
    }

    void drawBadge (juce::Graphics& g, juce::Point<float> centre, const juce::String& label, bool selected, float alpha)
    {
        const auto area = juce::Rectangle<float> (13.0f, 13.0f).withCentre (centre);

        g.setColour (fade (selected ? Theme::accent() : Theme::phWell(), alpha));
        g.fillRect (area);
        g.setColour (fade (selected ? Theme::accent() : Theme::phFaint(), alpha));
        g.drawRect (area, 1.0f);

        text (g, label, area, mono (8.5f),
              fade (selected ? Theme::phWell() : Theme::phDim(), alpha), juce::Justification::centred);
    }

    juce::Path dashedLine (juce::Point<float> from, juce::Point<float> to, float on, float off)
    {
        juce::Path line, dashed;
        line.startNewSubPath (from);
        line.lineTo (to);
        const float dashes[] = { on, off };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, line, dashes, 2);
        return dashed;
    }
}

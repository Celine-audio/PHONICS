#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

namespace Physics
{
    inline constexpr int numPlacements = 3;
    inline constexpr std::array<const char*, 3> placementNames { "Corner", "Wall", "Free" };

    /** The room the cabinet stands in. Sizes are metres; the interface gives three
        choices, and each is this box. A studio's live room, not a concert hall.

        `positionX` and `positionY` are where the cabinet's centre stands on the floor,
        metres from the left wall and from the back wall; `yawDegrees` is which way its
        front faces, zero into the room and positive towards the right wall. Set by
        `placeCabinet`, not by `roomFor`, which knows only the room. */
    struct RoomSpec
    {
        float width = 4.4f;
        float depth = 5.2f;
        float height = 2.7f;
        float positionX = 1.0f;
        float positionY = 0.9f;
        float yawDegrees = 0.0f;

        float surfaceArea() const noexcept { return 2.0f * (width * depth + width * height + depth * height); }
        float volume() const noexcept { return width * depth * height; }
    };

    /** Where the cabinet stands, as a fraction of the free floor on each axis, and how it
        is turned. Fractions rather than metres so the cabinet stays inside the room
        whatever size the room control makes it. */
    struct CabPlacement
    {
        float x = 0.5f;
        float y = 0.0f;
        float angleDegrees = 0.0f;
    };

    /** The three placements the menu names, as places the cabinet can be moved to and
        then adjusted from. Corner is out in the corner facing the room diagonally; Wall
        is against the back wall, centred, facing into the room; Free is the middle of
        the floor. */
    inline constexpr std::array<CabPlacement, numPlacements> placementPresets {{
        { 0.0f, 0.0f, 45.0f },
        { 0.5f, 0.0f, 0.0f },
        { 0.5f, 0.5f, 0.0f }
    }};

    /** The room's dimensions for a size control. The cabinet is placed in it separately. */
    inline RoomSpec roomFor (float size) noexcept
    {
        RoomSpec room;

        room.width = 3.3f + 2.9f * juce::jlimit (0.0f, 1.0f, size);
        room.depth = 3.9f + 3.2f * juce::jlimit (0.0f, 1.0f, size);
        room.height = 2.45f + 0.75f * juce::jlimit (0.0f, 1.0f, size);

        return room;
    }

    /** How far the cabinet's footprint is kept from any wall, metres. Close enough to a
        wall to be a corner, far enough that the wall is not touching the cloth. */
    inline constexpr float wallClearanceM = 0.15f;

    /** The floor the cabinet's centre may stand on in `room`: its turned footprint kept
        `wallClearanceM` off every wall. Shared by `placeCabinet` and `placementAt`, so a
        drag on the picture and the model agree on where the cabinet can be. */
    struct PlacementBounds
    {
        float minX = 0.0f, maxX = 0.0f, minY = 0.0f, maxY = 0.0f;
    };

    inline PlacementBounds placementBounds (const RoomSpec& room, float cabinetWidthM, float cabinetDepthM,
                                            float angleDegrees) noexcept
    {
        const auto angle = juce::degreesToRadians (juce::jlimit (-90.0f, 90.0f, angleDegrees));
        const auto s = std::abs (std::sin (angle));
        const auto c = std::abs (std::cos (angle));

        const auto halfWidth = 0.5f * cabinetWidthM;
        const auto halfDepth = 0.5f * cabinetDepthM;

        // The half extents of the turned footprint: the width and the depth each project
        // onto both axes, by the cosine and the sine of the turn.
        const auto halfX = halfWidth * c + halfDepth * s;
        const auto halfY = halfWidth * s + halfDepth * c;

        return { halfX + wallClearanceM, room.width - halfX - wallClearanceM,
                 halfY + wallClearanceM, room.depth - halfY - wallClearanceM };
    }

    /** Stands a cabinet of `cabinetWidthM` by `cabinetDepthM` in `room` as `placement`
        says. The footprint is turned by the placement's angle, and its bounding box is
        what is kept off the walls, so a cabinet turned towards a wall cannot put its
        corner through it. A room too small for the footprint centres it on that axis
        rather than placing it outside the walls. */
    inline RoomSpec placeCabinet (RoomSpec room, CabPlacement placement,
                                  float cabinetWidthM, float cabinetDepthM) noexcept
    {
        const auto bounds = placementBounds (room, cabinetWidthM, cabinetDepthM, placement.angleDegrees);

        room.positionX = bounds.maxX > bounds.minX
                       ? bounds.minX + juce::jlimit (0.0f, 1.0f, placement.x) * (bounds.maxX - bounds.minX)
                       : 0.5f * room.width;

        room.positionY = bounds.maxY > bounds.minY
                       ? bounds.minY + juce::jlimit (0.0f, 1.0f, placement.y) * (bounds.maxY - bounds.minY)
                       : 0.5f * room.depth;

        room.yawDegrees = juce::jlimit (-90.0f, 90.0f, placement.angleDegrees);

        return room;
    }

    /** The inverse of `placeCabinet`: the placement that stands the cabinet's centre at
        `positionX`, `positionY` in `room`, turned by `angleDegrees`. The fractions are held
        to the floor the cabinet may stand on, so a drag that runs past a wall stops at it. */
    inline CabPlacement placementAt (const RoomSpec& room, float positionX, float positionY,
                                     float cabinetWidthM, float cabinetDepthM, float angleDegrees) noexcept
    {
        const auto bounds = placementBounds (room, cabinetWidthM, cabinetDepthM, angleDegrees);

        const auto fraction = [] (float at, float low, float high)
        {
            return high > low ? juce::jlimit (0.0f, 1.0f, (at - low) / (high - low)) : 0.5f;
        };

        CabPlacement placement;
        placement.x = fraction (positionX, bounds.minX, bounds.maxX);
        placement.y = fraction (positionY, bounds.minY, bounds.maxY);
        placement.angleDegrees = juce::jlimit (-90.0f, 90.0f, angleDegrees);
        return placement;
    }

    /** Sabine's reverberation time from the room and how absorbent it is. */
    inline float reverberationTime (const RoomSpec& room, float absorption) noexcept
    {
        const auto alpha = juce::jlimit (0.05f, 0.9f, absorption);
        return 0.161f * room.volume() / juce::jmax (1.0f, room.surfaceArea() * alpha);
    }
} // namespace Physics

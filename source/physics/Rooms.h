#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

namespace Physics
{
    inline constexpr int numPlacements = 3;
    /** The presets' names. A cabinet that has been moved off all three is said to stand free
        (the page shows "Free"), which is why the third, the middle of the floor, is "Center". */
    inline constexpr std::array<const char*, 3> placementNames { "Corner", "Wall", "Center" };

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

        /** How far the cabinet is leaned back, its front turned up towards the ceiling,
            degrees. It pivots on the bottom edge of its back, as a cabinet on a tilt-back stand
            does, so its footprint on the floor is the same and only its aim changes. */
        float tiltDegrees = 0.0f;

        /** How high the cabinet's sound leaves from, metres off the floor
            (`CabinetLayout::soundHeightM`). */
        float sourceHeightM = 0.38f;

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

        /** The lean back, degrees: see `RoomSpec::tiltDegrees`. Not part of a preset; a preset
            moves the cabinet and leaves its lean alone. */
        float tiltDegrees = 0.0f;
    };

    /** The most a cabinet is leaned back. Past this it is not a cabinet on a stand but a
        cabinet on its back. */
    inline constexpr float maxTiltDegrees = 45.0f;

    /** The three placements the menu names, as places the cabinet can be moved to and
        then adjusted from. Corner is out in the corner facing the room diagonally; Wall
        is against the back wall, centred, facing into the room; Center is the middle of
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
                                  float cabinetWidthM, float cabinetDepthM, float sourceHeightM = 0.38f) noexcept
    {
        room.sourceHeightM = juce::jmax (0.05f, sourceHeightM);

        const auto bounds = placementBounds (room, cabinetWidthM, cabinetDepthM, placement.angleDegrees);

        room.positionX = bounds.maxX > bounds.minX
                       ? bounds.minX + juce::jlimit (0.0f, 1.0f, placement.x) * (bounds.maxX - bounds.minX)
                       : 0.5f * room.width;

        room.positionY = bounds.maxY > bounds.minY
                       ? bounds.minY + juce::jlimit (0.0f, 1.0f, placement.y) * (bounds.maxY - bounds.minY)
                       : 0.5f * room.depth;

        room.yawDegrees = juce::jlimit (-90.0f, 90.0f, placement.angleDegrees);
        room.tiltDegrees = juce::jlimit (0.0f, maxTiltDegrees, placement.tiltDegrees);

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

    //==============================================================================
    // Room microphones.
    //
    // A room microphone stands on the floor and is aimed at the cabinet. Where it stands is
    // a fraction of the floor it can reach, so it stays inside the room whatever size the
    // room control makes it: a fraction of zero is `roomMicMarginM` in from the left wall
    // and the back wall, a fraction of one is the same distance in from the right and the
    // front. The model and the picture both take their positions from these two functions.

    /** A point on the floor, or a pair of fractions of it -- which one is said by the
        function that returns it. Metres from the left wall and the back wall, or fractions
        of the usable floor on each axis. */
    struct RoomPoint
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    /** How high a room microphone is, metres off the floor: about where a listener's ear is
        when they stand in the room. Fixed: the control is where it stands, not how high. */
    inline constexpr float roomMicHeightM = 1.2f;

    /** How far a room microphone is kept from every wall, metres. A microphone against the
        wall hears the wall and nothing else, which is not what a room is for. */
    inline constexpr float roomMicMarginM = 0.3f;

    /** The three patterns the menu names, and the polar value each is: 0 is pressure
        (omnidirectional), 0.5 a cardioid and 1 a figure-of-eight, as in `MicSpec::polar`. */
    inline constexpr int numRoomMicPatterns = 3;
    inline constexpr std::array<const char*, 3> roomMicPatternNames { "Omni", "Cardioid", "Figure-8" };
    inline constexpr std::array<float, 3> roomMicPolars { 0.0f, 0.5f, 1.0f };

    /** The polar value of a room microphone pattern, by its index in `roomMicPatternNames`. */
    inline float roomMicPolar (int pattern) noexcept
    {
        return roomMicPolars[(size_t) juce::jlimit (0, numRoomMicPatterns - 1, pattern)];
    }

    /** The room microphones' starting settings.

        Microphone 1 starts where the old on-axis room microphone stood at the defaults: a
        4x12 against the back wall (cabinet X at the middle of the floor, angle zero), the
        room control at 0.45, so the room is 4.605 by 5.340 m, and the close microphone at
        its default 18.5 cm across the baffle. That put the room microphone 1.785 m out
        from the cabinet, at (2.118, 2.115) m, which is (0.454, 0.383) of the usable floor.

        Microphone 2 stands 0.6 m across the cabinet's axis from the cabinet's centre, with
        microphone 1's depth, so a pair starts as a spaced pair in front of the cabinet. The
        separation is 0.78 m, not 1.2 m: a mirror of microphone 1 about the axis would be
        0.37 m away, and reaching 1.2 m means moving microphone 1 off the place it had. */
    inline constexpr int defaultRoomMicMode = 0;
    inline constexpr int defaultRoomMicPattern = 1;
    inline constexpr std::array<RoomPoint, 2> defaultRoomMics {{ { 0.454f, 0.383f },
                                                                 { 0.650f, 0.383f } }};

    /** Where a room microphone stands on the floor of `room` for the fractions `fx` and
        `fy` of the usable floor, in metres from the left wall and the back wall. The
        fractions are held to zero and one, so a microphone never leaves the room. */
    inline RoomPoint roomMicPosition (const RoomSpec& room, float fx, float fy) noexcept
    {
        const auto spanX = juce::jmax (0.0f, room.width - 2.0f * roomMicMarginM);
        const auto spanY = juce::jmax (0.0f, room.depth - 2.0f * roomMicMarginM);

        return { roomMicMarginM + juce::jlimit (0.0f, 1.0f, fx) * spanX,
                 roomMicMarginM + juce::jlimit (0.0f, 1.0f, fy) * spanY };
    }

    /** The inverse of `roomMicPosition`: the fractions that put a room microphone at `xM`,
        `yM` metres from the left wall and the back wall, held to the usable floor. A room
        too small for the margins gives the middle of it, as `placeCabinet` does. */
    inline RoomPoint roomMicFractions (const RoomSpec& room, float xM, float yM) noexcept
    {
        const auto spanX = room.width - 2.0f * roomMicMarginM;
        const auto spanY = room.depth - 2.0f * roomMicMarginM;

        const auto fraction = [] (float at, float span)
        {
            return span > 0.0f ? juce::jlimit (0.0f, 1.0f, (at - roomMicMarginM) / span) : 0.5f;
        };

        return { fraction (xM, spanX), fraction (yM, spanY) };
    }

    /** Sabine's reverberation time from the room and how absorbent it is. */
    inline float reverberationTime (const RoomSpec& room, float absorption) noexcept
    {
        const auto alpha = juce::jlimit (0.05f, 0.9f, absorption);
        return 0.161f * room.volume() / juce::jmax (1.0f, room.surfaceArea() * alpha);
    }
} // namespace Physics

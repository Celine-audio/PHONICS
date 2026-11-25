#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <dsp/Room.h>
#include <physics/Rooms.h>

#include <cmath>

/*
    The picture of the room and the room the model builds are the same numbers: a room
    microphone's place on the floor and its aim are taken from `Physics::roomMicPosition` and
    `Room::roomMicrophone`, and the drag on the picture is taken back into the placement through
    `placementAt`. These cases hold the two to each other, so a change to either side that the
    other does not follow fails here rather than in a picture someone has to notice is wrong.
*/

TEST_CASE ("A room microphone is aimed at the cabinet's source, wherever it stands", "[room]")
{
    for (const auto size : { 0.0f, 0.45f, 1.0f })
        for (const auto angle : { 0.0f, 30.0f, -60.0f, 90.0f })
            for (const auto fx : { 0.0f, 0.4f, 1.0f })
                for (const auto fy : { 0.0f, 0.5f, 1.0f })
                {
                    const auto room = Physics::placeCabinet (Physics::roomFor (size), { 0.5f, 0.3f, angle }, 0.78f, 0.36f);
                    const auto source = Room::sourcePosition (room);
                    const auto mic = Room::roomMicrophone (room, { fx, fy });

                    // Standing at the height the parameters say, and not on the cabinet's source.
                    REQUIRE_THAT (mic.position.z, Catch::Matchers::WithinAbs (Physics::roomMicHeightM, 1.0e-4));

                    // Aimed at the source: the axis is the unit vector from the microphone to it.
                    const auto dx = source.x - mic.position.x;
                    const auto dy = source.y - mic.position.y;
                    const auto dz = source.z - mic.position.z;
                    const auto length = std::sqrt (dx * dx + dy * dy + dz * dz);

                    INFO ("size " << size << " angle " << angle << " fx " << fx << " fy " << fy);
                    REQUIRE_THAT (mic.axis.x, Catch::Matchers::WithinAbs (dx / length, 1.0e-4));
                    REQUIRE_THAT (mic.axis.y, Catch::Matchers::WithinAbs (dy / length, 1.0e-4));
                    REQUIRE_THAT (mic.axis.z, Catch::Matchers::WithinAbs (dz / length, 1.0e-4));
                    REQUIRE_THAT (std::sqrt (mic.axis.x * mic.axis.x + mic.axis.y * mic.axis.y + mic.axis.z * mic.axis.z),
                                  Catch::Matchers::WithinAbs (1.0, 1.0e-4));
                }
}

TEST_CASE ("A room microphone's fractions and its place on the floor are the same numbers", "[room]")
{
    for (const auto size : { 0.0f, 0.45f, 1.0f })
    {
        const auto room = Physics::roomFor (size);

        for (const auto fx : { 0.0f, 0.25f, 0.454f, 0.9f, 1.0f })
            for (const auto fy : { 0.0f, 0.383f, 1.0f })
            {
                const auto floor = Physics::roomMicPosition (room, fx, fy);
                const auto back = Physics::roomMicFractions (room, floor.x, floor.y);

                INFO ("size " << size << " fx " << fx << " fy " << fy);
                REQUIRE_THAT (back.x, Catch::Matchers::WithinAbs (fx, 1.0e-4));
                REQUIRE_THAT (back.y, Catch::Matchers::WithinAbs (fy, 1.0e-4));
            }
    }
}

TEST_CASE ("A room microphone is kept inside the walls, whatever its fractions", "[room]")
{
    // Fractions past the ends of the floor are held to it, and the margin is kept from every
    // wall: a microphone against a wall hears the wall, and that is not what a room is for.
    for (const auto size : { 0.0f, 1.0f })
    {
        const auto room = Physics::roomFor (size);

        for (const auto fx : { -1.0f, 0.0f, 1.0f, 3.0f })
            for (const auto fy : { -1.0f, 0.0f, 1.0f, 3.0f })
            {
                const auto floor = Physics::roomMicPosition (room, fx, fy);

                REQUIRE (floor.x >= Physics::roomMicMarginM - 1.0e-5f);
                REQUIRE (floor.x <= room.width - Physics::roomMicMarginM + 1.0e-5f);
                REQUIRE (floor.y >= Physics::roomMicMarginM - 1.0e-5f);
                REQUIRE (floor.y <= room.depth - Physics::roomMicMarginM + 1.0e-5f);
            }
    }
}

TEST_CASE ("The default room microphones stand where the old on-axis one stood", "[room]")
{
    // A 4x12 on the back wall, facing into the room, at the defaults: the room is 4.605 by
    // 5.340 m, and the old room microphone stood 1.785 m out at (2.118, 2.115) m.
    const auto room = Physics::placeCabinet (Physics::roomFor (0.45f), { 0.5f, 0.0f, 0.0f }, 0.78f, 0.36f);
    const auto mic = Room::roomMicrophone (room, Physics::defaultRoomMics[0]);

    REQUIRE_THAT (mic.position.x, Catch::Matchers::WithinAbs (2.118, 0.002));
    REQUIRE_THAT (mic.position.y, Catch::Matchers::WithinAbs (2.115, 0.002));

    // Out along the cabinet's front by the old distance, and across by the close microphone's
    // offset: 1.785 m and 0.185 m to the left of the cabinet's centre.
    REQUIRE_THAT (mic.position.y - room.positionY, Catch::Matchers::WithinAbs (1.785, 0.002));
    REQUIRE_THAT (mic.position.x - room.positionX, Catch::Matchers::WithinAbs (-0.185, 0.002));
}

TEST_CASE ("Dragging the cabinet to a place and back gives the same placement")
{
    const auto cabinetWidth = 0.78f, cabinetDepth = 0.36f;

    for (const auto angle : { 0.0f, 45.0f, -70.0f })
        for (const auto x : { 0.0f, 0.3f, 0.5f, 1.0f })
            for (const auto y : { 0.0f, 0.4f, 1.0f })
            {
                const auto room = Physics::roomFor (0.6f);
                const auto placed = Physics::placeCabinet (room, { x, y, angle }, cabinetWidth, cabinetDepth);
                const auto back = Physics::placementAt (room, placed.positionX, placed.positionY,
                                                        cabinetWidth, cabinetDepth, angle);

                INFO ("x " << x << " y " << y << " angle " << angle);
                REQUIRE_THAT (back.x, Catch::Matchers::WithinAbs (x, 1.0e-4));
                REQUIRE_THAT (back.y, Catch::Matchers::WithinAbs (y, 1.0e-4));
                REQUIRE_THAT (back.angleDegrees, Catch::Matchers::WithinAbs (angle, 1.0e-4));
            }
}

TEST_CASE ("A drag past a wall stops at the wall")
{
    const auto room = Physics::roomFor (0.45f);
    const auto placement = Physics::placementAt (room, 100.0f, -100.0f, 0.78f, 0.36f, 0.0f);

    REQUIRE_THAT (placement.x, Catch::Matchers::WithinAbs (1.0, 1.0e-6));
    REQUIRE_THAT (placement.y, Catch::Matchers::WithinAbs (0.0, 1.0e-6));
}

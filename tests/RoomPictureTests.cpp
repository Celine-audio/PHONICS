#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <dsp/Room.h>
#include <physics/Rooms.h>

/*
    The picture of the room and the room the model builds are the same numbers: the room
    microphone and the cabinet's source are taken from `Room`, and the drag on the picture is
    taken back into the placement through `placementAt`. These cases hold the two to each
    other, so a change to either side that the other does not follow fails here rather than
    in a picture someone has to notice is wrong.
*/

TEST_CASE ("The room microphone stands on the cabinet's axis, however the cabinet is turned")
{
    constexpr float size = 0.45f;

    for (const auto angle : { 0.0f, 30.0f, -60.0f, 90.0f })
    {
        const auto room = Physics::placeCabinet (Physics::roomFor (size), { 0.5f, 0.3f, angle }, 0.78f, 0.36f);
        const auto source = Room::sourcePosition (room);
        const auto mic = Room::roomMicrophonePosition (room, { 0.0f, 0.0f }, size);

        const auto dx = mic.x - source.x, dy = mic.y - source.y;
        const auto yaw = juce::degreesToRadians (angle);
        const auto along = dx * std::sin (yaw) + dy * std::cos (yaw);
        const auto across = dx * std::cos (yaw) - dy * std::sin (yaw);

        INFO ("angle " << angle);
        REQUIRE_THAT (across, Catch::Matchers::WithinAbs (0.0, 1.0e-4));
        REQUIRE_THAT (along, Catch::Matchers::WithinAbs (Room::microphoneDistance (size), 1.0e-4));
        REQUIRE_THAT (mic.z, Catch::Matchers::WithinAbs (Room::sourceHeightM, 1.0e-4));
    }
}

TEST_CASE ("The room microphone follows the close microphone's offset across the baffle")
{
    const auto room = Physics::placeCabinet (Physics::roomFor (0.45f), { 0.5f, 0.3f, 30.0f }, 0.78f, 0.36f);
    const auto centre = Room::roomMicrophonePosition (room, { 0.0f, 0.0f }, 0.45f);
    const auto moved = Room::roomMicrophonePosition (room, { 0.2f, 0.0f }, 0.45f);

    // Sideways along the baffle, which is the cabinet's right-hand axis.
    const auto yaw = juce::degreesToRadians (30.0f);
    REQUIRE_THAT ((moved.x - centre.x) * std::cos (yaw) - (moved.y - centre.y) * std::sin (yaw),
                  Catch::Matchers::WithinAbs (0.2, 1.0e-4));
}

TEST_CASE ("The room microphone is kept inside the walls")
{
    // A cabinet pushed against the far wall and turned at it: the microphone would be
    // outside the room if the model did not hold it, and it is held 0.3 m in.
    const auto room = Physics::placeCabinet (Physics::roomFor (1.0f), { 0.5f, 1.0f, -90.0f }, 0.78f, 0.36f);
    const auto mic = Room::roomMicrophonePosition (room, { 0.0f, 0.0f }, 1.0f);

    REQUIRE (mic.x >= 0.3f);
    REQUIRE (mic.x <= room.width - 0.3f);
    REQUIRE (mic.y >= 0.3f);
    REQUIRE (mic.y <= room.depth - 0.3f);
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

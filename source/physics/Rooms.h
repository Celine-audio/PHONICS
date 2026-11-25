#pragma once

#include <juce_core/juce_core.h>

#include <array>

namespace Physics
{
    inline constexpr int numPlacements = 3;
    inline constexpr std::array<const char*, 3> placementNames { "Corner", "Wall", "Free" };

    /** The room the cabinet stands in. Sizes are metres; the interface gives three
        choices, and each is this box. A studio's live room, not a concert hall. */
    struct RoomSpec
    {
        float width = 4.4f;
        float depth = 5.2f;
        float height = 2.7f;
        float positionX = 1.0f;
        float positionY = 0.9f;
        float surfaceArea() const noexcept { return 2.0f * (width * depth + width * height + depth * height); }
        float volume() const noexcept { return width * depth * height; }
    };

    /** The three placements, as a fraction of the wall from the corner. */
    inline RoomSpec roomFor (float size, int placement) noexcept
    {
        RoomSpec room;

        room.width = 3.3f + 2.9f * juce::jlimit (0.0f, 1.0f, size);
        room.depth = 3.9f + 3.2f * juce::jlimit (0.0f, 1.0f, size);
        room.height = 2.45f + 0.75f * juce::jlimit (0.0f, 1.0f, size);

        switch (placement)
        {
            case 0:  // jammed into a corner: loudest, most coloured
                room.positionX = 0.22f;
                room.positionY = 0.22f;
                break;

            case 2:  // out in the middle of the floor
                room.positionX = 0.50f * room.width;
                room.positionY = 0.55f * room.depth;
                break;

            default: // against a wall
                room.positionX = 0.50f * room.width;
                room.positionY = 0.16f;
                break;
        }

        return room;
    }

    /** Sabine's reverberation time from the room and how absorbent it is. */
    inline float reverberationTime (const RoomSpec& room, float absorption) noexcept
    {
        const auto alpha = juce::jlimit (0.05f, 0.9f, absorption);
        return 0.161f * room.volume() / juce::jmax (1.0f, room.surfaceArea() * alpha);
    }
} // namespace Physics

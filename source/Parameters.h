#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

/**
    The plugin's parameters: their IDs in one place, and the layout that declares them.
    Everything that reads a parameter goes through ParamID rather than a string
    literal, so a typo is a compile error instead of a null pointer at runtime.
*/
namespace ParamID
{
    inline constexpr auto bypass     = "bypass";
    inline constexpr auto outputGain = "outputGain";

    //==============================================================================
    // The model. Named `phys` so a generic host editor's names stay short enough to
    // read in a column.

    inline constexpr auto physCabinet = "physCabinet";

    /** Whether the model runs the preset `physCabinet` names or the cabinet built in the
        cab builder. The built cabinet itself is not a parameter -- eight positions and a
        size each is not something a host can automate meaningfully -- and is kept in the
        state as a child of its own (see PluginProcessor::setCustomLayout). */
    inline constexpr auto physCustom = "physCustom";

    /** The box rather than the model: which twelve-inch speaker is bolted into it, what
        its panels are made of, and whether the back is on. Three parameters because a
        player compares cabinets, not models of cabinets -- and because a session that
        remembered the sound but not the box would not be the same rig. */
    inline constexpr auto physSpeaker = "physSpeaker";
    inline constexpr auto physBack = "physBack";
    inline constexpr auto physMaterial = "physMaterial";
    inline constexpr auto physDrive = "physDrive";
    inline constexpr auto physRoomMix = "physRoomMix";
    inline constexpr auto physRoomSize = "physRoomSize";
    inline constexpr auto physRoomDamping = "physRoomDamping";

    /** Where the cabinet stands in the room, and how it is turned. Continuous: the cabinet
        is moved, not swapped. The placement chooser below is a preset that sets these, and
        the model does not read it. */
    inline constexpr auto physCabX = "physCabX";
    inline constexpr auto physCabY = "physCabY";
    inline constexpr auto physCabAngle = "physCabAngle";
    inline constexpr auto physRoomPlacement = "physRoomPlacement";

    //==============================================================================
    // The microphones. Microphone 1 keeps the IDs sessions have always saved; microphones
    // 2 to 4 are added beside it, and are off until they are turned on. Each one has the
    // same eight controls, and `mic` below is how code finds them: it never builds an ID
    // from a string.

    inline constexpr auto physMic = "physMic";
    inline constexpr auto physDistance = "physDistance";
    inline constexpr auto physOffsetX = "physOffsetX";
    inline constexpr auto physOffsetY = "physOffsetY";
    inline constexpr auto physAngle = "physAngle";
    inline constexpr auto physLevel1 = "physLevel1";
    inline constexpr auto physInvert1 = "physInvert1";

    /** The IDs of one close microphone's controls. `enabled` is nullptr for microphone 1,
        which is always on. */
    struct MicIDs
    {
        const char* enabled;
        const char* model;
        const char* distance;
        const char* offsetX;
        const char* offsetY;
        const char* angle;
        const char* level;
        const char* invert;
    };

    inline constexpr std::array<MicIDs, 4> mic {{
        { nullptr,       physMic,  physDistance,  physOffsetX,  physOffsetY,  physAngle,  physLevel1,  physInvert1 },
        { "physMicOn2",  "physMic2", "physDistance2", "physOffsetX2", "physOffsetY2", "physAngle2", "physLevel2", "physInvert2" },
        { "physMicOn3",  "physMic3", "physDistance3", "physOffsetX3", "physOffsetY3", "physAngle3", "physLevel3", "physInvert3" },
        { "physMicOn4",  "physMic4", "physDistance4", "physOffsetX4", "physOffsetY4", "physAngle4", "physLevel4", "physInvert4" }
    }};

    /** The cabinet and microphone the plugin opens on: a 4x12 with a small dynamic seven
        centimetres from the cone, which is where every guitar record starts. */
    inline constexpr int defaultCabinet = 3;
    inline constexpr int defaultMic = 0;

    /** A closed box of birch with the speaker that cabinet is known for in it. */
    inline constexpr int defaultSpeaker = 0;
    inline constexpr int defaultMaterial = 0;

    /** On the first cone rather than the middle of the baffle. */
    inline constexpr float defaultOffsetXCm = -18.5f;
    inline constexpr float defaultOffsetYCm = 18.5f;
}

namespace Parameters
{
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}

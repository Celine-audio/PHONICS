#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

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
    inline constexpr auto physMic = "physMic";

    /** The box rather than the model: which twelve-inch speaker is bolted into it, what
        its panels are made of, and whether the back is on. Three parameters because a
        player compares cabinets, not models of cabinets -- and because a session that
        remembered the sound but not the box would not be the same rig. */
    inline constexpr auto physSpeaker = "physSpeaker";
    inline constexpr auto physBack = "physBack";
    inline constexpr auto physMaterial = "physMaterial";
    inline constexpr auto physDistance = "physDistance";
    inline constexpr auto physOffsetX = "physOffsetX";
    inline constexpr auto physOffsetY = "physOffsetY";
    inline constexpr auto physAngle = "physAngle";
    inline constexpr auto physDrive = "physDrive";
    inline constexpr auto physRoomMix = "physRoomMix";
    inline constexpr auto physRoomSize = "physRoomSize";
    inline constexpr auto physRoomDamping = "physRoomDamping";
    inline constexpr auto physRoomPlacement = "physRoomPlacement";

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

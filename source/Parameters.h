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

    /** Stereo (mono sum in, stereo out with mic panning and optional stereo room pair)
        or Dual Mono (independent L/R processing, panning and stereo room locked to mono). */
    inline constexpr auto routing    = "routing";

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
    inline constexpr auto physSpeaker10 = "physSpeaker10";
    inline constexpr auto physBack = "physBack";
    inline constexpr auto physMaterial = "physMaterial";
    inline constexpr auto physDrive = "physDrive";
    inline constexpr auto physAmpImpedance = "physAmpImpedance";
    inline constexpr auto physAmpResonance = "physAmpResonance";
    inline constexpr auto physAmpPresence = "physAmpPresence";
    inline constexpr auto physRoomMix = "physRoomMix";
    inline constexpr auto physRoomSize = "physRoomSize";
    inline constexpr auto physRoomDamping = "physRoomDamping";

    /** Where the cabinet stands in the room, and how it is turned. Continuous: the cabinet
        is moved, not swapped. The placement chooser below is a preset that sets these, and
        the model does not read it. */
    inline constexpr auto physCabX = "physCabX";
    inline constexpr auto physCabY = "physCabY";
    inline constexpr auto physCabAngle = "physCabAngle";

    /** How far the cabinet is leaned back, degrees: see Physics::RoomSpec::tiltDegrees. */
    inline constexpr auto physCabTilt = "physCabTilt";

    /** The room microphones: one or a pair (`physRoomMicMode`, 0 Mono and 1 Pair), their
        pattern (`physRoomMicPattern`, an index into `Physics::roomMicPatternNames`), and where
        each stands on the floor, as fractions of the usable floor. Microphone 2 is heard only
        in a pair, but its position is kept either way. */
    inline constexpr auto physRoomMicMode = "physRoomMicMode";
    inline constexpr auto physRoomMicPattern = "physRoomMicPattern";
    inline constexpr auto physRoomMicX = "physRoomMicX";
    inline constexpr auto physRoomMicY = "physRoomMicY";
    inline constexpr auto physRoomMic2X = "physRoomMic2X";
    inline constexpr auto physRoomMic2Y = "physRoomMic2Y";

    //==============================================================================
    // The microphones. Microphone 1 keeps the IDs sessions have always saved; microphones
    // 2 to 4 are added beside it, and are off until they are turned on. Every one of them
    // has the same nine controls, switch included, and `mic` below is how code finds them:
    // it never builds an ID from a string.

    inline constexpr auto physMic = "physMic";
    inline constexpr auto physMicOn1 = "physMicOn1";
    inline constexpr auto physDistance = "physDistance";
    inline constexpr auto physOffsetX = "physOffsetX";
    inline constexpr auto physOffsetY = "physOffsetY";
    inline constexpr auto physAngle = "physAngle";

    /** Microphone 1's aim up or down, degrees, as `physAngle` is its aim left or right. */
    inline constexpr auto physAngleV = "physAngleV";
    inline constexpr auto physLevel1 = "physLevel1";
    inline constexpr auto physPan1 = "physPan1";
    inline constexpr auto physInvert1 = "physInvert1";
    inline constexpr auto physMicRear1 = "physMicRear1";

    /** The IDs of one close microphone's controls. Every microphone has a switch, microphone
        1 included. */
    struct MicIDs
    {
        const char* enabled;
        const char* model;
        const char* distance;
        const char* offsetX;
        const char* offsetY;
        const char* angle;
        const char* angleV;
        const char* level;
        const char* pan;
        const char* invert;
        const char* rear;
    };

    inline constexpr std::array<MicIDs, 4> mic {{
        { physMicOn1,    physMic,  physDistance,  physOffsetX,  physOffsetY,  physAngle,  physAngleV,   physLevel1,  physPan1,    physInvert1,  physMicRear1 },
        { "physMicOn2",  "physMic2", "physDistance2", "physOffsetX2", "physOffsetY2", "physAngle2", "physAngleV2", "physLevel2", "physPan2", "physInvert2", "physMicRear2" },
        { "physMicOn3",  "physMic3", "physDistance3", "physOffsetX3", "physOffsetY3", "physAngle3", "physAngleV3", "physLevel3", "physPan3", "physInvert3", "physMicRear3" },
        { "physMicOn4",  "physMic4", "physDistance4", "physOffsetX4", "physOffsetY4", "physAngle4", "physAngleV4", "physLevel4", "physPan4", "physInvert4", "physMicRear4" }
    }};

    /** The cabinet and microphone the plugin opens on: a 4x12 with a small dynamic seven
        centimetres from the cone, which is where every guitar record starts. */
    inline constexpr int defaultCabinet = 6;   // the straight Traditional 4x12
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

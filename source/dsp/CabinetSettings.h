#pragma once

#include "physics/Amplifiers.h"
#include "physics/CabinetLayout.h"
#include "physics/Rooms.h"

#include <array>

/** Everything the plugin's controls decide about the model, as one value.

    Some of it is structural -- a different cabinet, capsule, speaker, material or back is
    a different model, and the model fades to rebuild it -- and the rest is continuous and
    walked to (`PhysicalCabinet::setSettings` says which is which). */
struct CabinetSettings
{
    /** How many close microphones the model carries. Each one has a switch, the first
        included. The first is the primary: it sets the level the room's share is scaled
        against, which is kept whether or not it is on, so the room does not move when it is
        switched off. */
    static constexpr int maxMics = 4;

    /** One close microphone: which capsule, where it stands in front of the baffle, and
        how it is mixed. Switching a microphone on or off, and moving it, are continuous;
        changing its model is not, because a capsule is a different model. */
    struct Mic
    {
        /** Whether the microphone is on. Off, its close output is silent and it is not run. */
        bool enabled = false;

        /** An index into `Physics::mics`. */
        int model = 0;

        /** Cone to capsule, in centimetres: the number the control shows, cloth and all.
            The engine subtracts `grilleDepthM` where it needs the gap itself. */
        float distanceCm = 7.0f;
        float offsetXCm = 0.0f;
        float offsetYCm = 0.0f;

        /** The aim off the square: `angleDegrees` turns the capsule left or right across the
            baffle (positive towards +x), `elevationDegrees` up or down (positive towards the
            top of the cabinet). */
        float angleDegrees = 0.0f;
        float elevationDegrees = 0.0f;

        /** The microphone's own level, and whether its polarity is flipped. Flipping the
            polarity of a microphone beside another one cancels what they hear in common. */
        float levelDb = 0.0f;
        bool invert = false;

        bool operator== (const Mic& other) const noexcept
        {
            using juce::exactlyEqual;

            return enabled == other.enabled
                && model == other.model
                && exactlyEqual (distanceCm, other.distanceCm)
                && exactlyEqual (offsetXCm, other.offsetXCm)
                && exactlyEqual (offsetYCm, other.offsetYCm)
                && exactlyEqual (angleDegrees, other.angleDegrees)
                && exactlyEqual (elevationDegrees, other.elevationDegrees)
                && exactlyEqual (levelDb, other.levelDb)
                && invert == other.invert;
        }

        bool operator!= (const Mic& other) const noexcept { return ! (*this == other); }
    };

    int cabinet = 0;

    /** The microphones. `mics[0]` is the primary; every one is on whatever its `enabled` says. */
    std::array<Mic, maxMics> mics { { Mic { true }, Mic {}, Mic {}, Mic {} } };

    float driveDb = 0.0f;

    /** The amplifier's output impedance, as shares of the speaker's nominal impedance: the
        midband's, and what is added at the bottom and the top (`Physics::AmplifierShape`,
        `Motor::setAmplifier`). Continuous: walked, the motion carrying on. */
    float ampImpedance = 0.0f;
    float ampResonance = 0.0f;
    float ampPresence = 0.0f;

    Physics::AmplifierShape amplifierShape() const noexcept { return { ampImpedance, ampResonance, ampPresence }; }

    /** The speaker's impedance shape, as ratios of its table's own (`Physics::SpeakerShape`,
        `Motor::setSpeakerShape`): its resonance, how tall the resonance stands, its coil's
        inductance. Every speaker in the box takes the same. Continuous: walked. */
    float speakerResonance = 1.0f;
    float speakerPeak = 1.0f;
    float speakerCoil = 1.0f;

    Physics::SpeakerShape speakerShape() const noexcept { return { speakerResonance, speakerPeak, speakerCoil }; }

    /** Which twelve-inch speaker is in the box, for the cabinets that take one. */
    int speaker = 0;

    /** Which ten-inch speaker, likewise: every ten in the box is this one. */
    int speaker10 = 0;

    /** The panels, from Physics::materials. */
    int material = 0;

    /** Whether the back is off: an open box leaks its bottom octave and lets the rear of
        the cone reach the microphone a millisecond late and out of phase. */
    bool openBack = false;

    float roomMix = 0.35f;
    float roomSize = 0.45f;
    float roomDamping = 0.4f;

    /** Where the cabinet stands in the room: across it and out from the back wall, as
        fractions of the free floor, and which way its front is turned. See
        `Physics::placeCabinet`. Continuous, and the room is rebuilt when they move. */
    float cabX = 0.5f;
    float cabY = 0.0f;
    float cabAngleDegrees = 0.0f;

    /** How far the cabinet is leaned back, degrees (`Physics::RoomSpec::tiltDegrees`).
        Continuous, and the room is rebuilt when it moves. */
    float cabTiltDegrees = 0.0f;

    /** The room microphones: `roomMicMode` is 0 for one (Mono) and 1 for a pair (Pair), and
        `roomMicPattern` is an index into `Physics::roomMicPatternNames`. Both are structural:
        changing either is a different room, and the model fades to make it. */
    int roomMicMode = Physics::defaultRoomMicMode;
    int roomMicPattern = Physics::defaultRoomMicPattern;

    /** Where each room microphone stands on the floor, as fractions of the usable floor (see
        `Physics::roomMicPosition`). Continuous: walked to, and the room rebuilt as they move.
        Microphone 2 is only heard in a pair, but is built and moved either way, so switching
        to a pair is a fade and not a rebuild. */
    std::array<Physics::RoomPoint, 2> roomMics = Physics::defaultRoomMics;

    /** A cabinet built in the cab builder rather than the preset `cabinet` names. When
        false, the model runs `Physics::layoutFor (cabinet)` and `layout` is ignored. */
    bool customLayout = false;
    Physics::CabinetLayout layout;

    /** The cabinet the model runs: the built one, or the preset as a layout. */
    Physics::CabinetLayout effectiveLayout() const noexcept
    {
        return customLayout ? layout : Physics::layoutFor (cabinet);
    }

    /** The room the cabinet stands in, with the cabinet placed in it as the controls say: the
        same room the model builds, for the picture and for anything that places a room
        microphone against it. */
    Physics::RoomSpec placedRoom() const noexcept
    {
        const auto cabinetLayout = effectiveLayout();

        return Physics::placeCabinet (Physics::roomFor (roomSize),
                                      { cabX, cabY, cabAngleDegrees, cabTiltDegrees },
                                      cabinetLayout.widthM, cabinetLayout.depthM, cabinetLayout.soundHeightM());
    }

    /** A microphone's position on the baffle, metres from its centre, held to the
        parameters' own ranges: the widest baffle is 0.8 m and the tallest 1.2 m. */
    Physics::Point2 microphoneOffset (int slot) const noexcept
    {
        const auto& mic = mics[(size_t) slot];

        return { juce::jlimit (-0.40f, 0.40f, mic.offsetXCm * 0.01f),
                 juce::jlimit (-0.60f, 0.60f, mic.offsetYCm * 0.01f) };
    }

    /** Whether going from this to `next` is a different model rather than a different
        number in this one: the motor's constants, the panels' frequencies, the box's
        volume and each capsule change with these, so they cannot be walked to. A close
        microphone that is off in both is not in the model, so its model may change
        freely; it is rebuilt as it is switched on. */
    bool isStructurallyDifferentFrom (const CabinetSettings& next) const noexcept
    {
        // The cabinet. A different preset is a different cabinet. A built one edited -- a size, a
        // speaker's place, a port's length, the slant, the openness -- is the same cabinet with
        // different numbers, walked to (`settle`), unless what it is made of changed. And going
        // from a preset to building on it changes nothing at all until something is edited.
        const auto presetToPreset = ! customLayout && ! next.customLayout && next.cabinet != cabinet;
        const auto box = effectiveLayout(), nextBox = next.effectiveLayout();
        const auto switchedAndDifferent = customLayout != next.customLayout && box != nextBox;

        if (presetToPreset || switchedAndDifferent || ! Physics::sameMakeUp (box, nextBox))
            return true;

        if (next.speaker != speaker
            || next.speaker10 != speaker10
            || next.material != material
            || next.openBack != openBack
            || next.roomMicMode != roomMicMode
            || next.roomMicPattern != roomMicPattern)
            return true;

        for (int i = 0; i < maxMics; ++i)
        {
            const auto& from = mics[(size_t) i];
            const auto& to = next.mics[(size_t) i];

            if (from.model != to.model && (from.enabled || to.enabled))
                return true;
        }

        return false;
    }

    bool operator== (const CabinetSettings& other) const noexcept
    {
        using juce::exactlyEqual;

        return customLayout == other.customLayout
            && (! customLayout || layout == other.layout)
            && cabinet == other.cabinet
            && mics == other.mics
            && exactlyEqual (driveDb, other.driveDb)
            && exactlyEqual (ampImpedance, other.ampImpedance)
            && exactlyEqual (ampResonance, other.ampResonance)
            && exactlyEqual (ampPresence, other.ampPresence)
            && exactlyEqual (speakerResonance, other.speakerResonance)
            && exactlyEqual (speakerPeak, other.speakerPeak)
            && exactlyEqual (speakerCoil, other.speakerCoil)
            && speaker == other.speaker
            && speaker10 == other.speaker10
            && material == other.material
            && openBack == other.openBack
            && exactlyEqual (roomMix, other.roomMix)
            && exactlyEqual (roomSize, other.roomSize)
            && exactlyEqual (roomDamping, other.roomDamping)
            && exactlyEqual (cabX, other.cabX)
            && exactlyEqual (cabY, other.cabY)
            && exactlyEqual (cabAngleDegrees, other.cabAngleDegrees)
            && exactlyEqual (cabTiltDegrees, other.cabTiltDegrees)
            && roomMicMode == other.roomMicMode
            && roomMicPattern == other.roomMicPattern
            && exactlyEqual (roomMics[0].x, other.roomMics[0].x)
            && exactlyEqual (roomMics[0].y, other.roomMics[0].y)
            && exactlyEqual (roomMics[1].x, other.roomMics[1].x)
            && exactlyEqual (roomMics[1].y, other.roomMics[1].y);
    }

    bool operator!= (const CabinetSettings& other) const noexcept { return ! (*this == other); }
};

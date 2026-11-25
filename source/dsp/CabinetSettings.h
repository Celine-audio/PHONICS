#pragma once

#include "physics/CabinetLayout.h"

#include <array>

/** Everything the plugin's controls decide about the model, as one value.

    Some of it is structural -- a different cabinet, capsule, speaker, material or back is
    a different model, and the model fades to rebuild it -- and the rest is continuous and
    walked to (`PhysicalCabinet::setSettings` says which is which). */
struct CabinetSettings
{
    /** How many close microphones the model carries. The first is the primary: it is
        always on, and the room hears it. */
    static constexpr int maxMics = 4;

    /** One close microphone: which capsule, where it stands in front of the baffle, and
        how it is mixed. Switching a microphone on or off, and moving it, are continuous;
        changing its model is not, because a capsule is a different model. */
    struct Mic
    {
        /** Ignored for the primary, which is always on. */
        bool enabled = false;

        /** An index into `Physics::mics`. */
        int model = 0;

        /** Cone to capsule, in centimetres: the number the control shows, cloth and all.
            The engine subtracts `grilleDepthM` where it needs the gap itself. */
        float distanceCm = 7.0f;
        float offsetXCm = 0.0f;
        float offsetYCm = 0.0f;
        float angleDegrees = 0.0f;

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
                && exactlyEqual (levelDb, other.levelDb)
                && invert == other.invert;
        }

        bool operator!= (const Mic& other) const noexcept { return ! (*this == other); }
    };

    int cabinet = 0;

    /** The microphones. `mics[0]` is the primary and is on whatever its `enabled` says. */
    std::array<Mic, maxMics> mics { { Mic { true }, Mic {}, Mic {}, Mic {} } };

    float driveDb = 0.0f;

    /** Which twelve-inch speaker is in the box, for the cabinets that take one. */
    int speaker = 0;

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

    /** A cabinet built in the cab builder rather than the preset `cabinet` names. When
        false, the model runs `Physics::layoutFor (cabinet)` and `layout` is ignored. */
    bool customLayout = false;
    Physics::CabinetLayout layout;

    /** The cabinet the model runs: the built one, or the preset as a layout. */
    Physics::CabinetLayout effectiveLayout() const noexcept
    {
        return customLayout ? layout : Physics::layoutFor (cabinet);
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
        if (next.cabinet != cabinet
            || next.customLayout != customLayout
            || (next.customLayout && next.layout != layout)
            || next.speaker != speaker
            || next.material != material
            || next.openBack != openBack)
            return true;

        for (int i = 0; i < maxMics; ++i)
        {
            const auto& from = mics[(size_t) i];
            const auto& to = next.mics[(size_t) i];

            if (from.model != to.model && (i == 0 || from.enabled || to.enabled))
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
            && speaker == other.speaker
            && material == other.material
            && openBack == other.openBack
            && exactlyEqual (roomMix, other.roomMix)
            && exactlyEqual (roomSize, other.roomSize)
            && exactlyEqual (roomDamping, other.roomDamping)
            && exactlyEqual (cabX, other.cabX)
            && exactlyEqual (cabY, other.cabY)
            && exactlyEqual (cabAngleDegrees, other.cabAngleDegrees);
    }

    bool operator!= (const CabinetSettings& other) const noexcept { return ! (*this == other); }
};

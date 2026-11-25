#pragma once

#include "physics/CabinetLayout.h"

/** Everything the plugin's controls decide about the model, as one value.

    Some of it is structural -- a different cabinet, capsule, speaker, material, back or
    placement is a different model, and the model fades to rebuild it -- and the rest is
    continuous and walked to (`PhysicalCabinet::setSettings` says which is which). */
struct CabinetSettings
{
    int cabinet = 0;
    int mic = 0;

    /** Cone to capsule, in centimetres: the number the control shows, cloth and all. The
        engine subtracts `grilleDepthM` where it needs the gap itself. */
    float distanceCm = 7.0f;
    float offsetXCm = 0.0f;
    float offsetYCm = 0.0f;
    float angleDegrees = 0.0f;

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
    int roomPlacement = 1;

    /** A cabinet built in the cab builder rather than the preset `cabinet` names. When
        false, the model runs `Physics::layoutFor (cabinet)` and `layout` is ignored. */
    bool customLayout = false;
    Physics::CabinetLayout layout;

    /** The cabinet the model runs: the built one, or the preset as a layout. */
    Physics::CabinetLayout effectiveLayout() const noexcept
    {
        return customLayout ? layout : Physics::layoutFor (cabinet);
    }

    /** The microphone's position on the baffle, metres from its centre, held to the
        parameters' own ranges: the widest baffle is 0.8 m and the tallest 1.2 m. */
    Physics::Point2 microphoneOffset() const noexcept
    {
        return { juce::jlimit (-0.40f, 0.40f, offsetXCm * 0.01f),
                 juce::jlimit (-0.60f, 0.60f, offsetYCm * 0.01f) };
    }

    /** Whether going from this to `next` is a different model rather than a different
        number in this one: the motor's constants, the panels' frequencies or the box's
        volume change with it, so it cannot be walked to. */
    bool isStructurallyDifferentFrom (const CabinetSettings& next) const noexcept
    {
        return next.cabinet != cabinet
            || next.customLayout != customLayout
            || (next.customLayout && next.layout != layout)
            || next.mic != mic
            || next.speaker != speaker
            || next.material != material
            || next.openBack != openBack
            || next.roomPlacement != roomPlacement;
    }

    bool operator== (const CabinetSettings& other) const noexcept
    {
        using juce::exactlyEqual;

        return customLayout == other.customLayout
            && (! customLayout || layout == other.layout)
            && cabinet == other.cabinet
            && mic == other.mic
            && exactlyEqual (distanceCm, other.distanceCm)
            && exactlyEqual (offsetXCm, other.offsetXCm)
            && exactlyEqual (offsetYCm, other.offsetYCm)
            && exactlyEqual (angleDegrees, other.angleDegrees)
            && exactlyEqual (driveDb, other.driveDb)
            && speaker == other.speaker
            && material == other.material
            && openBack == other.openBack
            && exactlyEqual (roomMix, other.roomMix)
            && exactlyEqual (roomSize, other.roomSize)
            && exactlyEqual (roomDamping, other.roomDamping)
            && roomPlacement == other.roomPlacement;
    }

    bool operator!= (const CabinetSettings& other) const noexcept { return ! (*this == other); }
};

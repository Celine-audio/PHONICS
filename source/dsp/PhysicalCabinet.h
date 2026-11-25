#pragma once

#include "Biquad.h"
#include "CabinetSettings.h"
#include "CabinetWalls.h"
#include "Capsule.h"
#include "DspMath.h"
#include "Motor.h"
#include "Room.h"
#include "physics/Microphones.h"

#include <array>
#include <atomic>

/**
    A speaker, a microphone and a room, as one signal path that runs in real time.

    This is the sound of the plugin. There is no impulse response anywhere in it and no
    captured curve: the input is the voltage a power amp puts across a voice coil, and
    everything after that follows from the physics in `source/physics`.

    **The chain, once, and the class each step lives in.**

    `input x volts`
    -> the coil's circuit, the cone, the box and the port            (Motor, one per size)
    -> per cone: 1/r, the capsule's polar response, a delay of r/c,
       and the beaming of a cone heard off its axis                  (here: the cone taps)
    -> the box's walls, ringing                                      (CabinetWalls)
    -> the rear of the cone, when the back is off                    (here: the rear path)
    -> the capsule: proximity, low cut, resonance, body diffraction  (Capsule)
    -> the room, as a second microphone a metre or two out           (Room)

    This class owns none of the physics itself. What it owns is *time*: which settings are
    in force, the walk from those towards what the controls are asking for (`settle`), and
    the fade that covers a change that cannot be walked -- a different cabinet, capsule or
    material is a different model, rebuilt at silence.

    **Why it is cheap.** All four cones of a 4x12 are the same driver driven by the same
    voltage, so they have the same motion; only their distances to the microphone differ.
    The motor is therefore integrated once and written into one delay line, and each cone
    costs a fractional read, a gain and a filter (see CLAUDE.md, "What it costs").

    Everything is prepared on the message thread (`prepare`) or once per block
    (`setSettings`), and `process` only reads numbers it was handed. No allocation, no
    locking, and no trigonometry in the sample loop.
*/
class PhysicalCabinet
{
public:
    using Settings = CabinetSettings;

    PhysicalCabinet() = default;

    //==============================================================================
    void prepare (double newSampleRate);
    void reset();

    /** Called once per block from the audio thread. Cheap when nothing has moved: the
        settings are compared first and the coefficients are only rebuilt on a change. */
    void setSettings (const Settings&) noexcept;

    void process (const float* input, float* left, float* right, int numSamples) noexcept;

    //==============================================================================
    // Readouts, for the page. Atomics: written on the audio thread, read on the message one.

    /** How hard the cone is working: 1 is its linear excursion, beyond that it is
        compressing. */
    float getExcursion() const noexcept { return excursion.load (std::memory_order_relaxed); }

    /** The room's reverberation time for the settings in force, seconds. */
    float getRoomReverbSeconds() const noexcept { return room.reverbSeconds(); }

    /** How many distinct early reflections the room has, and how loud the first is
        relative to the direct sound. */
    int getReflectionCount() const noexcept { return room.reflectionCount(); }
    float getFirstReflectionGain() const noexcept { return room.firstReflectionGain(); }

private:
    //==============================================================================
    /** One cone, as the capsule hears it: a read of its motor's ring at its own delay,
        its own 1/r and polar gain, and a one-pole for how far off its axis it is heard. */
    struct ConeTap
    {
        float delaySamples = 8.0f;
        float targetDelay = 8.0f;
        float gain = 0.0f;
        float targetGain = 0.0f;
        float lpCoefficient = 1.0f;
        float targetLp = 1.0f;
        float lpState = 0.0f;
        float pattern = 1.0f;
        float targetPattern = 1.0f;

        /** Which motor's ring this cone reads: its speaker size. */
        int motor = Physics::size12;
    };

    /** The back of the cone, when the back is off: round the box, arriving late and
        inverted, read from the same rings as the front. */
    struct RearPath
    {
        float delaySamples = 64.0f;
        float gain = 0.0f;
        float targetGain = 0.0f;
        float lpCoefficient = 0.5f;
        float lpState = 0.0f;
    };

    /** As many as the biggest cabinet in the table: an 8x10 is eight cones. */
    static constexpr int maxCones = Physics::maxLayoutDrivers;

    //==============================================================================
    // Building. Each takes the settings in force (`current`) and derives what its part
    // of the chain runs on.

    /** The whole model, for a structural change at silence or the first settings. */
    void rebuild() noexcept;
    void rebuildMotors() noexcept;
    void rebuildGeometry() noexcept;
    void rebuildCapsule() noexcept;
    void rebuildRoom() noexcept;

    /** The two gains that follow a control directly rather than through a rebuild. */
    void updateDriveAndSend() noexcept;

    /** The running state of every part, cleared; the coefficients are kept. */
    void resetModel() noexcept;

    /** After a rebuild at silence there is nothing to ramp from: every gain, delay and
        filter lands on its target. */
    void snapGains() noexcept;

    //==============================================================================
    // Time.

    /** Advances the fade that covers a model change by one sample, rebuilding at the
        bottom if a change is waiting. */
    void advanceFade (float step) noexcept;

    /** Walks `current` one control interval towards `target` and rebuilds what moved. */
    void settle() noexcept;

    /** The cones and the rear of the cone, read out of the motors' rings. */
    inline float readCones (const Dsp::Ramps&) noexcept;

    double sampleRate = 48000.0;

    /** The settings the model is built from now, the ones it is walking towards, and a
        structural change waiting for the fade to reach silence. */
    Settings current, target, pending;
    bool settingsValid = false;
    bool targetValid = false;
    bool pendingValid = false;

    /** Longest a continuous control may take to arrive, and how often the walk is
        advanced. Twenty milliseconds is under the ear's idea of lag on a knob and well
        over a filter's idea of a discontinuity. */
    static constexpr float settleSeconds = 0.020f;
    static constexpr int settleInterval = 32;
    int settleCounter = 0;

    /** A change of cabinet or microphone cannot be interpolated, so the model is faded
        out, rebuilt and faded back in. -1 down, +1 up, 0 at rest. */
    int fadeDirection = 0;
    float fadeGain = 1.0f;

    /** The gains that are not part of any rebuild, smoothed per sample: a step in one of
        these is a click however smoothly the model behind it was rebuilt. */
    float driveGain = 0.0f;
    float driveGainTarget = 0.0f;
    float roomSend = 0.0f;
    float roomSendTarget = 0.0f;

    /** The preamp's makeup, which follows what the microphone is hearing so distance is a
        tone control rather than a level one. */
    float levelCompensation = 1.0f;
    float levelSmooth = 1.0f;

    /** What a full-scale input at a kilohertz, seven centimetres off the cone, is scaled
        to: about a third of full scale, times the cabinet's measured trim. */
    float outputScale = 0.35f;

    //==============================================================================
    // The chain.

    /** The cabinet the model is running: a preset converted, or one built by hand. */
    Physics::CabinetLayout layout;
    const Physics::MicSpec* mic = &Physics::mics[0];

    /** The power amp's coupling capacitor: nothing below seven hertz reaches the coil. */
    Dsp::Biquad inputHighPass;

    std::array<Motor, Physics::numSizes> motors {};

    /** The motor the output is normalised against: the size with the most cones. */
    int referenceMotor = Physics::size12;
    int totalCones = 1;

    std::array<ConeTap, maxCones> coneTaps {};
    int activeCones = 1;

    RearPath rear;
    CabinetWalls walls;
    Capsule capsule;
    Room room;

    std::atomic<float> excursion { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhysicalCabinet)
};

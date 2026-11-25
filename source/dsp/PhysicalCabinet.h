#pragma once

#include "PhysicsSpecs.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <vector>

/**
    A speaker, a microphone and a room, as one signal path that runs in real time.

    This is the sound of the plugin. There is no impulse response anywhere in it and
    no captured curve: the input is the voltage a power amp puts across a voice coil, and
    everything after that follows from the physics in PhysicsSpecs.h.

    **The chain, once, so it can be followed in the code.**

    `input x volts`
    -> the coil's circuit (resistance and inductance against back-EMF)
    -> the mechanical system (Bl, moving mass, suspension, box air, port air)
    -> cone acceleration, which is what radiates pressure
    -> a bank of cone resonances, added to the piston, because a cone is not rigid
    -> per driver: 1/r, the microphone's polar response at that angle, a delay of r/c
    -> the microphone capsule: proximity, low cut, diaphragm resonance, body diffraction
    -> the room: image-source early reflections, then a feedback delay network for the
       diffuse tail, both of which are what is left of the cabinet's sound after the
       walls have had it

    **Why it is cheap.** All four cones of a 4x12 are the same driver driven by the same
    voltage, so they have the same motion; only their distances to the microphone differ.
    The motor is therefore integrated once and written into one delay line, and each cone
    costs a fractional read, a gain and a filter. A whole cabinet and microphone is around
    300 floating-point operations a sample -- measured at about a third of what four
    convolved cabinets cost (see CLAUDE.md, "What it costs").

    **The box itself.** The chamber's pressure pushes on its walls and the walls ring, at
    the frequencies their material and size give them (Physics::materials), and a back
    that is off leaks the rear of the cone round to the capsule out of phase. Neither is
    a profile of a recorded cabinet: both are the numbers the panel and the hole have.

    **What is not modelled.** Acoustic coupling between cones in a shared box, and the
    power amplifier's own saturation. Each is real and each is a study of its own;
    leaving them out is a decision, not an oversight.

    Everything is prepared on the message thread (`prepare`) or once per block
    (`setSettings`), and `process` only reads numbers it was handed. No allocation, no
    locking, and no trigonometry in the sample loop.
*/
class PhysicalCabinet
{
public:
    PhysicalCabinet() = default;

    //==============================================================================
    /** Everything the plugin's controls decide, as one value. */
    struct Settings
    {
        int cabinet = 0;
        int mic = 0;

        /** Cone to capsule, in centimetres: the number the control shows, cloth and
            all. The engine subtracts `grilleDepthM` where it needs the gap itself. */
        float distanceCm = 7.0f;
        float offsetXCm = 0.0f;
        float offsetYCm = 0.0f;
        float angleDegrees = 0.0f;

        float driveDb = 0.0f;

        /** Which twelve-inch speaker is in the box, for the cabinets that take one. */
        int speaker = 0;

        /** The panels, from Physics::materials. */
        int material = 0;

        /** Whether the back is off: an open box leaks its bottom octave and lets the rear
            of the cone reach the microphone a millisecond late and out of phase. */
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

        bool operator== (const Settings& other) const noexcept
        {
            return customLayout == other.customLayout
                && (! customLayout || layout == other.layout)
                && cabinet == other.cabinet
                && mic == other.mic
                && distanceCm == other.distanceCm
                && offsetXCm == other.offsetXCm
                && offsetYCm == other.offsetYCm
                && angleDegrees == other.angleDegrees
                && driveDb == other.driveDb
                && speaker == other.speaker
                && material == other.material
                && openBack == other.openBack
                && roomMix == other.roomMix
                && roomSize == other.roomSize
                && roomDamping == other.roomDamping
                && roomPlacement == other.roomPlacement;
        }
    };

    //==============================================================================
    void prepare (double newSampleRate);
    void reset();

    /** Called once per block from the audio thread. Cheap when nothing has moved: the
        settings are compared first and the coefficients are only rebuilt on a change. */
    void setSettings (const Settings&) noexcept;

    void process (const float* input, float* left, float* right, int numSamples) noexcept;

    /** How hard the cone is working: 1 is its linear excursion, beyond that it is
        compressing. Written by the audio thread, read by the meter. */
    float getExcursion() const noexcept { return excursion.load (std::memory_order_relaxed); }

    /** The room's reverberation time for the settings in force, seconds. Written when
        the room is rebuilt. */
    float getRoomReverbSeconds() const noexcept { return roomReverbSeconds.load (std::memory_order_relaxed); }

    /** How many distinct early reflections the room has, and how loud the first is
        relative to the direct sound. For the interface's readouts, so atomics: the room
        is rebuilt on the audio thread while the page is reading them. */
    int getReflectionCount() const noexcept { return activeEarlyTaps.load (std::memory_order_relaxed); }
    float getFirstReflectionGain() const noexcept { return firstReflectionGain.load (std::memory_order_relaxed); }

    float getRoomWetGain() const noexcept { return roomWetGain; }

    /** The microphone's position on the baffle, metres from its centre. The interface
        draws from the same geometry the model runs on. */
    static Physics::Point2 microphoneOffset (const Settings&) noexcept;

    //==============================================================================
    /** A second-order section, in the transposed direct form the whole chain uses. */
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        inline float process (float x) noexcept
        {
            const auto y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }

        void reset() noexcept { z1 = z2 = 0.0f; }

        /** Takes another section's shape and leaves this one's state alone.

            Assigning a whole biquad from a freshly built one also assigns its state,
            which is zero -- so a filter whose coefficients are rebuilt while the signal
            is running (the capsule's, every time the distance knob moves) was being
            reset thirty times a second, and a reset filter is a click. */
        void setShape (const Biquad& other) noexcept
        {
            b0 = other.b0;
            b1 = other.b1;
            b2 = other.b2;
            a1 = other.a1;
            a2 = other.a2;
        }

        /** Magnitude at a frequency, for normalising a whole chain to unity. */
        float magnitudeAt (float hz, double rate) const noexcept;

        static Biquad lowShelf (float hz, float gainDb, float q, double rate) noexcept;
        static Biquad highPass (float hz, float q, double rate) noexcept;
        static Biquad lowPass (float hz, float q, double rate) noexcept;
        static Biquad peak (float hz, float gainDb, float q, double rate) noexcept;
        static Biquad onePoleLowPass (float hz, double rate) noexcept;

        /** Constant peak gain, unity at the centre, for ringing a plate. */
        static Biquad bandPass (float hz, float q, double rate) noexcept;
    };

    static constexpr int numMicFilters = 5;
    static constexpr int diffractionTaps = 12;

private:
    //==============================================================================
    struct Driver
    {
        float current = 0.0f;
        float velocity = 0.0f;
        float displacement = 0.0f;
        float boxPressure = 0.0f;
        float portVelocity = 0.0f;
        float lastPortVelocity = 0.0f;

        float invImpedance = 0.0f;   // 1 / (Re + Le/dt)
        float inductanceOverDt = 0.0f;
        float bl = 0.0f;
        float sd = 0.0f;
        float stiffness = 0.0f;
        float resistance = 0.0f;
        float invMassPlusDamping = 0.0f;
        float massOverDt = 0.0f;
        float invDt = 0.0f;

        float boxCompliance = 0.0f;
        float portMass = 0.0f;
        float portResistance = 0.0f;
        float portLeak = 0.0f;       // acoustic conductance of an open back
        float xmax = 0.0012f;
    };

    struct DriverTap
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

        /** Which motor's delay line this cone reads: its speaker size. */
        int motor = Physics::size12;
    };

    /** One speaker size's motor. Every cone of a size is the same driver driven by the
        same voltage, so a size is integrated once and its cones are delayed copies of it;
        a cabinet that mixes sizes runs one of these per size present. */
    struct Motor
    {
        Driver driver;
        Biquad coneMassFilter;
        std::array<Biquad, 5> modes {};

        // Sized in prepare, at a power of two so the read can mask rather than divide.
        std::vector<float> ring;
        int ringMask = 0;
        int write = 0;

        int cones = 0;
        const Physics::DriverSpec* spec = nullptr;
    };

    struct EarlyTap
    {
        /** Fractional, and read through the same interpolator as the cones: a reflection
            that moves as the room is resized must move continuously, or every resize is
            a handful of clicks as its taps step from one whole sample to the next. */
        float delaySamples = 1.0f;
        float targetDelay = 1.0f;
        float gain = 0.0f;
        float targetGain = 0.0f;
        float lpCoefficient = 1.0f;
        float targetLp = 1.0f;
        float lpState = 0.0f;
    };

    /** As many as the biggest cabinet in the table: an 8x10 is eight cones, and at six
        its top or bottom pair was silently left out of the sum. */
    static constexpr int maxDrivers = 8;
    static constexpr int fdnLines = 8;
    static constexpr int modeCount = 5;
    static constexpr int panelModes = 2;

    //==============================================================================
    void rebuild() noexcept;
    void rebuildDriver() noexcept;
    void rebuildGeometry() noexcept;
    void rebuildMic() noexcept;
    void rebuildRoom() noexcept;
    void rebuildDiffraction() noexcept;

    void resetModel() noexcept;
    void resetRoom() noexcept;

    /** Builds one size's motor from its driver and its share of the box. */
    void rebuildMotor (Motor&, const Physics::DriverSpec&, int cones, int totalCones) noexcept;

    void rebuildPanels() noexcept;

    /** One sample of one motor: coil, cone, box and port, then the breakup modes and the
        cone's mass roll-off. Returns the pressure the cone radiates, and raises `peak` to
        its excursion if that is the highest yet this block. */
    inline float stepMotor (Motor&, float voltage, float& peak) noexcept;

    inline float readDelay (const float* buffer, int writeIndex, int mask,
                            float delaySamples) const noexcept;

    /** The same read, two points instead of four.

        The room's early taps want a delay that does not *step*, because a step in a
        delay line is a click and that is what the ramps above are for. They do not want
        four-point Lagrange: a reflection arriving through a wall is not a signal anyone
        is listening to the top octave of, and the tap's own one-pole has already taken
        the top off. Twenty-four four-point reads per sample were, measured, more than
        half of the whole model's cost. */
    inline float readDelayLinear (const float* buffer, int writeIndex, int mask,
                                  float delaySamples) const noexcept;

    double sampleRate = 48000.0;
    float dt = 1.0f / 48000.0f;

    Settings current;
    Settings pending;
    bool settingsValid = false;
    bool pendingValid = false;

    //==============================================================================
    // Interpolation, which is what keeps a knob from clicking.

    /** What the controls are asking for. The model walks from `current` towards this at
        `settleInterval` samples a step and rebuilds what moved, so a knob that jumps a
        whole range arrives as a slope rather than as a step in every coefficient it
        feeds. Without it, dragging the drive knob is an amplitude step once a block and
        dragging the distance knob steps four filter coefficients and two delay lengths
        at the same instant. */
    Settings target;
    bool targetValid = false;

    /** Longest a continuous control may take to arrive, and how often the walk is
        advanced. Twenty milliseconds is under the ear's idea of lag on a knob and well
        over a filter's idea of a discontinuity. */
    static constexpr float settleSeconds = 0.020f;
    static constexpr int settleInterval = 32;

    int settleCounter = 0;

    /** The numbers that are gains rather than filters, smoothed per sample: a step in
        one of these is a click however smoothly the model behind it was rebuilt. */
    float driveGain = 0.0f;
    float driveGainTarget = 0.0f;
    float roomWetGain = 0.0f;
    float roomWetTarget = 0.0f;
    float lateGain = 0.0f;
    float lateGainTarget = 0.0f;
    float micGain = 1.0f;
    float micGainTarget = 1.0f;

    /** The preamp's makeup, which follows what the microphone is hearing. A member
        rather than a local in `process`, because a local started at the target at the
        top of every block -- so a block boundary was a step in the output gain and the
        ramp only ever smoothed inside a block. */
    float levelSmooth = 1.0f;

    void settle() noexcept;
    void snapGains() noexcept;

    /** A change of cabinet or microphone cannot be interpolated, so the model is faded
        out, rebuilt and faded back in. -1 down, +1 up, 0 at rest. */
    int fadeDirection = 0;
    float fadeGain = 1.0f;

    /** The cabinet the model is running: a preset converted, or one built by hand. */
    Physics::CabinetLayout layout;
    const Physics::MicSpec* mic = &Physics::mics[0];
    Physics::RoomSpec room;

    //==============================================================================
    std::array<Motor, Physics::numSizes> motors {};

    /** The motor the output is normalised against: the size with the most cones. */
    int referenceMotor = Physics::size12;
    int totalCones = 1;

    Biquad inputHighPass;

    // The panels: the chamber's pressure pushes on the walls, and the walls ring. Two
    // modes per box -- the fundamental of the baffle and of the side -- because a third
    // would be a number nobody could hear over the first two.
    struct PanelMode
    {
        Biquad filter;
        float gain = 0.0f;
        float targetGain = 0.0f;
    };

    std::array<PanelMode, panelModes> panels {};
    float panelScale = 1.0f;

    /** The chamber's pressure, held long enough to reach the capsule. Fixed and a power
        of two: the model allocates nothing once it is prepared, and a panel two
        centimetres from a cone and one half a metre away are the same code path. */
    static constexpr int panelRingSize = 512;
    std::array<float, panelRingSize> panelRing {};
    static constexpr int panelRingMask = panelRingSize - 1;
    int panelWrite = 0;
    float micDelaySamples = 4.0f;

    // The open back: the rear of the cone, out of phase, arriving round the box.
    float micDepth = 0.05f;
    float rearDelaySamples = 64.0f;
    float rearGain = 0.0f;
    float rearTargetGain = 0.0f;
    float rearLp = 0.5f;
    float rearLpState = 0.0f;

    std::array<DriverTap, maxDrivers> driverTaps {};
    int activeDrivers = 1;

    //==============================================================================
    // The microphone.
    std::array<Biquad, numMicFilters> micFilters {};
    float micNormalisation = 1.0f;
    float proximityDb = 0.0f;
    float diffuseFactor = 1.0f;

    std::array<float, diffractionTaps> diffraction {};
    std::array<float, diffractionTaps> diffractionHistory {};
    int diffractionWrite = 0;

    //==============================================================================
    // The room.
    std::vector<float> roomRing;
    int roomRingMask = 0;
    int roomWrite = 0;

    std::array<EarlyTap, 24> earlyTaps {};
    std::atomic<int> activeEarlyTaps { 0 };
    std::atomic<float> firstReflectionGain { 0.0f };

    struct FdnLine
    {
        std::vector<float> buffer;
        int mask = 0;
        int write = 0;
        float length = 100.0f;
        float targetLength = 100.0f;
        float feedback = 0.9f;
        float targetFeedback = 0.9f;
        float lpCoefficient = 0.5f;
        float targetLp = 0.5f;
        float lpState = 0.0f;
        float dcState = 0.0f;
        float dcInput = 0.0f;
    };

    std::array<FdnLine, fdnLines> fdn {};
    std::array<float, fdnLines> fdnMix {};

    std::atomic<float> roomReverbSeconds { 0.5f };
    bool roomValid = false;
    float outputScale = 0.35f;
    float levelCompensation = 1.0f;

    //==============================================================================
    std::atomic<float> excursion { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhysicalCabinet)
};

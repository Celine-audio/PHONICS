#pragma once

#include "Biquad.h"
#include "CabinetSettings.h"
#include "CabinetWalls.h"
#include "Capsule.h"
#include "DspMath.h"
#include "Enclosure.h"
#include "Motor.h"
#include "Room.h"
#include "physics/Microphones.h"

#include <array>
#include <atomic>
#include <vector>

/**
    A speaker, up to four microphones and a room, as one signal path that runs in real time.

    This is the sound of the plugin. There is no impulse response anywhere in it and no
    captured curve: the input is the voltage a power amp puts across a voice coil, and
    everything after that follows from the physics in `source/physics`.

    **The chain, once, and the class each step lives in.**

    `input x volts`
    -> the coil's circuit, the cone, the box and the port            (Motor, one per size)
    -> per microphone, per cone: 1/r, the capsule's polar response,
       a delay of r/c, and the beaming of a cone heard off its axis  (here: the cone taps, each
       cone's surface as a Rayleigh integral)
    -> the box's walls, ringing                                      (CabinetWalls)
    -> the ports, or the open back's hole, heard round the box       (here: the port taps)
    -> the capsule: proximity, low cut, resonance, body diffraction  (Capsule)
    -> the room: one or two room microphones on its floor, each
       hearing the cabinet's radiated pressure directly and by its
       reflections, and a shared diffuse tail                        (Room)
    -> each microphone's own level and polarity, summed, and the
       room's share added beside them                                 (here)

    This class owns none of the physics itself. What it owns is *time*: which settings are
    in force, the walk from those towards what the controls are asking for (`settle`), and
    the fade that covers a change that cannot be walked -- a different cabinet, capsule or
    material is a different model, rebuilt at silence.

    **Why it is cheap.** All four cones of a 4x12 are the same driver driven by the same
    voltage, so they have the same motion; only their distances to the microphone differ.
    The motor is therefore integrated once and written into one delay line, and each cone
    costs a fractional read, a gain and a filter (see CLAUDE.md, "What it costs"). Every
    microphone reads the same rings, so a second microphone costs its own cone reads and
    its own capsule -- never another motor.

    **Why the room hears the cabinet and not a microphone.** A room microphone stands a
    metre or two out, on the floor, and what it hears is the cabinet's radiation as the room
    carries it. The model feeds the room the pressure the cabinet radiates, summed over its
    motors, so the close microphones do not change what the room hears: moving one, or
    changing its distance, moves the close sound and leaves the room where it was.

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

    /** Each microphone on its own, for a host that takes them as separate outputs: the four close
        microphones and the two room microphones. Each is exactly what that microphone puts into the
        mix -- its level, polarity, the preamp's makeup and the model's fade all in it -- so the six
        summed are the mix (the right channel's room is microphone B, or A's again in Mono). A null
        pointer is an output nobody is listening to, and is not written. */
    static constexpr int numStems = CabinetSettings::maxMics + 2;
    static constexpr int roomStemA = CabinetSettings::maxMics, roomStemB = CabinetSettings::maxMics + 1;
    using Stems = std::array<float*, numStems>;

    void process (const float* input, float* left, float* right, int numSamples, const Stems* stems = nullptr) noexcept;

    //==============================================================================
    // Readouts, for the page. Atomics: written on the audio thread, read on the message one.

    /** How hard the cone is working: 1 is its linear excursion, beyond that it is
        compressing. */
    float getExcursion() const noexcept { return excursion.load (std::memory_order_relaxed); }

    /** The room's reverberation time for the settings in force, seconds. */
    float getRoomReverbSeconds() const noexcept { return room.reverbSeconds(); }

    /** How many distinct early reflections room microphone A has, and how loud the first is
        relative to the direct sound. */
    int getReflectionCount() const noexcept { return room.reflectionCount(); }
    float getFirstReflectionGain() const noexcept { return room.firstReflectionGain(); }

    /** How far room microphone A stands from the cabinet's source, metres: the number the
        picture reads out. */
    float getRoomMicDistance() const noexcept { return room.roomMicrophoneDistance(); }

private:
    //==============================================================================
    /** The binning of a zone's Rayleigh integral: how many stretches of distance its arcs are
        taken in. A stretch is a read at each end. */
    static constexpr int zoneBins = 5;

    /** One zone of a cone, as a microphone hears it: the Rayleigh integral over its surface. Every
        piece of a flat zone moving with one velocity radiates `rho a / 2 pi r` per unit area, and
        grouped by its distance R the zone is the arc of the circle at that distance that lies on it
        -- an angle theta(R) -- so the pressure is `rho / 2 pi` times the integral of theta(R) times
        the acceleration R/c ago, over R. Taken in `zoneBins` stretches of R with theta constant on
        each, the integral of an acceleration over a stretch is the difference of two velocities: a
        read of the zone's velocity at each edge of each stretch, weighted by the change in theta
        there. On the cone's axis a disc is two reads, at its centre's distance and its rim's, and
        that is exact. It is the near field -- a capsule at the cap hears the cone's pressure follow
        its velocity rather than its acceleration above a few hundred hertz, which is why a close
        microphone is not the speaker's published curve -- and the beaming, and a cone heard from
        across the baffle, all from the one integral. */
    struct ZoneTap
    {
        static constexpr int points = zoneBins + 1;

        std::array<float, points> delaySamples {};
        std::array<float, points> targetDelay {};

        /** On the zone's velocity: the pressure, as the capsule's pattern takes it from each arc. */
        std::array<float, points> weight {};
        std::array<float, points> targetWeight {};

        /** On the velocity's integral: a gradient capsule's near field, c / R of the pressure's
            integral along its axis, from each arc at its own distance -- the proximity effect,
            as the cone is close to the capsule rather than as a control says. */
        std::array<float, points> nearWeight {};
        std::array<float, points> targetNearWeight {};

        /** The same two, on the modes that go round the cone (`Motor::Zones::azimuthalShape`): each
            arc weighed by `cos(phi)` round the cone from this speaker's own orientation, so they
            cancel on the cap and over the cone as a whole, and a capsule over one flank hears that
            flank. */
        std::array<float, points> oddWeight {};
        std::array<float, points> targetOddWeight {};
        std::array<float, points> oddNearWeight {};
        std::array<float, points> targetOddNearWeight {};

        /** The zone above breakup, patch by patch (`Motor::Zones::incoherenceCorner`): the weights
            above read only the part below it, and this is the rest -- one read of the zone's
            pressure above it, at the distance its power comes from, by `sqrt(A * sum dA / R^2)` with
            the capsule's pattern in it, over Sd. */
        float highGain = 0.0f;
        float targetHighGain = 0.0f;
        float highDelay = 1.0f;
        float targetHighDelay = 1.0f;

        /** Whether this zone is heard patch by patch above breakup: the rings are, the cap is not. */
        bool patchwise = false;

        /** The diaphragm heard off its axis: a one-pole whose corner falls as the zone is heard
            from further to the side, where a diaphragm the size it is starts to cancel itself. */
        float lpCoefficient = 1.0f;
        float targetLp = 1.0f;
        float lpState = 0.0f;
    };

    /** One of the baffle's four edges, as a microphone hears a cone through it. A baffle is not
        infinite: where the cone's sound reaches its edge, the edge sends it on, inverted and at half
        its strength (Vanderkooy's discrete edge source), shared between the four edges by how much
        of the cone's view of the baffle each one takes up. Heard from far off, the four together
        take away half of the bottom -- the baffle step, -6 dB below 115 Hz over the baffle's width
        in metres; close up, a few delayed copies ripple the response. */
    struct EdgeTap
    {
        float delaySamples = 8.0f, targetDelay = 8.0f;
        float gain = 0.0f, targetGain = 0.0f;
    };

    /** One cone, as a microphone hears it: its three zones (`Motor::Zones`), each its own
        Rayleigh integral over its own velocity, and the baffle's edges sending it on. */
    struct ConeTap
    {
        std::array<ZoneTap, Motor::Zones::count> zones {};
        std::array<EdgeTap, 4> edges {};

        /** Sound grazing along the baffle toward its edges is 90 degrees off the cone's axis, so it
            rolls off at the cone's piston beaming corner (`Physics::beamCornerHz(radius, 0)`).
            Without this, full-bandwidth breakup energy hits the four discrete edge points and adds
            artificial high-frequency comb ripple. */
        float edgeLpCoefficient = 1.0f;
        float edgeTargetLp = 1.0f;
        float edgeLpState = 0.0f;

        /** Which motor's ring this cone reads: its speaker size. */
        int motor = Physics::size12;

        /** Baffle cutout cavity filter for rear-mounted speakers: flat (unity) when front-mounted,
            or a gentle wooden-rim diffraction dip around c / (4 * (h + 0.06 a)) when the cone sits
            behind a baffle cutout of thickness `h`. */
        Dsp::Biquad cutoutFilter;

        /** This speaker's own differences from the others of its size (`Physics::coneSpread`): its
            sensitivity, and three peaks or dips in its breakup region, on what its cone is heard to
            radiate. Flat, and a gain of one, for a size with one cone. */
        std::array<Dsp::Biquad, 3> individual {};
        float sensitivity = 1.0f;
    };

    /** One port, as a microphone hears it: a read of the ports' ring at its own delay, its
        share of the ports' air, its own 1/r and the capsule's polar response towards it. A port
        in the back, and an open back's hole, is heard round the box (`Physics::pathRoundBox`):
        later by the way round, from the edge it comes round, and through a low-pass for the box's
        shadow and the opening's beam (`filtered`). */
    struct PortTap
    {
        float delaySamples = 8.0f;
        float targetDelay = 8.0f;
        float gain = 0.0f;
        float targetGain = 0.0f;
        float lpCoefficient = 1.0f;
        float targetLp = 1.0f;
        float lpState = 0.0f;
        bool filtered = false;
    };

    /** As many as the biggest cabinet in the table: an 8x10 is eight cones. */
    static constexpr int maxCones = Physics::maxLayoutDrivers;

    /** One close microphone: the cones it hears, the back of the cone as it hears it, its
        capsule and the walls it hears ringing, and its own level and polarity.

        Everything here that depends on where the microphone is, or what it is, is per
        microphone. What the microphones share -- the motors, the input filter and the
        room -- is on `PhysicalCabinet`. */
    /** The sound caught between the microphone and the cone. The microphone's front face is a hard
        disc a couple of centimetres across, a couple of centimetres off the cone: what reaches it is
        partly sent back, the cone and the baffle send it back again, and the capsule hears it once
        more for every round trip, `2 h / c` later each time. A disc reflects the more the larger it
        is against the wave -- `k a^2 / 4h` of it at a distance `h`, a first-order rise to the face's
        whole reflection -- so the echo is a comb in the presence and the top, close up and with a
        big body, which moves as the microphone does: the run of dips a close-miked cab IR has. Turned
        away, the face sends the wave off to the side, and the echo goes as the square of its
        facing. */
    struct MicEcho
    {
        static constexpr int ringSize = 256;
        static constexpr int ringMask = ringSize - 1;

        std::array<float, ringSize> ring {};
        int write = 0;
        float delaySamples = 8.0f, targetDelay = 8.0f;
        float gain = 0.0f, targetGain = 0.0f;
        float highPass = 0.0f;      // one-pole: the rise towards the face's whole reflection
        float lowState = 0.0f;

        float process (float in, float ramp) noexcept
        {
            delaySamples += ramp * (targetDelay - delaySamples);
            gain += ramp * (targetGain - gain);

            const auto back = Dsp::readLinear (ring.data(), (write - 1) & ringMask, ringMask, delaySamples);
            lowState += highPass * (back - lowState);
            const auto out = in + gain * (back - lowState);

            ring[(size_t) write] = out;
            write = (write + 1) & ringMask;
            return out;
        }

        void reset() noexcept
        {
            ring.fill (0.0f);
            lowState = 0.0f;
        }
    };

    struct CloseMic
    {
        const Physics::MicSpec* spec = &Physics::mics[0];

        std::array<ConeTap, maxCones> taps {};
        std::array<PortTap, Physics::maxLayoutPorts> portTaps {};
        CabinetWalls walls;
        MicEcho echo;
        Capsule capsule;

        /** The preamp's makeup, which follows what this microphone is hearing so distance
            is a tone control rather than a level one. */
        float levelCompensation = 1.0f;
        float levelSmooth = 1.0f;

        /** The microphone's own gain: its level and polarity while it is on, zero while
            it is off. The gain is what is ramped, so switching a microphone on or off is
            a fade of a couple of milliseconds and not a step. */
        float gain = 0.0f;
        float gainTarget = 0.0f;

        /** Whether this microphone's chain ran on the last sample. One that is switched on
            starts from its targets and cleared states, not from wherever it was left. */
        bool active = false;

        /** Clears the running state of every part: the filters, the walls and the
            cones' filters. The coefficients and the targets are kept. */
        void reset() noexcept;

        /** Lands every walked value on its target, so nothing ramps from an old model. The
            level is included; `landOnTargets` is the rest, for a microphone that is switched
            on and whose level must keep following the model while it was off. */
        void snap() noexcept;

        /** Lands the capsule, the walls and the cones on their targets. */
        void landOnTargets() noexcept;
    };

    //==============================================================================
    // Building. Each takes the settings in force (`current`) and derives what its part
    // of the chain runs on.

    /** The whole model, for a structural change at silence or the first settings. */
    void rebuild() noexcept;
    void rebuildMotors() noexcept;

    /** Everything a microphone's model decides, for one microphone: its capsule, its walls
        and its geometry. */
    void rebuildMic (int slot) noexcept;
    void rebuildMicCapsule (int slot) noexcept;
    void rebuildMicGeometry (int slot) noexcept;

    /** The room, rebuilt from the controls that shape it and where the room microphones stand. */
    void rebuildRoom() noexcept;

    /** The same cabinet with different numbers, a step of a walk: the motors retuned keeping their
        motion, the walls and every microphone's geometry re-derived, and the room. */
    void retuneLayout() noexcept;

    /** The output's normalisation for the layout in force: see `rebuild`. */
    void updateOutputScale() noexcept;

    /** The gains that follow a control directly rather than through a rebuild. */
    void updateDriveAndSend() noexcept;
    void updateMicGains() noexcept;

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

    /** The cones of one microphone, read out of the motors' rings. */
    float readCones (CloseMic&, const Dsp::Ramps&) noexcept;

    /** The ports of one microphone, read out of the ports' ring. */
    float readPorts (CloseMic&, const Dsp::Ramps&) noexcept;

    /** One microphone's capsule output for one sample: its cones, the ports or the
        hole, the walls, and the capsule. The chamber pressure is what every microphone hears
        from the same box. */
    float capture (CloseMic&, float bafflePressure, float sidePressure, const Dsp::Ramps&) noexcept;

    /** The speaker of each size the cabinet has, and nothing for a size it has none of. */
    std::array<const Physics::DriverSpec*, Physics::numSizes> driversPresent() const noexcept;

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

    /** A change of cabinet or microphone model cannot be interpolated, so the model is
        faded out, rebuilt and faded back in. -1 down, +1 up, 0 at rest. */
    int fadeDirection = 0;
    float fadeGain = 1.0f;

    /** The gains that are not part of any rebuild, smoothed per sample: a step in one of
        these is a click however smoothly the model behind it was rebuilt. */
    float driveGain = 0.0f;
    float driveGainTarget = 0.0f;
    float roomSend = 0.0f;
    float roomSendTarget = 0.0f;

    /** What a full-scale input at a kilohertz, seven centimetres off the cone, is scaled
        to: about a third of full scale, times the cabinet's measured trim. */
    float outputScale = 0.35f;

    //==============================================================================
    // The chain.

    /** The cabinet the model is running: a preset converted, or one built by hand. */
    Physics::CabinetLayout layout;

    /** The power amp's coupling capacitor: nothing below seven hertz reaches the coil. */
    Dsp::Biquad inputHighPass;

    /** The baffle step on what the room hears (`EdgeTap`, summed far off): what the cabinet radiates
        less half its bottom, below a corner set by the baffle's width. */
    float baffleStepCoefficient = 0.0f;
    float baffleStepState = 0.0f;

    /** The same on what leaves through the back, which is a panel of the same width. */
    float rearStepState = 0.0f;

    /** Whether anything leaves through the back: an open back, or a port in it. */
    bool radiatesFromBack() const noexcept;

    std::array<Motor, Physics::numSizes> motors {};

    /** The air inside the cabinet and its ports (`Enclosure`), shared by every motor. */
    Enclosure enclosure;

    /** Each port's radiation, as its own ring, read at each microphone's distance from its mouth. */
    std::array<std::vector<float>, Physics::maxLayoutPorts> portRings;
    int portMask = 0;
    int portWrite = 0;

    int activePorts = 0;

    /** The motor the output is normalised against: the size with the most cones. */
    int referenceMotor = Physics::size12;
    int totalCones = 1;
    int activeCones = 1;

    /** The microphones. Each one runs while it is on, the primary included; the primary's
        level is followed always, because the room's share is scaled by it. */
    std::array<CloseMic, CabinetSettings::maxMics> closeMics {};

    Room room;

    std::atomic<float> excursion { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PhysicalCabinet)
};

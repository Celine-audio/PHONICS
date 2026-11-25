#include "PhysicalCabinet.h"

#include "Lagrange.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    constexpr float pi = juce::MathConstants<float>::pi;
    constexpr float twoPi = 2.0f * pi;

    int nextPowerOfTwo (int value) noexcept
    {
        auto result = 1;

        while (result < value)
            result <<= 1;

        return juce::jmax (512, result);
    }

    inline float clampFrequency (float hz, double rate) noexcept
    {
        return juce::jlimit (10.0f, (float) (rate * 0.45), hz);
    }

    /** The analytic pressure a driver makes at a metre for a volt at 1 kHz.

        Used once, to turn the model's pascals into something a plugin can put on a bus.
        At a kilohertz the suspension and the losses are irrelevant next to the moving
        mass, so this is the mass-controlled slope of the driver and nothing else. */
    float pressurePerVoltAtOneMetre (const Physics::DriverSpec& spec) noexcept
    {
        const auto w = twoPi * 1000.0f;
        const auto impedance = std::sqrt (spec.re * spec.re + (w * spec.le) * (w * spec.le));
        const auto acceleration = spec.bl * (1.0f / impedance) / spec.mms;

        return Physics::airDensity * spec.sd * acceleration / twoPi;
    }
}

//==============================================================================
//==============================================================================
// The microphone's filters. RBJ's cookbook, with the frequencies clamped so a section
// can never be asked for something above Nyquist by a resonant setting.

PhysicalCabinet::Biquad PhysicalCabinet::Biquad::lowShelf (float hz, float gainDb, float q,
                                                           double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto w0 = twoPi * f / (float) rate;
    const auto cosw = std::cos (w0);
    const auto sinw = std::sin (w0);
    const auto alpha = sinw / (2.0f * juce::jmax (0.1f, q));
    const auto a = std::pow (10.0f, gainDb / 40.0f);
    const auto sqrtA = std::sqrt (a);

    const auto a0 = (a + 1.0f) + (a - 1.0f) * cosw + 2.0f * sqrtA * alpha;

    Biquad b;
    b.b0 = a * ((a + 1.0f) - (a - 1.0f) * cosw + 2.0f * sqrtA * alpha) / a0;
    b.b1 = 2.0f * a * ((a - 1.0f) - (a + 1.0f) * cosw) / a0;
    b.b2 = a * ((a + 1.0f) - (a - 1.0f) * cosw - 2.0f * sqrtA * alpha) / a0;
    b.a1 = -2.0f * ((a - 1.0f) + (a + 1.0f) * cosw) / a0;
    b.a2 = ((a + 1.0f) + (a - 1.0f) * cosw - 2.0f * sqrtA * alpha) / a0;
    return b;
}

PhysicalCabinet::Biquad PhysicalCabinet::Biquad::bandPass (float hz, float q, double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto w0 = twoPi * f / (float) rate;
    const auto cosw = std::cos (w0);
    const auto alpha = std::sin (w0) / (2.0f * juce::jmax (0.1f, q));
    const auto a0 = 1.0f + alpha;

    Biquad b;
    b.b0 = alpha / a0;
    b.b1 = 0.0f;
    b.b2 = -alpha / a0;
    b.a1 = -2.0f * cosw / a0;
    b.a2 = (1.0f - alpha) / a0;
    return b;
}

PhysicalCabinet::Biquad PhysicalCabinet::Biquad::highPass (float hz, float q, double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto w0 = twoPi * f / (float) rate;
    const auto cosw = std::cos (w0);
    const auto alpha = std::sin (w0) / (2.0f * juce::jmax (0.1f, q));
    const auto a0 = 1.0f + alpha;

    Biquad b;
    b.b0 = (1.0f + cosw) * 0.5f / a0;
    b.b1 = -(1.0f + cosw) / a0;
    b.b2 = (1.0f + cosw) * 0.5f / a0;
    b.a1 = -2.0f * cosw / a0;
    b.a2 = (1.0f - alpha) / a0;
    return b;
}

PhysicalCabinet::Biquad PhysicalCabinet::Biquad::lowPass (float hz, float q, double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto w0 = twoPi * f / (float) rate;
    const auto cosw = std::cos (w0);
    const auto alpha = std::sin (w0) / (2.0f * juce::jmax (0.1f, q));
    const auto a0 = 1.0f + alpha;

    Biquad b;
    b.b0 = (1.0f - cosw) * 0.5f / a0;
    b.b1 = (1.0f - cosw) / a0;
    b.b2 = (1.0f - cosw) * 0.5f / a0;
    b.a1 = -2.0f * cosw / a0;
    b.a2 = (1.0f - alpha) / a0;
    return b;
}

PhysicalCabinet::Biquad PhysicalCabinet::Biquad::peak (float hz, float gainDb, float q,
                                                       double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto w0 = twoPi * f / (float) rate;
    const auto cosw = std::cos (w0);
    const auto sinw = std::sin (w0);
    const auto alpha = sinw / (2.0f * juce::jmax (0.1f, q));
    const auto a = std::pow (10.0f, gainDb / 40.0f);

    const auto a0 = 1.0f + alpha / a;

    Biquad b;
    b.b0 = (1.0f + alpha * a) / a0;
    b.b1 = -2.0f * cosw / a0;
    b.b2 = (1.0f - alpha * a) / a0;
    b.a1 = -2.0f * cosw / a0;
    b.a2 = (1.0f - alpha / a) / a0;
    return b;
}

PhysicalCabinet::Biquad PhysicalCabinet::Biquad::onePoleLowPass (float hz, double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto coefficient = 1.0f - std::exp (-twoPi * f / (float) rate);

    Biquad b;
    b.b0 = coefficient;
    b.b1 = 0.0f;
    b.b2 = 0.0f;
    b.a1 = -(1.0f - coefficient);
    b.a2 = 0.0f;
    return b;
}

float PhysicalCabinet::Biquad::magnitudeAt (float hz, double rate) const noexcept
{
    const auto w = twoPi * hz / (float) rate;
    const auto cw = std::cos (w);
    const auto sw = std::sin (w);
    const auto c2 = std::cos (2.0f * w);
    const auto s2 = std::sin (2.0f * w);

    const auto numRe = b0 + b1 * cw + b2 * c2;
    const auto numIm = -(b1 * sw + b2 * s2);
    const auto denRe = 1.0f + a1 * cw + a2 * c2;
    const auto denIm = -(a1 * sw + a2 * s2);

    const auto num = std::sqrt (numRe * numRe + numIm * numIm);
    const auto den = std::sqrt (denRe * denRe + denIm * denIm);

    return num / juce::jmax (1.0e-9f, den);
}

//==============================================================================
//==============================================================================
Physics::Point2 PhysicalCabinet::microphoneOffset (const Settings& s) noexcept
{
    // The parameters' own ranges: the widest baffle is 0.8 m and the tallest 1.2 m.
    return { juce::jlimit (-0.40f, 0.40f, s.offsetXCm * 0.01f),
             juce::jlimit (-0.60f, 0.60f, s.offsetYCm * 0.01f) };
}

//==============================================================================
void PhysicalCabinet::prepare (double newSampleRate)
{
    sampleRate = juce::jmax (8000.0, newSampleRate);
    dt = (float) (1.0 / sampleRate);

    // Two hundred milliseconds of room, and twenty of driver: both more than a cabinet
    // and a room of any size this side of a cathedral can use. Allocated here, once.
    const auto roomSize = nextPowerOfTwo ((int) (sampleRate * 0.20));
    roomRing.assign ((size_t) roomSize, 0.0f);
    roomRingMask = roomSize - 1;
    roomWrite = 0;

    // Every size gets its ring whether or not the cabinet has one of it: a cabinet is
    // changed on the audio thread, and that is no place to allocate.
    const auto driverSize = nextPowerOfTwo ((int) (sampleRate * 0.02));

    for (auto& motor : motors)
    {
        motor.ring.assign ((size_t) driverSize, 0.0f);
        motor.ringMask = driverSize - 1;
        motor.write = 0;
    }

    const auto lineSize = nextPowerOfTwo ((int) (sampleRate * 0.06));

    for (auto& line : fdn)
    {
        line.buffer.assign ((size_t) lineSize, 0.0f);
        line.mask = lineSize - 1;
        line.write = 0;
        line.lpState = 0.0f;
        line.dcState = 0.0f;
    }

    inputHighPass = Biquad::highPass (7.0f, 0.7f, sampleRate);

    settingsValid = false;
    pendingValid = false;
    targetValid = false;
    settleCounter = 0;
    fadeDirection = 0;
    fadeGain = 1.0f;

    reset();
}

void PhysicalCabinet::reset()
{
    resetModel();
    resetRoom();

    std::fill (roomRing.begin(), roomRing.end(), 0.0f);
    roomWrite = 0;
    roomValid = false;
    excursion.store (0.0f, std::memory_order_relaxed);
}

void PhysicalCabinet::resetModel() noexcept
{
    // States only. The coefficients were built by rebuild() and are still the ones this
    // model runs on -- clearing them here would leave a rebuilt engine with no motor.
    for (auto& motor : motors)
    {
        motor.driver.current = 0.0f;
        motor.driver.velocity = 0.0f;
        motor.driver.displacement = 0.0f;
        motor.driver.boxPressure = 0.0f;
        motor.driver.portVelocity = 0.0f;
        motor.driver.lastPortVelocity = 0.0f;
        motor.coneMassFilter.reset();

        for (auto& mode : motor.modes)
            mode.reset();

        std::fill (motor.ring.begin(), motor.ring.end(), 0.0f);
        motor.write = 0;
    }

    inputHighPass.reset();

    for (auto& tap : driverTaps)
    {
        tap.lpState = 0.0f;
        tap.gain = 0.0f;
        tap.pattern = 0.0f;
        tap.delaySamples = juce::jmax (3.0f, tap.delaySamples);
    }

    for (auto& panel : panels)
    {
        panel.filter.reset();
        panel.gain = 0.0f;
    }

    std::fill (panelRing.begin(), panelRing.end(), 0.0f);
    panelWrite = 0;
    rearLpState = 0.0f;

    for (auto& filter : micFilters)
        filter.reset();

    diffractionHistory.fill (0.0f);
    diffractionWrite = 0;
}

void PhysicalCabinet::resetRoom() noexcept
{
    for (auto& tap : earlyTaps)
        tap.lpState = 0.0f;

    for (auto& line : fdn)
    {
        std::fill (line.buffer.begin(), line.buffer.end(), 0.0f);
        line.write = 0;
        line.lpState = 0.0f;
        line.dcState = 0.0f;
        line.dcInput = 0.0f;
    }
}

//==============================================================================
void PhysicalCabinet::setSettings (const Settings& next) noexcept
{
    if (settingsValid && next == current && ! targetValid)
    {
        // A model change asked for and taken back before the fade reached silence: the
        // fade turns round, rather than landing on the setting nobody wants any more and
        // then fading a second time to come back.
        if (pendingValid)
        {
            pendingValid = false;
            fadeDirection = 1;
        }

        return;
    }

    if (targetValid && next == target)
        return;

    // A different box, capsule, speaker or material is a different model rather than a
    // different number in this one: the motor's constants, the panels' frequencies and
    // the box's volume all change with it.
    const auto structural = ! settingsValid
                         || next.cabinet != current.cabinet
                         || next.customLayout != current.customLayout
                         || (next.customLayout && next.layout != current.layout)
                         || next.mic != current.mic
                         || next.speaker != current.speaker
                         || next.material != current.material
                         || next.openBack != current.openBack
                         || next.roomPlacement != current.roomPlacement;

    if (settingsValid && structural)
    {
        // A different cabinet or capsule is a different model, not a different number
        // in this one. Fade the old one away, rebuild at silence, fade the new one in.
        pending = next;
        pendingValid = true;
        targetValid = false;
        fadeDirection = -1;
        return;
    }

    if (! settingsValid)
    {
        // Nothing to walk from yet: the first settings build the model outright.
        current = next;
        target = next;
        targetValid = false;
        settingsValid = true;
        rebuild();
        snapGains();
        return;
    }

    // Everything else is a number in a model that already exists, so it is walked to
    // rather than jumped to. The audio thread advances it in `settle`.
    target = next;
    targetValid = true;
}

void PhysicalCabinet::snapGains() noexcept
{
    // After a rebuild at silence there is nothing to ramp from, and ramping from the
    // previous model's numbers would put a step in the first sample of the new one.
    driveGain = driveGainTarget;
    roomWetGain = roomWetTarget;
    lateGain = lateGainTarget;
    micGain = micGainTarget;
    levelSmooth = levelCompensation;

    // The cones too: a rebuilt model fading in while its taps still swept from the old
    // cabinet's delays to the new one's was a pitch glide underneath the fade.
    for (auto& tap : driverTaps)
    {
        tap.lpCoefficient = tap.targetLp;
        tap.gain = tap.targetGain;
        tap.pattern = tap.targetPattern;
        tap.delaySamples = juce::jmax (3.0f, tap.targetDelay);
    }

    for (auto& panel : panels)
        panel.gain = panel.targetGain;

    rearGain = rearTargetGain;

    for (auto& tap : earlyTaps)
    {
        tap.gain = tap.targetGain;
        tap.delaySamples = tap.targetDelay;
        tap.lpCoefficient = tap.targetLp;
    }

    for (auto& line : fdn)
    {
        line.feedback = line.targetFeedback;
        line.lpCoefficient = line.targetLp;
    }
}

void PhysicalCabinet::settle() noexcept
{
    if (! targetValid)
        return;

    // One pole towards what the controls are asking for, a control interval at a time.
    const auto a = 1.0f - std::exp (-(float) settleInterval
                                    / (settleSeconds * (float) sampleRate));
    constexpr auto epsilon = 1.0e-4f;

    const auto approach = [a] (float value, float to)
    {
        const auto next = value + a * (to - value);
        return std::abs (to - next) < epsilon ? to : next;
    };

    auto next = current;

    next.distanceCm = approach (current.distanceCm, target.distanceCm);
    next.offsetXCm = approach (current.offsetXCm, target.offsetXCm);
    next.offsetYCm = approach (current.offsetYCm, target.offsetYCm);
    next.angleDegrees = approach (current.angleDegrees, target.angleDegrees);
    next.driveDb = approach (current.driveDb, target.driveDb);
    next.roomMix = approach (current.roomMix, target.roomMix);
    next.roomSize = approach (current.roomSize, target.roomSize);
    next.roomDamping = approach (current.roomDamping, target.roomDamping);

    if (next == current)
    {
        targetValid = false;
        return;
    }

    const auto capsuleMoved = next.distanceCm != current.distanceCm;

    const auto geometryMoved = capsuleMoved
                            || next.offsetXCm != current.offsetXCm
                            || next.offsetYCm != current.offsetYCm
                            || next.angleDegrees != current.angleDegrees;

    // Everything the room is built from, and only that: the room's own geometry, where
    // the cabinet stands in it, and where the capsule is. Rebuilding it is the one
    // expensive thing in this file, so a drive knob must not drag it along.
    const auto roomMoved = next.roomSize != current.roomSize
                        || next.roomDamping != current.roomDamping
                        || next.offsetXCm != current.offsetXCm
                        || next.offsetYCm != current.offsetYCm;

    current = next;

    if (capsuleMoved)
        rebuildMic();

    if (geometryMoved)
        rebuildGeometry();

    if (roomMoved)
        rebuildRoom();

    // The two gains that are not part of any rebuild, and the send, which is a matter
    // of taste rather than of geometry.
    roomWetTarget = juce::jlimit (0.0f, 2.2f, 2.2f * std::pow (current.roomMix, 1.15f));
    driveGainTarget = Physics::voltsAtFullScale * std::pow (10.0f, current.driveDb / 20.0f);

    if (current == target)
        targetValid = false;

}

void PhysicalCabinet::rebuild() noexcept
{
    layout = current.effectiveLayout();
    mic = &Physics::mics[(size_t) juce::jlimit (0, Physics::numMics - 1, current.mic)];

    rebuildDriver();
    const auto& driverSpec = *motors[(size_t) referenceMotor].spec;

    rebuildPanels();
    rebuildMic();
    rebuildGeometry();
    rebuildRoom();

    // Normalise the model to something a bus can carry: a full-scale input a kilohertz
    // away from the cone should come out at roughly a third of full scale. The level
    // compensation then keeps that true wherever the microphone is put, which is what a
    // real engineer's preamp knob does while they move it.
    // Seven centimetres: the default control position, and the distance this model is
    // calibrated at. Everything else -- trim, drive, room -- is relative to it.
    const auto referenceDistance = 0.07f;
    const auto p = pressurePerVoltAtOneMetre (driverSpec);
    outputScale = 0.35f / juce::jmax (1.0e-6f, p * Physics::voltsAtFullScale / referenceDistance);
    outputScale *= std::pow (10.0f, layout.levelTrimDb / 20.0f);

    // Everything the model has just derived, as the number the sample loop ramps to.
    driveGainTarget = Physics::voltsAtFullScale * std::pow (10.0f, current.driveDb / 20.0f);
    roomWetTarget = juce::jlimit (0.0f, 2.2f, 2.2f * std::pow (current.roomMix, 1.15f));
}

//==============================================================================
void PhysicalCabinet::rebuildGeometry() noexcept
{
    const auto offset = microphoneOffset (current);
    const auto angle = juce::degreesToRadians (juce::jlimit (-70.0f, 70.0f, current.angleDegrees));

    // Which way the capsule faces. At zero it faces the baffle, which is where it is in
    // every photograph of a close-miked cabinet.
    const auto axisX = std::sin (angle);
    const auto axisZ = -std::cos (angle);

    // `distanceCm` is what the control says: the distance from the cone to the capsule,
    // cloth included. What the model needs is the air between the baffle and the
    // capsule, so the grille comes back off -- floored at half a centimetre, because a
    // capsule touching the cloth is as close as the geometry is allowed to get.
    const auto depth = juce::jmax (0.005f, current.distanceCm * 0.01f - layout.grilleDepthM);
    const auto polar = juce::jlimit (0.0f, 1.0f, mic->polar);

    micDepth = depth;
    micDelaySamples = juce::jlimit (1.0f, (float) panelRingSize - 3.0f,
                                    depth / Physics::speedOfSound * (float) sampleRate);

    // The back of the cone, when the back is off, has to come round the box to reach a
    // capsule in front of it: back through the chamber, out of the hole, round the side
    // and forward to the cloth. That is a path of half a metre on a 4x12, a millisecond
    // and a half, and it arrives out of phase with the front -- which is why an open
    // cabinet is thinner in the bottom and why the difference is not a level change.
    const auto openness = juce::jlimit (0.0f, 1.0f, layout.openBack);
    const auto rearPath = layout.depthM + 0.5f * layout.widthM + depth;

    rearDelaySamples = juce::jlimit (1.0f, (float) motors[0].ring.size() * 0.5f,
                                     rearPath / Physics::speedOfSound * (float) sampleRate);

    // 1/r, like every other path in this model, times how open the hole is, times what
    // the capsule's back is worth: a cardioid rejects what arrives from behind it, and
    // an omnidirectional condenser does not -- which is the difference between the two
    // when a cabinet is opened.
    rearTargetGain = current.openBack
                   ? (1.0f / juce::jmax (0.05f, rearPath)) * openness * (1.0f - 0.6f * polar)
                   : 0.0f;

    rearLp = 1.0f - std::exp (-twoPi * 1200.0f / (float) sampleRate);

    auto totalGain = 0.0f;

    for (int d = 0; d < maxDrivers; ++d)
    {
        auto& tap = driverTaps[(size_t) d];

        if (d >= activeDrivers)
        {
            tap.targetGain = 0.0f;
            tap.targetPattern = 0.0f;
            continue;
        }

        const auto& position = layout.drivers[(size_t) d];
        tap.motor = juce::jlimit (0, Physics::numSizes - 1, position.size);

        const auto dx = offset.x - position.x;
        const auto dy = offset.y - position.y;
        const auto dz = depth;
        const auto distance = std::sqrt (dx * dx + dy * dy + dz * dz);

        // The wave arrives travelling from the cone to the capsule. A microphone pointed
        // at the cone has its front axis facing the other way, so the cosine of the
        // incidence angle is the dot product against the reverse of its axis.
        const auto cosIncidence = juce::jlimit (-1.0f, 1.0f,
                                                -(dx / distance) * axisX - (dz / distance) * axisZ);

        tap.targetGain = 1.0f / juce::jmax (0.01f, distance);
        tap.targetPattern = (1.0f - polar) + polar * cosIncidence;

        // This position's pattern, summed after it is computed rather than before: the
        // other way round the makeup was the previous position's and lagged the knob.
        totalGain += std::abs (tap.targetPattern) * tap.targetGain;
        tap.targetDelay = juce::jmax (3.0f, distance / Physics::speedOfSound * (float) sampleRate);

        // A cone is a piston only on axis. Away from it, the top octaves leave in a
        // narrower beam, so what the capsule hears from across the baffle is duller than
        // what it hears from the cone in front of it.
        const auto beaming = juce::jlimit (0.04f, 1.0f, dz / distance);
        const auto corner = juce::jlimit (900.0f, 20000.0f,
                                         20000.0f * std::pow (beaming, 1.8f));

        tap.targetLp = 1.0f - std::exp (-twoPi * corner / (float) sampleRate);
    }

    // The preamp follows the microphone, the way an engineer's does: moving it changes
    // what it hears rather than how loud the take is. Every cone still arrives at its own
    // 1/r, so the *balance* the microphone hears is the physical one; this is only the
    // overall makeup, and it is computed from the sum of what is arriving rather than
    // from the nearest cone -- a microphone pulled back off a 4x12 hears four cones
    // instead of one, and a compensation that ignored that would be six decibels out.
    levelCompensation = juce::jlimit (0.08f, 14.0f, 1.0f / juce::jmax (1.0e-4f, totalGain * 0.05f));
}

//==============================================================================
void PhysicalCabinet::rebuildPanels() noexcept
{
    const auto& material = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1,
                                                                    current.material)];

    // Two plates: the baffle, which is the big face, and the side, which is deeper and
    // therefore higher. Both from the same material and the same cabinet, so a 8x10 made
    // of birch rings at a different frequency from a 1x12 made of it.
    const auto baffleHz = material.firstModeHz (layout.widthM, layout.heightM);
    const auto sideHz = material.firstModeHz (layout.depthM, layout.heightM) * 1.15f;

    // A panel is not a tuning fork: a cabinet's wall has its fundamental and a skirt of
    // half an octave either side, and it is that skirt that reads as a material rather
    // than as a whistle. So the Q is the loss factor's, capped well short of narrow.
    const auto q = juce::jlimit (1.5f, 5.0f,
                                 0.12f / juce::jmax (0.005f, material.lossFactor));

    panels[0].filter.setShape (Biquad::bandPass (baffleHz, q, sampleRate));
    panels[1].filter.setShape (Biquad::bandPass (sideHz, q * 0.8f, sampleRate));

    const auto gain = std::pow (10.0f, material.gainDb / 20.0f);
    panels[0].targetGain = gain;
    panels[1].targetGain = gain * 0.6f;

    // How loud a ringing wall is, without a magic number.
    //
    // Both paths come from the same cone, so their ratio is one line of algebra. The
    // chamber's pressure for a displacement x is Sd.x/C, and the cone's own pressure is
    // Sd.x.w^2.rho/2pi -- so at the panel's frequency the wall is
    //
    //     ratio = C . w^2 . rho / 2pi . scale / gain
    //
    // of the direct sound, whatever the cabinet or the material. Seven decibels down is
    // what a baffle does next to the cone bolted to it: audible as a colour on the note
    // and as the difference between a birch box and an MDF one, never as a second source.
    const auto w0 = twoPi * baffleHz;
    const auto ratio = std::pow (10.0f, -7.0f / 20.0f);

    panelScale = ratio * motors[(size_t) referenceMotor].driver.boxCompliance * w0 * w0 * Physics::airDensity
               / (twoPi * juce::jmax (0.05f, panels[0].targetGain));
}

//==============================================================================
void PhysicalCabinet::rebuildDriver() noexcept
{
    activeDrivers = juce::jlimit (1, maxDrivers, layout.count);
    totalCones = activeDrivers;

    // One motor per size present. The reference -- what the output is normalised
    // against -- is the size with the most cones, and the twelve on a tie, so a preset of
    // one size is normalised exactly as it always was.
    auto mostCones = -1;

    for (int s = 0; s < Physics::numSizes; ++s)
    {
        auto& motor = motors[(size_t) s];
        const auto& spec = Physics::driverForSize (s, current.speaker);
        motor.spec = &spec;
        motor.cones = layout.conesOfSize (s);

        if (motor.cones > mostCones || (motor.cones == mostCones && s == Physics::size12))
        {
            mostCones = motor.cones;
            referenceMotor = s;
        }

        rebuildMotor (motor, spec, juce::jmax (1, motor.cones), totalCones);
    }

    inputHighPass = Biquad::highPass (7.0f, 0.7f, sampleRate);
}

void PhysicalCabinet::rebuildMotor (Motor& motor, const Physics::DriverSpec& spec,
                                    int cones, int allCones) noexcept
{
    juce::ignoreUnused (cones);
    const auto cms = spec.compliance();

    // Every cone sees the box divided by how many cones are compressing it, whatever
    // their size: one chamber, shared out by cone rather than by motor.
    const auto boxLitres = layout.boxLitres / (float) juce::jmax (1, allCones);
    const auto boxCompliance = juce::jmax (1.0e-9f, boxLitres * 0.001f
                                                       / (Physics::airDensity * Physics::speedOfSound
                                                          * Physics::speedOfSound));

    auto& driver = motor.driver;
    driver = Driver {};
    driver.bl = spec.bl;
    driver.sd = spec.sd;
    driver.xmax = juce::jmax (0.0001f, spec.xmax);
    driver.stiffness = 1.0f / cms;
    driver.resistance = spec.mechanicalResistance();
    driver.invDt = 1.0f / dt;
    driver.massOverDt = spec.mms / dt;
    driver.invMassPlusDamping = 1.0f / (driver.massOverDt + driver.resistance);
    driver.inductanceOverDt = spec.le / dt;
    driver.invImpedance = 1.0f / (spec.re + driver.inductanceOverDt);
    driver.boxCompliance = boxCompliance;

    if (layout.tuningHz > 0.0f)
    {
        const auto wb = twoPi * layout.tuningHz;
        driver.portMass = 1.0f / (wb * wb * boxCompliance);
        driver.portResistance = wb * driver.portMass / 8.0f;
    }

    // An open back is a resistance across the box's compliance: the air that would have
    // been compressed escapes instead. Its corner is where the hole's impedance equals
    // the box's, and the number that says where that is is the box's own resonance -- the
    // frequency at which the box's stiffness is what the cone is working against. So a
    // cabinet that is nearly all hole gets a corner well above its fc and stops loading
    // its cone from the bottom octave up, and a 4x12 with a part back panel barely
    // changes. How open it is when it is open is the cabinet's.
    const auto vas = cms * Physics::airDensity * Physics::speedOfSound * Physics::speedOfSound
                   * spec.sd * spec.sd;
    const auto boxedHz = spec.fs * std::sqrt (1.0f + vas / juce::jmax (0.001f, boxLitres * 0.001f));

    const auto openness = juce::jlimit (0.0f, 1.0f, layout.openBack);

    if (current.openBack)
        driver.portLeak = openness * twoPi * boxedHz * boxCompliance;

    // The cone's breakup ladder: the fundamental radial mode and four harmonics of it,
    // each weaker and broader than the last. Above the first one the cone is no longer
    // pistonic, and this is the only place that is said.
    constexpr std::array<float, modeCount> ratios { 1.0f, 1.95f, 3.05f, 4.60f, 6.40f };
    constexpr std::array<float, modeCount> gainsDb { -8.0f, -12.0f, -15.0f, -18.0f, -21.0f };

    for (int i = 0; i < modeCount; ++i)
    {
        const auto q = juce::jlimit (0.7f, 10.0f, spec.breakupQ / (1.0f + 0.35f * (float) i));
        auto& mode = motor.modes[(size_t) i];
        mode = Biquad::highPass (spec.breakupHz * ratios[(size_t) i], q, sampleRate);

        const auto gain = std::pow (10.0f, gainsDb[(size_t) i] / 20.0f);
        mode.b0 *= gain;
        mode.b1 *= gain;
        mode.b2 *= gain;
    }

    motor.coneMassFilter = Biquad::lowPass (spec.hfRolloffHz, 0.7f, sampleRate);
}

//==============================================================================
void PhysicalCabinet::rebuildDiffraction() noexcept
{
    diffraction.fill (0.0f);
    diffraction[0] = 1.0f;

    // The body is an obstacle. Sound reaches the capsule directly and again around the
    // body, a little later and a little weaker, and the two comb-filter each other --
    // which is the ripple every real microphone has and no generic EQ shape has.
    const auto delaySamples = juce::jmax (1.0f, 2.0f * mic->bodyRadiusM / Physics::speedOfSound
                                                   * (float) sampleRate);

    auto amount = juce::jlimit (0.0f, 0.6f, mic->diffraction);

    for (int k = 1; k < diffractionTaps / 2; ++k)
    {
        const auto index = juce::jlimit (1, diffractionTaps - 1,
                                         juce::roundToInt ((float) k * delaySamples));

        const auto sign = (k % 2 == 0) ? 1.0f : -1.0f;
        diffraction[(size_t) index] += sign * amount;
        amount *= 0.62f;
    }

    // Flat at low frequency: a body does not change the pressure a bass note makes, it
    // only delays part of it. Normalising the sum to one is what says so.
    auto sum = 0.0f;

    for (auto tap : diffraction)
        sum += tap;

    if (std::abs (sum) > 1.0e-4f)
        for (auto& tap : diffraction)
            tap /= sum;
}

void PhysicalCabinet::rebuildMic() noexcept
{
    // The proximity effect is geometry: the further the capsule is from the cone, the
    // less of the gradient survives. Everything about it that is not geometry is the
    // capsule's own acoustic network, which is the microphone's constant. Computed here
    // rather than in rebuild() because the distance control moves on its own.
    // The capsule's distance from the cone, which is what the control reads: the same
    // number, in metres. The proximity effect is a property of that gap alone.
    const auto distanceM = juce::jmax (0.005f, current.distanceCm * 0.01f);
    proximityDb = 20.0f * std::log10 (1.0f + mic->proximity * 0.035f / distanceM);

    rebuildDiffraction();

    micFilters[0].setShape (Biquad::lowShelf (mic->proximityCornerHz, proximityDb, 0.7f, sampleRate));
    // Shape, never state: these four do not change with the distance, but assigning a
    // whole biquad would zero them every time the distance knob moved, and a reset
    // filter in front of a running signal is a click.
    micFilters[1].setShape (Biquad::highPass (mic->lowCutHz, mic->lowCutQ, sampleRate));
    micFilters[2].setShape (Biquad::peak (mic->resonanceHz, mic->resonanceDb, mic->resonanceQ, sampleRate));
    micFilters[3].setShape (Biquad::lowPass (mic->highCutHz, mic->highCutQ, sampleRate));

    // The cloth and the air between the cone and the capsule: a gentle top-end loss,
    // part of the cabinet rather than of the microphone, and the same one every time.
    micFilters[4].setShape (Biquad::onePoleLowPass (15000.0f, sampleRate));

    auto response = 1.0f;

    for (const auto& filter : micFilters)
        response *= filter.magnitudeAt (1000.0f, sampleRate);

    micGainTarget = 1.0f / juce::jmax (1.0e-3f, response);
    diffuseFactor = mic->diffuseSensitivity();
}

//==============================================================================
void PhysicalCabinet::rebuildRoom() noexcept
{
    // The room itself, from the size control. Rebuilt here rather than only with the
    // model, or the size knob moved the room microphone and nothing else: the walls, the
    // reflections and the RT60 stayed where the last cabinet change had left them while
    // the picture, drawn from the same function, showed the new room.
    room = Physics::roomFor (current.roomSize, current.roomPlacement);

    const auto alpha = juce::jlimit (0.05f, 0.9f, 0.06f + 0.62f * current.roomDamping);
    const auto reverbSeconds = juce::jlimit (0.18f, 4.0f, Physics::reverberationTime (room, alpha));
    roomReverbSeconds.store (reverbSeconds, std::memory_order_relaxed);

    const auto offset = microphoneOffset (current);
    const auto height = 0.38f;

    // **The room is listened to from inside the room, not from the grille.** A capsule
    // five centimetres from a cone is 30 dB above the walls; mixing that spill back in
    // would be a room nobody could hear, and turning the send up to compensate would be
    // an effect pretending to be physics. What this computes instead is the room *as a
    // room microphone would hear it* -- a metre or two out, where the reflections stand
    // at a level worth having. The mix control is the fader between the close microphone
    // and that one, which is exactly how a room is added in a real session.
    const auto roomMicDistance = 1.2f + 1.3f * juce::jlimit (0.0f, 1.0f, current.roomSize);

    const auto sourceX = room.positionX;
    const auto sourceY = room.positionY;
    const auto sourceZ = height;

    const auto micPosX = sourceX + offset.x;
    const auto micPosY = sourceY + roomMicDistance;
    const auto micPosZ = sourceZ + offset.y;

    const auto directX = micPosX - sourceX;
    const auto directY = micPosY - sourceY;
    const auto directZ = micPosZ - sourceZ;
    const auto directDistance = roomMicDistance;

    // The microphone points at the baffle: its axis is -y, so a wave arriving from +y
    // is on axis. Used to weight each reflection by where it comes from, which is how a
    // cardioid rejects the wall behind it.
    const auto micAxisX = -directX / directDistance;
    const auto micAxisY = -directY / directDistance;
    const auto micAxisZ = -directZ / directDistance;

    const auto patternFor = [this] (float cosIncidence)
    {
        const auto p = juce::jlimit (0.0f, 1.0f, mic->polar);
        return (1.0f - p) + p * juce::jlimit (-1.0f, 1.0f, cosIncidence);
    };

    struct Candidate
    {
        float delaySamples = 0.0f;
        float gain = 0.0f;
        float corner = 20000.0f;
    };

    std::array<Candidate, 96> candidates {};
    int count = 0;

    const auto consider = [&] (float x, float y, float z, int bounces)
    {
        if (count >= (int) candidates.size())
            return;

        const auto dx = x - micPosX;
        const auto dy = y - micPosY;
        const auto dz = z - micPosZ;
        const auto distance = std::sqrt (dx * dx + dy * dy + dz * dz);

        if (distance <= directDistance || distance > 80.0f)
            return;

        // The reflection leaves the cabinet and arrives at the room microphone after
        // the whole path, not after the difference from a close one: the close capsule's
        // own delay is a fraction of a millisecond and is already in the direct sound.
        const auto delay = distance / Physics::speedOfSound;

        if (delay > 0.12f || delay < 1.0f / (float) sampleRate)
            return;

        // Each reflection loses what the wall and the air take. Beyond the second order
        // the model stops enumerating them and the diffuse network below takes over, so
        // the ones it does enumerate carry a small lift for the ones it does not.
        const auto reflection = std::pow (1.0f - alpha, (float) juce::jlimit (1, 4, bounces));
        const auto incidence = (dx * micAxisX + dy * micAxisY + dz * micAxisZ) / juce::jmax (1.0e-6f, distance);
        const auto gain = (directDistance / distance) * reflection
                        * patternFor (incidence) * 1.2f;

        if (std::abs (gain) < 1.0e-4f)
            return;

        Candidate candidate;
        candidate.delaySamples = delay * (float) sampleRate;
        candidate.gain = gain;
        candidate.corner = 20000.0f * std::exp (-distance / 55.0f);
        candidates[(size_t) count++] = candidate;
    };

    // The image sources, up to two reflections deep, which is where the ear stops
    // counting them and the diffuse tail takes over.
    //
    // Per axis an image sits at 2mL + (1 - 2p)s, for a source at s in a room L long and p
    // either 0 or 1, and it has been reflected |2m - p| times: (0, 0) is the source
    // itself, (0, 1) and (1, 1) are the two walls once each, (+-1, 0) is both walls. The
    // lattice this replaced mirrored every axis whose index was zero, so the images it
    // called first-order were three walls deep and the source's own position was
    // never among them. Orders one and two over three axes are 6 + 18 = 24 images,
    // which is the number of early taps.
    const auto image = [] (int m, int p, float length, float source)
    {
        return 2.0f * (float) m * length + (p == 0 ? source : -source);
    };

    for (int mx = -1; mx <= 1; ++mx)
        for (int px = 0; px <= 1; ++px)
            for (int my = -1; my <= 1; ++my)
                for (int py = 0; py <= 1; ++py)
                    for (int mz = -1; mz <= 1; ++mz)
                        for (int pz = 0; pz <= 1; ++pz)
                        {
                            const auto order = std::abs (2 * mx - px) + std::abs (2 * my - py)
                                             + std::abs (2 * mz - pz);

                            if (order == 0 || order > 2)
                                continue;

                            consider (image (mx, px, room.width, sourceX),
                                      image (my, py, room.depth, sourceY),
                                      image (mz, pz, room.height, sourceZ),
                                      order);
                        }

    // Shortest first, and only as many as the filter has room for. The earliest are
    // the ones an ear separates; the rest are the beginning of the tail.
    std::sort (candidates.begin(), candidates.begin() + count,
               [] (const Candidate& a, const Candidate& b) { return a.delaySamples < b.delaySamples; });

    const auto activeTaps = juce::jmin (count, (int) earlyTaps.size());
    activeEarlyTaps.store (activeTaps, std::memory_order_relaxed);
    firstReflectionGain.store (activeTaps > 0 ? candidates[0].gain : 0.0f, std::memory_order_relaxed);

    for (int i = 0; i < (int) earlyTaps.size(); ++i)
    {
        auto& tap = earlyTaps[(size_t) i];

        if (i < activeTaps)
        {
            tap.targetDelay = juce::jmax (1.0f, candidates[(size_t) i].delaySamples);
            tap.targetGain = candidates[(size_t) i].gain;
            tap.targetLp = 1.0f - std::exp (-twoPi * clampFrequency (candidates[(size_t) i].corner, sampleRate)
                                            / (float) sampleRate);
        }
        else
        {
            tap.targetDelay = 1.0f;
            tap.targetGain = 0.0f;
            tap.targetLp = 1.0f;
        }

        // The filter's state is deliberately left alone. It used to be zeroed here, which
        // is right only when the room is built from nothing and is a click every time the
        // room is merely adjusted -- resize a room while somebody is playing and every
        // reflection's one-pole started again from zero. `resetRoom` owns that state
        // after a model change, which is the one time it has to be cleared.
    }

    //======================================================================
    // The diffuse tail. Eight delay lines at the room's mean free path, mixed through a
    // Hadamard matrix: the standard feedback delay network, whose decay time is set from
    // Sabine rather than dialled in by ear, and whose lines are long enough in a bigger
    // room to give a bigger room.
    const auto volume = room.volume();
    const auto surface = juce::jmax (1.0f, room.surfaceArea());
    const auto meanFreePath = 4.0f * volume / surface;

    constexpr std::array<float, fdnLines> spread { 0.55f, 0.68f, 0.81f, 0.95f,
                                                   1.09f, 1.24f, 1.41f, 1.60f };

    auto averageFeedback = 0.0f;

    for (int i = 0; i < fdnLines; ++i)
    {
        auto& line = fdn[(size_t) i];

        const auto seconds = juce::jlimit (0.0006f, 0.09f,
                                           meanFreePath / Physics::speedOfSound * spread[(size_t) i]);

        line.targetLength = juce::jlimit (2.0f, (float) line.mask * 0.9f, seconds * (float) sampleRate);
        line.targetFeedback = juce::jlimit (0.35f, 0.995f,
                                            std::pow (10.0f, -3.0f * seconds / juce::jmax (0.1f, reverbSeconds)));
        line.targetLp = 1.0f - std::exp (-twoPi * clampFrequency (16000.0f - 12500.0f * current.roomDamping,
                                                                  sampleRate) / (float) sampleRate);
        averageFeedback += line.targetFeedback;

        if (! roomValid)
        {
            line.length = line.targetLength;
            line.feedback = line.targetFeedback;
            line.lpCoefficient = line.targetLp;
        }
    }

    roomValid = true;

    averageFeedback /= (float) fdnLines;

    lateGainTarget = 6.0f * (1.0f - averageFeedback);

    // The room's share is set from the mix control in `settle`, which is where the rest
    // of the taste lives. The physical ratio between a reflection and a close microphone
    // is already in the tap gains.
}

//==============================================================================
float PhysicalCabinet::readDelay (const float* buffer, int writeIndex, int mask,
                                  float delaySamples) const noexcept
{
    const auto position = (float) writeIndex - delaySamples;
    const auto base = (int) std::floor (position);
    const auto weights = Lagrange::weights (position - (float) base);

    return weights[0] * buffer[(base - 1) & mask]
         + weights[1] * buffer[base & mask]
         + weights[2] * buffer[(base + 1) & mask]
         + weights[3] * buffer[(base + 2) & mask];
}

float PhysicalCabinet::readDelayLinear (const float* buffer, int writeIndex, int mask,
                                        float delaySamples) const noexcept
{
    const auto position = (float) writeIndex - delaySamples;
    const auto base = (int) std::floor (position);
    const auto fraction = position - (float) base;

    const auto a = buffer[base & mask];
    const auto b = buffer[(base + 1) & mask];

    return a + fraction * (b - a);
}

//==============================================================================
//==============================================================================
float PhysicalCabinet::stepMotor (Motor& motor, float voltage, float& peak) noexcept
{
    auto& driver = motor.driver;

    const auto backEmf = driver.bl * driver.velocity;
    const auto coilCurrent = (voltage + driver.inductanceOverDt * driver.current - backEmf)
                           * driver.invImpedance;
    driver.current = coilCurrent;

    // Klippel's two curves, as two terms: the motor weakens and the suspension
    // stiffens as the coil leaves the gap. This is what a loud speaker does, and it
    // is why it gets louder more slowly than the amp driving it.
    auto normalised = driver.displacement / driver.xmax;
    normalised = juce::jlimit (-3.0f, 3.0f, normalised);
    const auto squared = normalised * normalised;

    const auto blEffective = driver.bl * (1.0f - 0.35f * juce::jmin (1.1f, squared));
    const auto stiffnessEffective = driver.stiffness * (1.0f + 1.2f * juce::jmin (3.0f, squared));

    const auto force = blEffective * coilCurrent - stiffnessEffective * driver.displacement
                     - driver.sd * driver.boxPressure;

    const auto velocity = (driver.massOverDt * driver.velocity + force)
                        * driver.invMassPlusDamping;
    const auto acceleration = (velocity - driver.velocity) * driver.invDt;

    driver.velocity = velocity;
    driver.displacement += dt * velocity;

    if (std::abs (driver.displacement) > driver.xmax * 6.0f)
        driver.displacement = juce::jlimit (-driver.xmax * 6.0f, driver.xmax * 6.0f,
                                            driver.displacement);

    peak = juce::jmax (peak, std::abs (driver.displacement) / driver.xmax);

    //----------------------------------------------------------------------
    // The box: the air the cone compresses, and -- if it is ported -- the slug of
    // air in the port, which is a mass on that compliance and radiates on its own.
    const auto volumeVelocity = driver.sd * velocity;

    if (driver.boxCompliance > 0.0f)
    {
        const auto net = volumeVelocity - driver.portVelocity - driver.boxPressure * driver.portLeak;
        driver.boxPressure += dt * net / driver.boxCompliance;
    }

    if (driver.portMass > 0.0f)
        driver.portVelocity += dt * (driver.boxPressure
                                     - driver.portResistance * driver.portVelocity)
                             / driver.portMass;
    else
        driver.portVelocity = 0.0f;

    const auto portAcceleration = (driver.portVelocity - driver.lastPortVelocity) * driver.invDt;
    driver.lastPortVelocity = driver.portVelocity;

    //----------------------------------------------------------------------
    // What radiates is acceleration, times the area doing the accelerating. The
    // cone's modes are added on top of the piston: each one is a piece of the cone
    // moving on its own, and each radiates from the same area.
    auto modal = 0.0f;
    modal += motor.modes[0].process (acceleration);
    modal += motor.modes[1].process (acceleration);
    modal += motor.modes[2].process (acceleration);
    modal += motor.modes[3].process (acceleration);
    modal += motor.modes[4].process (acceleration);

    // The port is subtracted. Positive velocity here is the cone moving *into* the box
    // -- it is what raises the box's pressure -- so the cone's front radiates the
    // opposite of the air the port pushes out. Added, the two summed below tuning
    // where they have to cancel, and a vented box had a shelf where its 24 dB an
    // octave belongs. The cone keeps its sign so the output's polarity is the input's.
    auto pressure = (driver.sd * acceleration - portAcceleration + driver.sd * modal)
                  * (Physics::airDensity / twoPi);

    return motor.coneMassFilter.process (pressure);
}

void PhysicalCabinet::process (const float* input, float* left, float* right, int numSamples) noexcept
{
    if (! settingsValid || numSamples <= 0)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            left[i] = 0.0f;
            right[i] = 0.0f;
        }

        return;
    }

    const auto smoothGain = 1.0f - std::exp (-1.0f / (0.002f * (float) sampleRate));
    const auto smoothDelay = 1.0f - std::exp (-1.0f / (0.010f * (float) sampleRate));
    const auto smoothLevel = 1.0f - std::exp (-1.0f / (0.020f * (float) sampleRate));
    const auto smoothDrive = 1.0f - std::exp (-1.0f / (0.015f * (float) sampleRate));
    const auto fadeStep = 1.0f / juce::jmax (1.0f, 0.010f * (float) sampleRate);

    // The loop's DC blocker, at about five hertz whatever the rate: low enough to leave a
    // bass note's tail alone however many times it goes round.
    const auto dcPole = 1.0f - twoPi * 5.0f / (float) sampleRate;

    const auto fdnNorm = 0.35355339f;
    const auto oneOnSqrt8 = 0.35355339f;

    auto peak = 0.0f;

    for (int n = 0; n < numSamples; ++n)
    {
        //----------------------------------------------------------------------
        // A model change fades to silence, swaps, and comes back. Ten milliseconds
        // either way, which is under the ear's idea of a click and over a filter's idea
        // of a discontinuity.
        if (fadeDirection < 0)
        {
            fadeGain -= fadeStep;
            fadeGain = juce::jmax (0.0f, fadeGain);

            if (fadeGain <= 0.0f)
            {
                fadeGain = 0.0f;
                fadeDirection = 1;

                if (pendingValid)
                {
                    current = pending;
                    target = pending;
                    pendingValid = false;
                    targetValid = false;
                    settingsValid = true;
                    rebuild();
                    resetModel();
                    resetRoom();
                    snapGains();
                }
            }
        }
        else if (fadeDirection > 0)
        {
            fadeGain = juce::jmin (1.0f, fadeGain + fadeStep);

            if (fadeGain >= 1.0f)
                fadeDirection = 0;
        }

        // Every control interval the model walks a little way towards what the knobs are
        // asking for and rebuilds what moved. This is the interpolation: nothing that a
        // control feeds is ever stepped.
        if (++settleCounter >= settleInterval)
        {
            settleCounter = 0;
            settle();
        }

        driveGain += smoothDrive * (driveGainTarget - driveGain);
        roomWetGain += smoothDrive * (roomWetTarget - roomWetGain);
        lateGain += smoothDrive * (lateGainTarget - lateGain);
        micGain += smoothDrive * (micGainTarget - micGain);

        levelSmooth += smoothLevel * (levelCompensation - levelSmooth);

        //----------------------------------------------------------------------
        // The power amp, a capacitor stopping DC, and the coil.
        // A NaN or an infinity from upstream is refused at the door. Everything after
        // this point is a feedback loop -- the coil, the cone, the box, the room -- and
        // one non-finite sample let in would be every sample out from then on.
        const auto sample = std::isfinite (input[n]) ? input[n] : 0.0f;
        const auto voltage = inputHighPass.process (sample * driveGain);

        // Each size present is integrated once; its cones are read out of its ring below.
        // A cabinet of one size runs exactly one of these, which is what it always cost.
        auto boxPressure = 0.0f;

        for (int s = 0; s < Physics::numSizes; ++s)
        {
            auto& motor = motors[(size_t) s];

            if (motor.cones == 0)
                continue;

            const auto conePressure = stepMotor (motor, voltage, peak);
            motor.ring[(size_t) motor.write] = conePressure;
            motor.write = (motor.write + 1) & motor.ringMask;

            // The chamber is one chamber: its pressure, as the walls feel it, is each
            // motor's share of it weighted by how many of its cones are pushing.
            boxPressure += motor.driver.boxPressure * ((float) motor.cones / (float) totalCones);
        }

        auto microphone = 0.0f;

        for (int d = 0; d < activeDrivers; ++d)
        {
            auto& tap = driverTaps[(size_t) d];

            tap.delaySamples += smoothDelay * (tap.targetDelay - tap.delaySamples);
            tap.gain += smoothGain * (tap.targetGain - tap.gain);
            tap.pattern += smoothGain * (tap.targetPattern - tap.pattern);
            tap.lpCoefficient += smoothGain * (tap.targetLp - tap.lpCoefficient);

            const auto& motor = motors[(size_t) tap.motor];
            auto signal = readDelay (motor.ring.data(), (motor.write - 1) & motor.ringMask, motor.ringMask,
                                     juce::jmax (3.0f, tap.delaySamples));

            // Off axis, a cone's top octaves leave in a narrower beam than its bottom
            // ones. One pole, its corner falling with the cosine of the angle.
            tap.lpState += tap.lpCoefficient * (signal - tap.lpState);
            signal = tap.lpState;

            microphone += signal * tap.gain * tap.pattern;
        }

        //----------------------------------------------------------------------
        // The box's walls, ringing. The chamber's pressure pushes on the baffle and on
        // the side; each is a plate with its own fundamental and its own Q, so each
        // radiates a narrow band of the note the cone is playing -- an octave or so of
        // the spectrum that is the material, not the speaker. On a 4x12 in birch it sits
        // under 300 Hz; in MDF it is lower, broader and quieter.
        panelRing[(size_t) (panelWrite & panelRingMask)] = boxPressure;

        const auto walls = readDelayLinear (panelRing.data(), panelWrite, panelRingMask,
                                            micDelaySamples);

        panelWrite = (panelWrite + 1) & panelRingMask;

        auto wallPressure = 0.0f;

        for (auto& panel : panels)
            wallPressure += panel.filter.process (walls) * panel.gain;

        microphone += wallPressure * (panelScale / juce::jmax (0.005f, micDepth));

        //----------------------------------------------------------------------
        // The back of the cone, when the back is off: round the box, arriving late and
        // inverted. It is the same signal, so it is read from the same ring -- a whole
        // delay later, and after the chamber and the hole have taken the top off it.
        // Ramped like every other gain: its target moves with the distance and the angle,
        // and without this line it stayed wherever the last model change had put it.
        rearGain += smoothGain * (rearTargetGain - rearGain);

        if (rearGain > 1.0e-6f)
        {
            auto rear = 0.0f;

            for (const auto& motor : motors)
                if (motor.cones > 0)
                    rear += readDelayLinear (motor.ring.data(), (motor.write - 1) & motor.ringMask,
                                             motor.ringMask, rearDelaySamples)
                          * ((float) motor.cones / (float) totalCones);

            rearLpState += rearLp * (rear - rearLpState);
            microphone -= rearLpState * rearGain;
        }

        //----------------------------------------------------------------------
        // The capsule.
        for (auto& filter : micFilters)
            microphone = filter.process (microphone);

        diffractionHistory[(size_t) diffractionWrite] = microphone;

        auto diffracted = 0.0f;

        for (int k = 0; k < diffractionTaps; ++k)
            diffracted += diffraction[(size_t) k]
                        * diffractionHistory[(size_t) ((diffractionWrite - k + diffractionTaps * 2)
                                                       % diffractionTaps)];

        diffractionWrite = (diffractionWrite + 1) % diffractionTaps;
        microphone = diffracted * micGain;

        //----------------------------------------------------------------------
        // The room. Written once; the early taps read behind the write pointer and the
        // network is fed from the same sample.
        //
        // Fed the *faded* signal rather than the capsule's own. A cabinet or capsule
        // change swaps the model while the output is faded to silence, and the room's
        // input used to change at that instant whatever the fade was doing -- so the
        // step was stored in the delay lines and came back out at full gain a loop
        // length later, which is a click the fade cannot cover because it is over by
        // then.
        const auto fadeCurve = fadeGain * fadeGain * (3.0f - 2.0f * fadeGain);
        roomRing[(size_t) (roomWrite & roomRingMask)] = microphone * fadeCurve;

        auto early = 0.0f;

        // Every tap is read, not only the active ones: `activeEarlyTaps` changes as the
        // room is resized, and a tap dropped out of the loop would take its share of the
        // output with it in one sample. An inactive tap has a target gain of zero and
        // fades out like everything else here. It costs nothing here, incidentally: a
        // room this size always finds all twenty-four.
        for (int i = 0; i < (int) earlyTaps.size(); ++i)
        {
            auto& tap = earlyTaps[(size_t) i];
            tap.gain += smoothGain * (tap.targetGain - tap.gain);
            tap.delaySamples += smoothDelay * (tap.targetDelay - tap.delaySamples);
            tap.lpCoefficient += smoothGain * (tap.targetLp - tap.lpCoefficient);

            const auto delayed = readDelayLinear (roomRing.data(), roomWrite, roomRingMask,
                                                  juce::jmax (1.0f, tap.delaySamples));

            tap.lpState += tap.lpCoefficient * (delayed - tap.lpState);
            early += tap.gain * tap.lpState;
        }

        const auto feed = microphone * fadeCurve * lateGain;

        for (auto& line : fdn)
        {
            line.length += 0.002f * (line.targetLength - line.length);
            line.feedback += smoothGain * (line.targetFeedback - line.feedback);
            line.lpCoefficient += smoothGain * (line.targetLp - line.lpCoefficient);

            const auto position = (float) line.write - line.length;
            const auto base = (int) std::floor (position);
            const auto fraction = position - (float) base;

            const auto a = line.buffer[(size_t) (base & line.mask)];
            const auto b = line.buffer[(size_t) ((base + 1) & line.mask)];
            auto value = a + fraction * (b - a);

            line.lpState += line.lpCoefficient * (value - line.lpState);
            value = line.lpState;

            // A leak in the loop: without it, a long tail accumulates whatever DC the
            // filters leave behind until the network is offset rather than silent.
            // y = x - x[n-1] + R.y[n-1]. It used to subtract the last *output*, which is a
            // gain of 1/1.005 at DC and blocked nothing.
            const auto blocked = value - line.dcInput + dcPole * line.dcState;
            line.dcInput = value;
            line.dcState = blocked;
            value = blocked;

            fdnMix[(size_t) (&line - fdn.data())] = value * line.feedback;
        }

        // Hadamard, in place: three butterfly stages, energy preserving with the 1/sqrt8
        // that goes on afterwards.
        for (int step = 1; step < fdnLines; step <<= 1)
            for (int i = 0; i < fdnLines; i += step << 1)
                for (int j = 0; j < step; ++j)
                {
                    const auto a = fdnMix[(size_t) (i + j)];
                    const auto b = fdnMix[(size_t) (i + j + step)];
                    fdnMix[(size_t) (i + j)] = a + b;
                    fdnMix[(size_t) (i + j + step)] = a - b;
                }

        for (int i = 0; i < fdnLines; ++i)
        {
            auto& line = fdn[(size_t) i];
            const auto value = fdnMix[(size_t) i] * fdnNorm + feed * oneOnSqrt8;
            line.buffer[(size_t) (line.write & line.mask)] = value;
            line.write = (line.write + 1) & line.mask;
        }

        const auto lateLeft = 0.5f * (fdnMix[1] + fdnMix[4]) * fdnNorm;
        const auto lateRight = 0.5f * (fdnMix[2] + fdnMix[6]) * fdnNorm;

        roomWrite = (roomWrite + 1) & roomRingMask;

        // Smoothstep rather than a straight line: a linear fade starts and stops with a
        // corner in its slope, and a corner in a gain is a small click on its own.
        const auto gain = outputScale * levelSmooth * fadeCurve;

        // One microphone in one place: the direct sound and every distinct reflection
        // are where they are, in both channels. What is allowed to differ is the diffuse
        // tail, which in a real room arrives from everywhere at once.
        left[n] = (microphone + roomWetGain * (early + diffuseFactor * lateLeft)) * gain;
        right[n] = (microphone + roomWetGain * (early + diffuseFactor * lateRight)) * gain;
    }

    const auto previous = excursion.load (std::memory_order_relaxed);
    excursion.store (juce::jmax (peak, previous * 0.82f), std::memory_order_relaxed);
}

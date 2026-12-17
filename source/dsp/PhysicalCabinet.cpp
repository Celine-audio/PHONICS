#include "PhysicalCabinet.h"

#include "physics/Materials.h"

#include <algorithm>
#include <cmath>

namespace
{
    /** The analytic pressure a driver makes at a metre for a volt at 1 kHz.

        Used once, to turn the model's pascals into something a plugin can put on a bus.
        At a kilohertz the suspension and the losses are irrelevant next to the moving
        mass, so this is the mass-controlled slope of the driver and nothing else. */
    float pressurePerVoltAtOneMetre (const Physics::DriverSpec& spec) noexcept
    {
        const auto w = Dsp::twoPi * 1000.0f;
        const auto impedance = std::sqrt (spec.re * spec.re + (w * spec.le) * (w * spec.le));
        const auto acceleration = spec.bl * (1.0f / impedance) / spec.mms;

        return Physics::airDensity * spec.sd * acceleration / Dsp::twoPi;
    }

    /** Seven centimetres: the default control position, and the distance this model is
        calibrated at. Everything else -- trim, drive, room -- is relative to it. */
    constexpr float referenceDistanceM = 0.07f;

    /** How much of what reaches a microphone's face it sends back, once the face is large against
        the wave, with the cone and the baffle sending it back again: a hard disc and a paper cone
        behind grille cloth, short of all of it (ESTIMATE). */
    constexpr float echoReflection = 0.6f;

    /** The preamp's makeup: the level a capsule seven centimetres from a cone is brought to, as a
        share of what it hears across the cone's whole surface. Calibrated so the default take is
        the level it was before the cone was a surface. */
    constexpr float makeupScale = 0.0480f;

    /** How fast the excursion meter's peak falls away: about what it did at 512-sample blocks. */
    constexpr float excursionFallSeconds = 0.054f;

    int clampMicModel (int model) noexcept
    {
        return juce::jlimit (0, Physics::numMics - 1, model);
    }
}

//==============================================================================
void PhysicalCabinet::CloseMic::reset() noexcept
{
    for (auto& tap : taps)
    {
        for (auto& zone : tap.zones)
        {
            zone.weight = {};
            zone.nearWeight = {};
            zone.oddWeight = {};
            zone.oddNearWeight = {};
            zone.highGain = 0.0f;
            zone.lpState = 0.0f;
        }

        for (auto& edge : tap.edges)
            edge.gain = 0.0f;

        tap.edgeLpState = 0.0f;

        tap.cutoutFilter.reset();

        for (auto& feature : tap.individual)
            feature.reset();
    }

    for (auto& port : portTaps)
    {
        port.gain = 0.0f;
        port.lpState = 0.0f;
        port.delaySamples = juce::jmax (3.0f, port.delaySamples);
    }

    walls.reset();
    echo.reset();
    capsule.reset();
}

void PhysicalCabinet::CloseMic::snap() noexcept
{
    levelSmooth = levelCompensation;
    landOnTargets();
}

void PhysicalCabinet::CloseMic::landOnTargets() noexcept
{
    capsule.snap();
    walls.snap();
    echo.gain = echo.targetGain;
    echo.delaySamples = echo.targetDelay;

    // The cones too: a rebuilt model fading in while its taps still swept from the old
    // cabinet's delays to the new one's was a pitch glide underneath the fade.
    for (auto& tap : taps)
    {
        for (auto& zone : tap.zones)
        {
            zone.weight = zone.targetWeight;
            zone.nearWeight = zone.targetNearWeight;
            zone.oddWeight = zone.targetOddWeight;
            zone.oddNearWeight = zone.targetOddNearWeight;
            zone.highGain = zone.targetHighGain;
            zone.highDelay = zone.targetHighDelay;
            zone.delaySamples = zone.targetDelay;
            zone.lpCoefficient = zone.targetLp;
        }

        for (auto& edge : tap.edges)
        {
            edge.gain = edge.targetGain;
            edge.delaySamples = edge.targetDelay;
        }

        tap.edgeLpCoefficient = tap.edgeTargetLp;
    }

    for (auto& port : portTaps)
    {
        port.gain = port.targetGain;
        port.lpCoefficient = port.targetLp;
        port.delaySamples = juce::jmax (3.0f, port.targetDelay);
    }
}

//==============================================================================
void PhysicalCabinet::prepare (double newSampleRate)
{
    sampleRate = juce::jmax (8000.0, newSampleRate);

    // Twenty milliseconds of every size's pressure, whether or not the cabinet has a cone
    // of it: a cabinet is changed on the audio thread, and that is no place to allocate.
    const auto motorRing = Dsp::ringSizeFor ((int) (sampleRate * 0.02));

    for (auto& motor : motors)
        motor.prepare (motorRing);

    for (auto& ring : portRings)
        ring.assign ((size_t) motorRing, 0.0f);

    portMask = motorRing - 1;
    portWrite = 0;

    enclosure.prepare (sampleRate);

    room.prepare (sampleRate);

    inputHighPass = Dsp::Biquad::highPass (7.0f, 0.7f, sampleRate);

    // The primary starts running, as a microphone that is on does: the first settings land it,
    // and the first block with it off is what switches it off.
    closeMics[0].active = true;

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
    room.clear();
    excursion.store (0.0f, std::memory_order_relaxed);
}

void PhysicalCabinet::resetModel() noexcept
{
    for (auto& motor : motors)
        motor.reset();

    for (auto& ring : portRings)
        std::fill (ring.begin(), ring.end(), 0.0f);

    portWrite = 0;
    enclosure.reset();
    baffleStepState = 0.0f;
    rearStepState = 0.0f;

    inputHighPass.reset();

    for (size_t i = 0; i < closeMics.size(); ++i)
    {
        closeMics[i].reset();

        // A secondary microphone starts again from its targets when it is next on. The primary
        // is not re-landed here: it runs on through a reset as it always has, and is only
        // landed again when it comes back from being switched off (see `process`).
        if (i != 0)
            closeMics[i].active = false;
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

    if (current.isStructurallyDifferentFrom (next))
    {
        // A different cabinet or capsule is a different model, not a different number in
        // this one. Fade the old one away, rebuild at silence, fade the new one in.
        pending = next;
        pendingValid = true;
        targetValid = false;
        fadeDirection = -1;
        return;
    }

    // Everything else is a number in a model that already exists, so it is walked to
    // rather than jumped to. The audio thread advances it in `settle`.
    target = next;
    targetValid = true;
}

void PhysicalCabinet::advanceFade (float step) noexcept
{
    if (fadeDirection < 0)
    {
        fadeGain = juce::jmax (0.0f, fadeGain - step);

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
                room.resetState();
                snapGains();
            }
        }
    }
    else if (fadeDirection > 0)
    {
        fadeGain = juce::jmin (1.0f, fadeGain + step);

        if (fadeGain >= 1.0f)
            fadeDirection = 0;
    }
}

void PhysicalCabinet::settle() noexcept
{
    if (! targetValid)
        return;

    // One pole towards what the controls are asking for, a control interval at a time.
    const auto a = 1.0f - std::exp (-(float) settleInterval / (settleSeconds * (float) sampleRate));
    constexpr auto epsilon = 1.0e-4f;

    const auto approach = [a] (float value, float to)
    {
        const auto next = value + a * (to - value);
        return std::abs (to - next) < epsilon ? to : next;
    };

    auto next = current;

    next.driveDb = approach (current.driveDb, target.driveDb);
    next.ampImpedance = approach (current.ampImpedance, target.ampImpedance);
    next.ampResonance = approach (current.ampResonance, target.ampResonance);
    next.ampPresence = approach (current.ampPresence, target.ampPresence);
    next.roomMix = approach (current.roomMix, target.roomMix);
    next.roomSize = approach (current.roomSize, target.roomSize);
    next.roomDamping = approach (current.roomDamping, target.roomDamping);
    next.cabX = approach (current.cabX, target.cabX);
    next.cabY = approach (current.cabY, target.cabY);
    next.cabAngleDegrees = approach (current.cabAngleDegrees, target.cabAngleDegrees);
    next.cabTiltDegrees = approach (current.cabTiltDegrees, target.cabTiltDegrees);

    // The cabinet, when it is the same cabinet with different numbers (see
    // `isStructurallyDifferentFrom`): every number walked like a knob, the tuning re-derived from
    // the ports as they go. Going from a preset to building on it is the same box, and is taken at once.
    next.cabinet = target.cabinet;
    next.customLayout = target.customLayout;

    if (current.customLayout && target.customLayout)
    {
        auto& walkedLayout = next.layout;
        const auto& was = current.layout;
        const auto& goal = target.layout;

        walkedLayout.widthM = approach (was.widthM, goal.widthM);
        walkedLayout.heightM = approach (was.heightM, goal.heightM);
        walkedLayout.depthM = approach (was.depthM, goal.depthM);
        walkedLayout.boxLitres = approach (was.boxLitres, goal.boxLitres);
        walkedLayout.grilleDepthM = approach (was.grilleDepthM, goal.grilleDepthM);
        walkedLayout.openBack = approach (was.openBack, goal.openBack);
        walkedLayout.slantDegrees = approach (was.slantDegrees, goal.slantDegrees);

        for (int i = 0; i < goal.count; ++i)
        {
            walkedLayout.drivers[(size_t) i].x = approach (was.drivers[(size_t) i].x, goal.drivers[(size_t) i].x);
            walkedLayout.drivers[(size_t) i].y = approach (was.drivers[(size_t) i].y, goal.drivers[(size_t) i].y);
            walkedLayout.drivers[(size_t) i].rearMounted = goal.drivers[(size_t) i].rearMounted;
        }

        for (int i = 0; i < goal.portCount; ++i)
        {
            auto& port = walkedLayout.ports[(size_t) i];
            port.widthM = approach (was.ports[(size_t) i].widthM, goal.ports[(size_t) i].widthM);
            port.heightM = approach (was.ports[(size_t) i].heightM, goal.ports[(size_t) i].heightM);
            port.lengthM = approach (was.ports[(size_t) i].lengthM, goal.ports[(size_t) i].lengthM);
            port.x = approach (was.ports[(size_t) i].x, goal.ports[(size_t) i].x);
            port.y = approach (was.ports[(size_t) i].y, goal.ports[(size_t) i].y);
        }

        // Landed when every number has: the target's own tuning, then, rather than one re-derived
        // from numbers that are equal to it but arrived at differently.
        auto landed = walkedLayout;
        landed.tuningHz = goal.tuningHz;
        walkedLayout.tuningHz = landed == goal ? goal.tuningHz : Physics::portTuningHz (walkedLayout.ports, walkedLayout.portCount, walkedLayout.boxLitres);
    }
    else
    {
        next.layout = target.layout;
    }

    for (int i = 0; i < 2; ++i)
    {
        next.roomMics[(size_t) i].x = approach (current.roomMics[(size_t) i].x, target.roomMics[(size_t) i].x);
        next.roomMics[(size_t) i].y = approach (current.roomMics[(size_t) i].y, target.roomMics[(size_t) i].y);
    }

    for (int i = 0; i < CabinetSettings::maxMics; ++i)
    {
        const auto& from = current.mics[(size_t) i];
        const auto& to = target.mics[(size_t) i];
        auto& out = next.mics[(size_t) i];

        out.distanceCm = approach (from.distanceCm, to.distanceCm);
        out.offsetXCm = approach (from.offsetXCm, to.offsetXCm);
        out.offsetYCm = approach (from.offsetYCm, to.offsetYCm);
        out.angleDegrees = approach (from.angleDegrees, to.angleDegrees);
        out.elevationDegrees = approach (from.elevationDegrees, to.elevationDegrees);
        out.levelDb = approach (from.levelDb, to.levelDb);
        out.pan = approach (from.pan, to.pan);

        // Not walked. A microphone is switched on and off, its polarity is flipped, and a
        // model is changed when it is off, all at once: the gain that makes a switch
        // audible is ramped per sample, and a model that is off has nothing to hear.
        out.enabled = to.enabled;
        out.invert = to.invert;
        out.rear = to.rear;
        out.model = to.model;
    }

    if (next == current)
    {
        targetValid = false;
        return;
    }

    using juce::exactlyEqual;

    std::array<bool, CabinetSettings::maxMics> modelMoved {}, capsuleMoved {}, geometryMoved {};

    for (int i = 0; i < CabinetSettings::maxMics; ++i)
    {
        const auto& from = current.mics[(size_t) i];
        const auto& out = next.mics[(size_t) i];

        modelMoved[(size_t) i] = from.model != out.model;
        capsuleMoved[(size_t) i] = ! exactlyEqual (out.distanceCm, from.distanceCm);

        const auto offsetMoved = ! exactlyEqual (out.offsetXCm, from.offsetXCm)
                              || ! exactlyEqual (out.offsetYCm, from.offsetYCm);

        geometryMoved[(size_t) i] = capsuleMoved[(size_t) i] || offsetMoved
                                 || from.rear != out.rear
                                 || ! exactlyEqual (out.angleDegrees, from.angleDegrees)
                                 || ! exactlyEqual (out.elevationDegrees, from.elevationDegrees);
    }

    // Everything the room is built from, and only that: the room's own geometry, where the
    // cabinet stands and which way it faces in it, and where each room microphone stands on
    // the floor. Rebuilding it is the one expensive thing the model does, so a drive knob must
    // not drag it along. The close microphones are not in it: the room hears the cabinet.
    const auto roomMicMoved = [this, &next] (int i)
    {
        return ! exactlyEqual (next.roomMics[(size_t) i].x, current.roomMics[(size_t) i].x)
            || ! exactlyEqual (next.roomMics[(size_t) i].y, current.roomMics[(size_t) i].y);
    };

    const auto layoutMoved = next.effectiveLayout() != current.effectiveLayout();

    const auto tiltMoved = ! exactlyEqual (next.cabTiltDegrees, current.cabTiltDegrees);

    const auto roomMoved = ! exactlyEqual (next.roomSize, current.roomSize)
                        || ! exactlyEqual (next.roomDamping, current.roomDamping)
                        || ! exactlyEqual (next.cabX, current.cabX)
                        || ! exactlyEqual (next.cabY, current.cabY)
                        || ! exactlyEqual (next.cabAngleDegrees, current.cabAngleDegrees)
                        || tiltMoved
                        || roomMicMoved (0)
                        || roomMicMoved (1);

    const auto amplifierMoved = ! (next.amplifierShape() == current.amplifierShape());
    const auto speakerMoved = ! (next.speakerShape() == current.speakerShape());

    current = next;

    if (amplifierMoved)
        for (auto& motor : motors)
            motor.setAmplifier (current.amplifierShape());

    if (speakerMoved)
        for (auto& motor : motors)
            motor.setSpeakerShape (current.speakerShape());

    // A cabinet walked: everything it reaches is re-derived, the microphones' geometry and the room
    // with it, so the per-microphone and room rebuilds below have nothing left to do for it.
    if (layoutMoved)
        retuneLayout();

    for (int i = 0; i < CabinetSettings::maxMics; ++i)
    {
        if (modelMoved[(size_t) i])
        {
            rebuildMic (i);
            continue;
        }

        if (capsuleMoved[(size_t) i])
            rebuildMicCapsule (i);

        if (geometryMoved[(size_t) i] || tiltMoved)
            rebuildMicGeometry (i);
    }

    if (roomMoved)
        rebuildRoom();

    updateDriveAndSend();

    if (current == target)
        targetValid = false;
}

void PhysicalCabinet::snapGains() noexcept
{
    driveGain = driveGainTarget;
    roomSend = roomSendTarget;
    room.snap();

    for (auto& mic : closeMics)
    {
        mic.snap();
        mic.gain = mic.gainTarget;
        mic.panLeft = mic.panLeftTarget;
        mic.panRight = mic.panRightTarget;
    }
}

//==============================================================================
void PhysicalCabinet::rebuild() noexcept
{
    layout = current.effectiveLayout();

    rebuildMotors();

    for (int i = 0; i < CabinetSettings::maxMics; ++i)
        rebuildMic (i);

    rebuildRoom();
    updateOutputScale();
    updateDriveAndSend();
}

void PhysicalCabinet::updateOutputScale() noexcept
{
    // Normalise the model to something a bus can carry: a full-scale input a kilohertz
    // away from the cone should come out at roughly a third of full scale. The level
    // compensation then keeps that true wherever the microphone is put, which is what a
    // real engineer's preamp knob does while they move it. Nothing per cabinet: a cabinet is as
    // loud as its speakers and its box make it. (The 1.9 dB is where the default take was
    // calibrated, the Traditional 4x12's level when each cabinet carried a trim of its own.)
    const auto& reference = motors[(size_t) referenceMotor];
    const auto p = pressurePerVoltAtOneMetre (*reference.spec());
    outputScale = 0.35f * std::pow (10.0f, 1.9f / 20.0f) / juce::jmax (1.0e-6f, p * Physics::voltsAtFullScale / referenceDistanceM);
}

void PhysicalCabinet::retuneLayout() noexcept
{
    layout = current.effectiveLayout();

    const auto& material = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, current.material)];
    enclosure.retune (layout, material, driversPresent(), current.openBack, sampleRate);

    for (int i = 0; i < CabinetSettings::maxMics; ++i)
    {
        closeMics[(size_t) i].walls.build (material, layout, enclosure.compliancePerCone(), sampleRate);
        rebuildMicGeometry (i);
    }

    rebuildRoom();
    updateOutputScale();
}

void PhysicalCabinet::updateDriveAndSend() noexcept
{
    // The room's share is a matter of taste rather than of geometry: the physical ratio
    // between a reflection and a close microphone is already in the room's tap gains.
    roomSendTarget = juce::jlimit (0.0f, 2.2f, 2.2f * std::pow (current.roomMix, 1.15f));
    driveGainTarget = Physics::voltsAtFullScale * std::pow (10.0f, current.driveDb / 20.0f);

    updateMicGains();
}

void PhysicalCabinet::updateMicGains() noexcept
{
    for (int i = 0; i < CabinetSettings::maxMics; ++i)
    {
        const auto& settings = current.mics[(size_t) i];
        auto& mic = closeMics[(size_t) i];

        // On or silent, and the gain walks between the two in `process`.
        const auto on = settings.enabled;
        const auto level = std::pow (10.0f, settings.levelDb / 20.0f);

        mic.gainTarget = on ? (settings.invert ? -level : level) : 0.0f;

        // Constant-power pan normalised to unity at centre (pan = 0).
        const auto angle = (juce::jlimit (-1.0f, 1.0f, settings.pan) + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        mic.panLeftTarget = std::cos (angle) * juce::MathConstants<float>::sqrt2;
        mic.panRightTarget = std::sin (angle) * juce::MathConstants<float>::sqrt2;
    }
}

void PhysicalCabinet::rebuildMotors() noexcept
{
    activeCones = juce::jlimit (1, maxCones, layout.count);
    totalCones = activeCones;

    // One motor per size present. The reference -- what the output is normalised
    // against -- is the size with the most cones, and the twelve on a tie, so a preset of
    // one size is normalised exactly as it always was.
    auto mostCones = -1;

    for (int s = 0; s < Physics::numSizes; ++s)
    {
        auto& motor = motors[(size_t) s];
        const auto cones = layout.conesOfSize (s);

        if (cones > mostCones || (cones == mostCones && s == Physics::size12))
        {
            mostCones = cones;
            referenceMotor = s;
        }

        motor.setAmplifier (current.amplifierShape());
        motor.setSpeakerShape (current.speakerShape());
        motor.build (Physics::driverForSize (s, current.speaker, current.speaker10), cones, sampleRate);
    }

    // The air inside, which every motor pushes into and is pushed back by, and the openings it
    // breathes through: the ports, or with the back off the hole, and nothing else.
    const auto& material = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, current.material)];
    enclosure.build (layout, material, driversPresent(), current.openBack, sampleRate);
    activePorts = enclosure.activePorts();

    inputHighPass = Dsp::Biquad::highPass (7.0f, 0.7f, sampleRate);
}

bool PhysicalCabinet::radiatesFromBack() const noexcept
{
    if (current.openBack)
        return activePorts > 0;

    for (int p = 0; p < activePorts; ++p)
        if (layout.ports[(size_t) p].rear)
            return true;

    return false;
}

std::array<const Physics::DriverSpec*, Physics::numSizes> PhysicalCabinet::driversPresent() const noexcept
{
    std::array<const Physics::DriverSpec*, Physics::numSizes> present {};

    for (int s = 0; s < Physics::numSizes; ++s)
        if (motors[(size_t) s].cones() > 0)
            present[(size_t) s] = motors[(size_t) s].spec();

    return present;
}

void PhysicalCabinet::rebuildMic (int slot) noexcept
{
    auto& mic = closeMics[(size_t) slot];

    mic.spec = &Physics::mics[(size_t) clampMicModel (current.mics[(size_t) slot].model)];

    const auto& material = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, current.material)];
    mic.walls.build (material, layout, enclosure.compliancePerCone(), sampleRate);

    // Each speaker's own differences, about the mean of its size's (`Physics::coneSpread`).
    for (int s = 0; s < Physics::numSizes; ++s)
    {
        const auto cones = layout.conesOfSize (s);
        auto meanLevel = 0.0f;
        std::array<float, 3> meanFeature {};

        for (int d = 0; d < activeCones; ++d)
            if (layout.drivers[(size_t) d].size == s)
            {
                meanLevel += Physics::coneSpread[(size_t) d].sensitivityDb / (float) cones;

                for (size_t f = 0; f < meanFeature.size(); ++f)
                    meanFeature[f] += Physics::coneSpread[(size_t) d].features[f].db / (float) cones;
            }

        for (int d = 0; d < activeCones; ++d)
        {
            if (layout.drivers[(size_t) d].size != s)
                continue;

            auto& tap = mic.taps[(size_t) d];
            const auto& spread = Physics::coneSpread[(size_t) d];
            const auto& spec = *motors[(size_t) s].spec();
            const auto several = cones > 1;

            tap.sensitivity = several ? std::pow (10.0f, (spread.sensitivityDb - meanLevel) / 20.0f) : 1.0f;
            for (size_t f = 0; f < tap.individual.size(); ++f)
            {
                const auto& feature = spread.features[f];
                tap.individual[f].setShape (Dsp::Biquad::peak (juce::jmin (spec.breakupHz * feature.ratio, 0.4f * (float) sampleRate),
                                                               several ? feature.db - meanFeature[f] : 0.0f, Physics::coneFeatureQ, sampleRate));
            }
        }
    }

    rebuildMicCapsule (slot);
    rebuildMicGeometry (slot);
}

void PhysicalCabinet::rebuildMicCapsule (int slot) noexcept
{
    auto& mic = closeMics[(size_t) slot];
    mic.capsule.build (*mic.spec, sampleRate);
}

void PhysicalCabinet::rebuildRoom() noexcept
{
    // The baffle step's corner: half its depth at 115 Hz over the baffle's width in metres (Olson),
    // the shelf's own corner a little above.
    baffleStepCoefficient = Dsp::onePoleCoefficient (1.4f * 115.0f / juce::jmax (0.2f, layout.widthM), sampleRate);

    // Rebuilt with the size control rather than only with the model, so the walls, the
    // reflections and the RT60 move with the picture, which is drawn from the same room. The
    // cabinet is placed in the room, and each room microphone stands where its fractions say,
    // aimed at the cabinet.
    Room::Shape shape;
    shape.size = current.roomSize;
    shape.damping = current.roomDamping;
    shape.cabX = current.cabX;
    shape.cabY = current.cabY;
    shape.cabAngleDegrees = current.cabAngleDegrees;
    // A slanted front aims the cones on it upwards, which the room hears as the cabinet leaning
    // back by that much over its share of the cones. Straight, the term is an exact zero.
    auto slanted = 0;

    for (int i = 0; i < layout.count; ++i)
        if (Physics::slantSetbackM (layout, layout.drivers[(size_t) i].y) > 0.0f)
            ++slanted;

    shape.cabTiltDegrees = current.cabTiltDegrees
                         + layout.slantDegrees * (float) slanted / (float) juce::jmax (1, layout.count);
    shape.cabWidthM = layout.widthM;
    shape.cabDepthM = layout.depthM;
    shape.cabSourceHeightM = layout.soundHeightM();
    shape.cabHeightM = layout.heightM;
    shape.frontRadiusM = std::sqrt (motors[(size_t) referenceMotor].spec()->sd / juce::MathConstants<float>::pi);

    // The back, as the room hears it: the hole, from the middle of the back, or the back ports
    // together, from the middle of their mouths.
    shape.rearOpen = radiatesFromBack();

    if (current.openBack)
    {
        const auto& material = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, current.material)];
        shape.rearHeightM = 0.5f * layout.heightM;
        shape.rearRadiusM = Physics::openBackHole (layout.widthM, layout.heightM, layout.openBack, material.thicknessM).radiusM;
    }
    else if (shape.rearOpen)
    {
        auto area = 0.0f, up = 0.0f;
        auto rear = 0;

        for (int p = 0; p < activePorts; ++p)
            if (const auto& port = layout.ports[(size_t) p]; port.rear)
            {
                area += port.areaM2();
                up += port.y;
                ++rear;
            }

        shape.rearHeightM = 0.5f * layout.heightM + up / (float) juce::jmax (1, rear);
        shape.rearRadiusM = std::sqrt (area / juce::MathConstants<float>::pi);
    }

    shape.pair = current.roomMicMode != 0;
    shape.micPolar = Physics::roomMicPolar (current.roomMicPattern);
    shape.micFractions = current.roomMics;

    room.build (shape);
}

void PhysicalCabinet::rebuildMicGeometry (int slot) noexcept
{
    auto& mic = closeMics[(size_t) slot];
    const auto& settings = current.mics[(size_t) slot];

    const auto offset = current.microphoneOffset (slot);
    const auto angle = juce::degreesToRadians (juce::jlimit (-70.0f, 70.0f, settings.angleDegrees));
    const auto elevation = juce::degreesToRadians (juce::jlimit (-70.0f, 70.0f, settings.elevationDegrees));

    const auto rearMic = settings.rear;

    // Which way the capsule faces. At zero a front mic faces -z (into the baffle); a rear mic
    // stands behind the back panel and faces +z (forward into the cabinet).
    const auto level = std::cos (elevation);
    const auto axisX = std::sin (angle) * level;
    const auto axisY = std::sin (elevation);
    const auto axisZ = (rearMic ? 1.0f : -1.0f) * std::cos (angle) * level;

    // `distanceCm` is what the control says: from the cone (front) or from the back panel (rear).
    const auto depth = rearMic ? juce::jmax (0.01f, settings.distanceCm * 0.01f)
                               : juce::jmax (0.005f, settings.distanceCm * 0.01f - layout.grilleDepthM);
    const auto polar = juce::jlimit (0.0f, 1.0f, mic.spec->polar);

    mic.walls.setCapsuleDepth (depth, sampleRate);

    // The echo between the microphone's face and the cabinet (`MicEcho`): on an open back the
    // rear opening reflects less than a solid panel.
    {
        const auto h = juce::jmax (0.01f, settings.distanceCm * 0.01f);
        const auto face = juce::jmax (0.005f, mic.spec->bodyRadiusM);
        const auto facing = juce::jmax (0.0f, rearMic ? axisZ : -axisZ);
        const auto backReflect = (rearMic && current.openBack) ? (1.0f - 0.7f * layout.openBack) : 1.0f;
        mic.echo.targetDelay = juce::jlimit (1.0f, (float) MicEcho::ringSize - 4.0f, 2.0f * h / Physics::speedOfSound * (float) sampleRate);
        mic.echo.targetGain = echoReflection * backReflect * facing * facing;
        mic.echo.highPass = Dsp::onePoleCoefficient (juce::jlimit (200.0f, 20000.0f, Physics::speedOfSound * 4.0f * h / (Dsp::twoPi * face * face)), sampleRate);
    }

    // The walls are heard as the board they are: behind a closed-back cab, the rear panel is
    // directly in front of the capsule and carries more of the heard sound.
    const auto board = 0.4f * std::sqrt (layout.widthM * layout.heightM);
    const auto wallScale = rearMic ? (current.openBack ? 0.8f : 1.8f) : 1.0f;
    mic.walls.setHeardGain (wallScale / std::sqrt (depth * depth + board * board));

    auto totalGain = 0.0f;
    const auto toSamples = (float) sampleRate / Physics::speedOfSound;

    for (int d = 0; d < maxCones; ++d)
    {
        auto& tap = mic.taps[(size_t) d];

        if (d >= activeCones)
        {
            for (auto& zone : tap.zones)
            {
                zone.targetWeight = {};
                zone.targetNearWeight = {};
                zone.targetOddWeight = {};
                zone.targetOddNearWeight = {};
                zone.targetHighGain = 0.0f;
            }

            for (auto& edge : tap.edges)
                edge.targetGain = 0.0f;

            continue;
        }

        const auto& position = layout.drivers[(size_t) d];
        tap.motor = juce::jlimit (0, Physics::numSizes - 1, position.size);
        const auto& spec = *motors[(size_t) tap.motor].spec();

        // The cone's effective radius, from its piston area, and its depth.
        const auto radius = std::sqrt (spec.sd / juce::MathConstants<float>::pi);
        const auto coneDepth = Motor::Zones::depthOfDiameter * spec.diameterM;

        if (rearMic && ! current.openBack)
        {
            // Rear mic behind a closed-back cabinet: the solid wooden back blocks direct cone
            // radiation, so the capsule hears the front of the cone diffracted around the box
            // edges (dark, low-passed by the detour) plus rear panel vibration via `mic.walls`.
            for (auto& zone : tap.zones)
            {
                zone.targetWeight = {};
                zone.targetNearWeight = {};
                zone.targetOddWeight = {};
                zone.targetOddNearWeight = {};
                zone.targetHighGain = 0.0f;
            }

            const auto halfD = 0.5f * layout.depthM, halfH = 0.5f * layout.heightM;
            const Physics::BoxPoint from { position.x, halfD + 0.01f, halfH + position.y };
            const Physics::BoxPoint to { offset.x, -halfD - depth, halfH + offset.y };
            const auto path = Physics::pathRoundBox (from, to, { layout.widthM, layout.depthM, layout.heightM });

            const auto& arrive = path.arrivesFrom;
            const auto ex = arrive.x - offset.x, ey = (arrive.z - halfH) - offset.y, ez = (arrive.y + halfD) + depth;
            const auto toEdge = juce::jmax (1.0e-3f, std::sqrt (ex * ex + ey * ey + ez * ez));
            const auto cosInc = juce::jlimit (-1.0f, 1.0f, (ex * axisX + ey * axisY + ez * axisZ) / toEdge);
            const auto pattern = (1.0f - polar) + polar * cosInc;

            const auto corner = Physics::seriesCornerHz (Physics::beamCornerHz (radius, -1.0f),
                                                         Physics::diffractionCornerHz (path.detour()));
            tap.edgeTargetLp = Dsp::onePoleCoefficient (Dsp::clampFrequency (corner, sampleRate), sampleRate);
            tap.edges[0].targetGain = pattern / juce::jmax (0.05f, path.length);
            tap.edges[0].targetDelay = juce::jmax (3.0f, path.length * toSamples);

            for (size_t e = 1; e < 4; ++e)
                tap.edges[e].targetGain = 0.0f;

            tap.cutoutFilter.setShape (Dsp::Biquad {});
            totalGain += 0.35f / juce::jmax (0.05f, path.length);
            continue;
        }

        // On a slanted front the cone's plane is tilted: up its face is up and back, and its axis
        // looks up by the slant. Straight (or viewed from behind an open back), both are square.
        const auto setback = rearMic ? 0.0f : Physics::slantSetbackM (layout, position.y);
        const auto slant = setback > 0.0f ? juce::degreesToRadians (layout.slantDegrees) : 0.0f;
        const auto upFaceY = std::cos (slant), upFaceZ = -std::sin (slant);
        const auto normalY = std::sin (slant), normalZ = std::cos (slant);

        // The capsule in the cone's own frame: across it, up its face, and out along its axis.
        // Behind an open-back cabinet, the capsule looks through the rear opening at the back of
        // the cone (inverted polarity, sitting `depth + depthM - grilleDepthM` behind it).
        const auto cx = position.x, cy = position.y, cz = -setback;
        const auto toMicX = offset.x - cx, toMicY = offset.y - cy;
        const auto toMicZ = rearMic ? (depth + juce::jmax (0.05f, layout.depthM - layout.grilleDepthM)) : (depth - cz);
        const auto across = toMicX, up = toMicY * upFaceY + toMicZ * upFaceZ;
        const auto out = toMicY * normalY + toMicZ * normalZ;
        const auto inPlane = std::sqrt (across * across + up * up);

        // The capsule's axis in the cone's frame.
        const auto axisUp = axisY * upFaceY + (rearMic ? -axisZ : axisZ) * upFaceZ;
        const auto axisOut = axisY * normalY + (rearMic ? -axisZ : axisZ) * normalZ;
        const auto axisTowards = inPlane > 1.0e-5f ? (across * axisX + up * axisUp) / inPlane : 0.0f;

        // Rear-of-cone polarity is inverted relative to the front, scaled by the open-back opening.
        const auto conePolarity = rearMic ? -std::sqrt (juce::jlimit (0.15f, 1.0f, layout.openBack)) : 1.0f;

        // The capsule as a pressure part and a gradient part: (1 - g) + g cos(theta) far away, and
        // close up the gradient part's near field besides. Its diaphragm, the size it is.
        const auto omni = 1.0f - polar;
        const auto gradient = polar;
        // What cancels itself off-axis is wider than the diaphragm: the grille and the front of the
        // body around it are part of the opening (ESTIMATE: halfway to the body's edge, which puts an
        // SM57 a few decibels down at 6 to 10 kHz at 45 degrees, as Shure's polar plots have it).
        const auto diaphragm = juce::jmax (0.002f, 0.5f * (mic.spec->capsuleRadiusM + juce::jmax (mic.spec->capsuleRadiusM, mic.spec->bodyRadiusM)));

        // Where round the cone the capsule's foot is, against the way this speaker's modes that go
        // round it lie (`Physics::coneSpread`): one over the flank they peak on, minus one over the
        // other, nothing on the line between.
        const auto orientation = juce::degreesToRadians (Physics::coneSpread[(size_t) d].nodalDegrees);
        const auto facing = inPlane > 1.0e-5f ? (across * std::cos (orientation) + up * std::sin (orientation)) / inPlane : 0.0f;

        // Rear-mounted speakers sit behind the baffle's circular cutout tunnel (depth = board
        // thickness); front-mounted speakers sit flush on the front face (zero tunnel depth).
        const auto boardThickness = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, current.material)].thicknessM;
        const auto cutoutDepth = position.rearMounted ? boardThickness : 0.0f;

        for (size_t z = 0; z < (size_t) Motor::Zones::count; ++z)
        {
            auto& zone = tap.zones[z];
            const auto inner = Motor::Zones::innerRadius[z] * radius;
            const auto outer = Motor::Zones::outerRadius[z] * radius;
            const auto height = juce::jmax (1.0e-3f, out + Motor::Zones::recess[z] * coneDepth + cutoutDepth);

            // How far the zone reaches, from the capsule: across the plane, from the nearest point
            // of the annulus to its farthest.
            const auto nearest = juce::jmax (0.0f, juce::jmax (inner - inPlane, inPlane - outer));
            const auto farthest = inPlane + outer;
            const auto shortest = std::sqrt (height * height + nearest * nearest);
            const auto longest = std::sqrt (height * height + farthest * farthest);
            const auto step = (longest - shortest) / (float) zoneBins;

            /** The arc of the circle about the capsule's foot, at distance R, that lies on the annulus:
                its angle theta, and the mean cosine of the angle the capsule hears it at. The arc runs
                from psi1 to psi2 either side of the line from the cone's centre through the foot, so
                the two halves' sideways parts cancel and the mean is closed-form. */
            struct Arc { float angle, cosine, odd; };

            const auto arcAt = [&] (float distance)
            {
                const auto q2 = juce::jmax (0.0f, distance * distance - height * height);
                const auto q = std::sqrt (q2);
                const auto r = juce::jmax (1.0e-4f, distance);

                if (inPlane < 1.0e-5f || q < 1.0e-6f)
                {
                    const auto on = q >= inner && q <= outer;
                    return Arc { on ? Dsp::twoPi : 0.0f, -height * axisOut / r, 0.0f };
                }

                const auto lo = juce::jlimit (-1.0f, 1.0f, (inner * inner - inPlane * inPlane - q2) / (2.0f * inPlane * q));
                const auto hi = juce::jlimit (-1.0f, 1.0f, (outer * outer - inPlane * inPlane - q2) / (2.0f * inPlane * q));
                const auto psi1 = std::acos (hi), psi2 = std::acos (lo);
                const auto span = psi2 - psi1;

                if (span <= 0.0f)
                    return Arc { 0.0f, 0.0f, 0.0f };

                // The arc weighed by cos(alpha), alpha its point's angle round the cone from the foot's
                // direction: (inPlane + q cos psi) / its radius, by Simpson over the arc, both halves.
                const auto roundTheCone = [&] (float psi)
                {
                    const auto c = std::cos (psi);
                    const auto radiusThere = std::sqrt (juce::jmax (1.0e-10f, inPlane * inPlane + q2 + 2.0f * inPlane * q * c));
                    return (inPlane + q * c) / radiusThere;
                };
                const auto odd = 2.0f * span / 6.0f * (roundTheCone (psi1) + 4.0f * roundTheCone (0.5f * (psi1 + psi2)) + roundTheCone (psi2));

                const auto meanCosPsi = span > 1.0e-4f ? (std::sin (psi2) - std::sin (psi1)) / span : std::cos (psi1);
                return Arc { 2.0f * span, juce::jlimit (-1.0f, 1.0f, (q * axisTowards * meanCosPsi - height * axisOut) / r), odd };
            };

            // Each stretch of R: theta, as the mean of three looks inside it, the cosine there, and the
            // stretch's middle distance. The pressure the capsule takes from it is theta times its
            // pattern; the gradient's near field is theta times g cos over R.
            std::array<float, zoneBins> pressureArc {}, nearArc {}, oddArc {}, oddNearArc {};

            // Above breakup, patch by patch: the zone's area, and the sum of each stretch's area over
            // its distance squared, the capsule's pattern squared in it, and where that power comes from.
            auto area = 0.0f, power = 0.0f, powerDistance = 0.0f;
            auto lowFrequencyGain = 0.0f, sideways = 0.0f, weightSum = 0.0f;

            for (size_t k = 0; k < (size_t) zoneBins; ++k)
            {
                const auto from = shortest + (float) k * step;
                const auto middle = from + 0.5f * step;
                const auto mid = arcAt (middle);
                const auto theta = (arcAt (from + step * (1.0f / 6.0f)).angle + mid.angle + arcAt (from + step * (5.0f / 6.0f)).angle) / 3.0f;
                const auto pattern = omni + gradient * mid.cosine;

                pressureArc[k] = theta * pattern;
                const auto stretchArea = theta * middle * step;
                const auto heardThere = stretchArea * pattern * pattern / (middle * middle);
                area += stretchArea;
                power += heardThere;
                powerDistance += heardThere * middle;
                nearArc[k] = theta * gradient * mid.cosine * Physics::speedOfSound / juce::jmax (1.0e-3f, middle);
                oddArc[k] = facing * mid.odd * pattern;
                oddNearArc[k] = facing * mid.odd * gradient * mid.cosine * Physics::speedOfSound / juce::jmax (1.0e-3f, middle);

                const auto share = theta * step;
                lowFrequencyGain += share * std::abs (pattern);

                // Heard from behind, the body is in the way as well: as far off as it gets.
                sideways += share * (mid.cosine < 0.0f ? 1.0f : std::sqrt (juce::jmax (0.0f, 1.0f - mid.cosine * mid.cosine)));
                weightSum += share;
            }

            // The integral of an acceleration over a stretch of R is c times the difference of the
            // velocities at its ends; the zone's velocity ring is rho Sd v / 2 pi, which carries the
            // integral's own 1 / 2 pi, so the weights are c / Sd times the changes in what each arc
            // gives (summation by parts), on the velocity for the pressure and on its integral for
            // the near field. At low frequencies the zone's pressure is the integral of theta over R
            // over Sd, per unit of the ring's per-metre pressure: its area over its distance.
            const auto scale = conePolarity * Physics::speedOfSound / spec.sd;

            for (size_t k = 0; k <= (size_t) zoneBins; ++k)
            {
                const auto pressureBefore = k > 0 ? pressureArc[k - 1] : 0.0f;
                const auto pressureAfter = k < (size_t) zoneBins ? pressureArc[k] : 0.0f;
                const auto nearBefore = k > 0 ? nearArc[k - 1] : 0.0f;
                const auto nearAfter = k < (size_t) zoneBins ? nearArc[k] : 0.0f;

                zone.targetWeight[k] = (pressureAfter - pressureBefore) * scale;
                zone.targetNearWeight[k] = (nearAfter - nearBefore) * scale;
                zone.targetOddWeight[k] = ((k < (size_t) zoneBins ? oddArc[k] : 0.0f) - (k > 0 ? oddArc[k - 1] : 0.0f)) * scale;
                zone.targetOddNearWeight[k] = ((k < (size_t) zoneBins ? oddNearArc[k] : 0.0f) - (k > 0 ? oddNearArc[k - 1] : 0.0f)) * scale;
                zone.targetDelay[k] = juce::jmax (1.0f, (shortest + (float) k * step) * toSamples);
            }

            // The cap is a stiff dome glued on, and moves as one: only the paper rings go patch by patch.
            const auto patchwise = z != (size_t) Motor::Zones::cap;
            constexpr auto coherent = Motor::Zones::coherentShare;
            zone.targetHighGain = patchwise ? conePolarity * std::sqrt ((1.0f - coherent * coherent) * area * power) / spec.sd : 0.0f;
            zone.patchwise = patchwise;
            zone.targetHighDelay = juce::jmax (1.0f, (power > 0.0f ? powerDistance / power : shortest) * toSamples);

            // A diaphragm of radius a heard at an angle theta starts to cancel itself where its two
            // edges are a radian apart: k a sin(theta) of one, c / (2 pi a sin theta).
            const auto sine = weightSum > 0.0f ? sideways / weightSum : 0.0f;
            const auto corner = Physics::speedOfSound / (Dsp::twoPi * diaphragm * juce::jmax (1.0e-3f, sine));
            zone.targetLp = Dsp::onePoleCoefficient (juce::jlimit (1000.0f, 20000.0f, corner), sampleRate);

            totalGain += std::abs (conePolarity) * lowFrequencyGain / spec.sd;
        }

        if (rearMic)
        {
            // Behind an open-back cone, the speaker basket and magnet assembly soften upper-mid
            // and high-frequency radiation; front baffle edge diffraction does not apply here.
            tap.cutoutFilter.setShape (Dsp::Biquad::onePoleLowPass (3200.0f, sampleRate));

            for (auto& edge : tap.edges)
                edge.targetGain = 0.0f;

            continue;
        }

        // Baffle cutout rim diffraction for rear-mounted speakers: a circular wooden tunnel of
        // depth `cutoutDepth` softens upper-mid presence around c / (4 * (h + 0.06 a)), more so
        // off-axis where the cutout lip shadows the far rim of the cone. Front-mounted is flat.
        if (position.rearMounted && cutoutDepth > 1.0e-4f)
        {
            const auto ratio = cutoutDepth / juce::jmax (0.04f, radius);
            const auto cutoutHz = Dsp::clampFrequency (Physics::speedOfSound / (4.0f * (cutoutDepth + 0.06f * radius)), sampleRate);
            const auto offAxisScale = 1.0f + 0.35f * juce::jlimit (0.0f, 1.0f, inPlane / juce::jmax (0.04f, radius));
            tap.cutoutFilter.setShape (Dsp::Biquad::peak (cutoutHz, -14.0f * ratio * offAxisScale, 0.75f, sampleRate));
        }
        else
        {
            tap.cutoutFilter.setShape (Dsp::Biquad {});
        }

        // The baffle's edges (`EdgeTap`): left, right, bottom and top. Each is heard from the point
        // on it nearest the cone in 3D (accounting for the upper baffle's slant setback), after the
        // way there and the way on to the capsule, with its share of the cone's view of the baffle.
        //
        // Sound grazing along the baffle toward its edges is 90 degrees off the cone's axis. Above
        // breakup the outer rim decouples while the inner cone and cap still radiate sideways, so
        // the grazing corner follows the active inner radius (~0.4x piston radius, ~1.5-1.8 kHz on
        // a 12") rather than the full rigid piston or full wideband breakup. And because the cabinet
        // stands on the floor (`Diffraction.h`), the bottom edge meets a rigid floor boundary
        // (+0.25 in-phase reinforcement, damped by floor/casters) rather than dropping off into free
        // space (-0.5 inverted diffraction on left, right and top).
        tap.edgeTargetLp = Dsp::onePoleCoefficient (Dsp::clampFrequency (Physics::beamCornerHz (0.4f * radius, 0.0f), sampleRate), sampleRate);

        const auto halfW = 0.5f * layout.widthM, halfH = 0.5f * layout.heightM;
        const std::array<std::array<float, 4>, 4> edges {{
            {{ -halfW, cy, -halfW, -halfH }},   // left
            {{ halfW, cy, halfW, -halfH }},     // right
            {{ cx, -halfH, -halfW, -halfH }},   // bottom (floor-coupled)
            {{ cx, halfH, -halfW, halfH }}      // top
        }};
        const std::array<std::array<float, 2>, 4> otherCorner {{
            {{ -halfW, halfH }}, {{ halfW, halfH }}, {{ halfW, -halfH }}, {{ halfW, halfH }}
        }};

        // Tilting the cabinet back pivots on its rear bottom edge (`Rooms.h`), lifting the front
        // bottom edge off the floor by `depth * sin(tilt)` and decoupling it from the floor plane
        // toward a free-space diffraction edge (-0.5) by ~15 cm of lift.
        const auto frontLift = layout.depthM * std::sin (juce::degreesToRadians (current.cabTiltDegrees));
        const auto floorDecouple = juce::jlimit (0.0f, 1.0f, frontLift / 0.15f);
        const auto bottomCoeff = 0.25f * (1.0f - floorDecouple) - 0.5f * floorDecouple;

        for (size_t e = 0; e < 4; ++e)
        {
            auto& edge = tap.edges[e];
            const auto ex = edges[e][0], ey = edges[e][1];
            const auto ez = -Physics::slantSetbackM (layout, ey);
            const auto ax = edges[e][2] - cx, ay = edges[e][3] - cy;
            const auto bx = otherCorner[e][0] - cx, by = otherCorner[e][1] - cy;
            const auto view = std::abs (std::atan2 (ax * by - ay * bx, ax * bx + ay * by));

            const auto toEdge = std::sqrt ((ex - cx) * (ex - cx) + (ey - cy) * (ey - cy) + (ez - cz) * (ez - cz));
            const auto dx = offset.x - ex, dy = offset.y - ey, dz = depth - ez;
            const auto onward = juce::jmax (0.01f, std::sqrt (dx * dx + dy * dy + dz * dz));
            const auto cosIncidence = juce::jlimit (-1.0f, 1.0f, -(dx / onward) * axisX - (dz / onward) * axisZ - (dy / onward) * axisY);
            const auto pattern = (1.0f - polar) + polar * cosIncidence;
            const auto path = toEdge + onward;

            const auto edgeCoeff = (e == 2) ? bottomCoeff : -0.5f;
            edge.targetGain = edgeCoeff * (view / Dsp::twoPi) * pattern / juce::jmax (0.02f, path);
            edge.targetDelay = juce::jmax (3.0f, path * toSamples);
        }
    }

    // The preamp follows the microphone, the way an engineer's does: moving it changes
    // what it hears rather than how loud the take is. Every cone still arrives at its own
    // 1/r, so the *balance* the microphone hears is the physical one; this is only the
    // overall makeup, from the sum of what is arriving rather than from the nearest cone
    // -- a microphone pulled back off a 4x12 hears four cones instead of one.
    mic.levelCompensation = juce::jlimit (0.08f, 14.0f, 1.0f / juce::jmax (1.0e-4f, totalGain * makeupScale));

    // The ports, or with the back off the hole. Each is its own tube in the enclosure, radiating what
    // leaves its mouth, heard from there: a front port at its place on the baffle, set back by the
    // slant if it is on it; a back one, and the hole, round the box -- back out of the opening,
    // round the side and forward to the cloth, half a metre on a 4x12 -- with the capsule's back
    // towards it. What leaves the hole is the back of the cones, inverted against their front and
    // late: why an open cabinet is thinner in the bottom, and the difference is not a level change.
    // Not in the level compensation: the port is the bottom octave, and a preamp is not turned down
    // for a bass note.
    for (int i = 0; i < Physics::maxLayoutPorts; ++i)
    {
        auto& tap = mic.portTaps[(size_t) i];

        if (i >= activePorts)
        {
            tap.targetGain = 0.0f;
            continue;
        }

        const auto& port = layout.ports[(size_t) i];
        constexpr auto share = 1.0f;

        const auto portOnBack = current.openBack || port.rear;
        const auto onOppositeSide = (portOnBack != rearMic);

        if (onOppositeSide)
        {
            // Opening and capsule are on opposite sides of the box: sound detours around the
            // cabinet via `Physics::pathRoundBox` and is low-passed by the shadow.
            const auto halfD = 0.5f * layout.depthM, halfH = 0.5f * layout.heightM;
            const auto openingX = current.openBack ? 0.0f : port.x;
            const auto openingY = current.openBack ? 0.0f : port.y;
            const Physics::BoxPoint from { openingX, portOnBack ? (-halfD - 0.01f) : (halfD + 0.01f), halfH + openingY };
            const Physics::BoxPoint to { offset.x, rearMic ? (-halfD - depth) : (halfD + depth), halfH + offset.y };
            const auto path = Physics::pathRoundBox (from, to, { layout.widthM, layout.depthM, layout.heightM });

            const auto& edge = path.arrivesFrom;
            const auto ex = edge.x - offset.x;
            const auto ey = (edge.z - halfH) - offset.y;
            const auto ez = rearMic ? ((edge.y + halfD) + depth) : ((edge.y - halfD) - depth);
            const auto toEdge = juce::jmax (1.0e-3f, std::sqrt (ex * ex + ey * ey + ez * ez));
            const auto cosIncidence = juce::jlimit (-1.0f, 1.0f, (ex * axisX + ey * axisY + ez * axisZ) / toEdge);

            tap.targetGain = share / juce::jmax (0.05f, path.length) * ((1.0f - polar) + polar * cosIncidence);
            tap.targetDelay = juce::jmax (3.0f, path.length * toSamples);

            const auto radius = current.openBack
                              ? Physics::openBackHole (layout.widthM, layout.heightM, layout.openBack,
                                                       Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, current.material)].thicknessM).radiusM
                              : std::sqrt (port.areaM2() / juce::MathConstants<float>::pi);
            const auto corner = Physics::seriesCornerHz (Physics::beamCornerHz (radius, -1.0f), Physics::diffractionCornerHz (path.detour()));
            tap.targetLp = Dsp::onePoleCoefficient (Dsp::clampFrequency (corner, sampleRate), sampleRate);
            tap.filtered = true;
            continue;
        }

        tap.filtered = false;

        const auto openingX = current.openBack ? 0.0f : port.x;
        const auto openingY = current.openBack ? 0.0f : port.y;
        const auto dx = offset.x - openingX;
        const auto dy = offset.y - openingY;
        const auto dz = rearMic ? depth : (depth + Physics::slantSetbackM (layout, openingY));
        const auto distance = juce::jmax (0.01f, std::sqrt (dx * dx + dy * dy + dz * dz));
        const auto cosIncidence = juce::jlimit (-1.0f, 1.0f, -(dx / distance) * axisX
                                                              + (rearMic ? 1.0f : -1.0f) * (dz / distance) * axisZ
                                                              - (dy / distance) * axisY);

        // The mouth is a surface too: a capsule over it hears its whole opening, not a point.
        const auto area = current.openBack
                        ? (layout.widthM * layout.heightM * juce::jlimit (0.1f, 0.85f, layout.openBack))
                        : port.areaM2();
        const auto mouth = 0.4f * std::sqrt (area);
        tap.targetGain = share / std::sqrt (distance * distance + mouth * mouth) * ((1.0f - polar) + polar * cosIncidence);
        tap.targetDelay = juce::jmax (3.0f, distance / Physics::speedOfSound * (float) sampleRate);
    }
}

//==============================================================================
float PhysicalCabinet::readCones (CloseMic& mic, const Dsp::Ramps& ramps) noexcept
{
    auto sum = 0.0f;

    for (int d = 0; d < activeCones; ++d)
    {
        auto& tap = mic.taps[(size_t) d];
        const auto& motor = motors[(size_t) tap.motor];

        auto cone = 0.0f;

        for (int z = 0; z < Motor::Zones::count; ++z)
        {
            auto& zone = tap.zones[(size_t) z];
            auto heard = 0.0f;

            for (size_t k = 0; k < (size_t) ZoneTap::points; ++k)
            {
                zone.delaySamples[k] += ramps.delay * (zone.targetDelay[k] - zone.delaySamples[k]);
                zone.weight[k] += ramps.gain * (zone.targetWeight[k] - zone.weight[k]);
                zone.nearWeight[k] += ramps.gain * (zone.targetNearWeight[k] - zone.nearWeight[k]);
                zone.oddWeight[k] += ramps.gain * (zone.targetOddWeight[k] - zone.oddWeight[k]);
                zone.oddNearWeight[k] += ramps.gain * (zone.targetOddNearWeight[k] - zone.oddNearWeight[k]);

                const auto read = motor.readZone (z, zone.delaySamples[k]);
                heard += (zone.patchwise ? read.velocity - (1.0f - Motor::Zones::coherentShare) * read.high : read.velocity) * zone.weight[k] + read.displacement * zone.nearWeight[k]
                       + read.oddVelocity * zone.oddWeight[k] + read.oddDisplacement * zone.oddNearWeight[k];
            }

            // Above breakup, patch by patch: one read, at the distance the zone's power comes from.
            zone.highGain += ramps.gain * (zone.targetHighGain - zone.highGain);
            zone.highDelay += ramps.delay * (zone.targetHighDelay - zone.highDelay);
            heard += motor.readZone (z, zone.highDelay).highPressure * zone.highGain;

            zone.lpCoefficient += ramps.gain * (zone.targetLp - zone.lpCoefficient);
            zone.lpState += zone.lpCoefficient * (heard - zone.lpState);
            cone += zone.lpState;
        }

        cone = tap.cutoutFilter.process (cone);
        sum += tap.individual[2].process (tap.individual[1].process (tap.individual[0].process (cone))) * tap.sensitivity;

        auto edgeSum = 0.0f;

        for (auto& edge : tap.edges)
        {
            edge.delaySamples += ramps.delay * (edge.targetDelay - edge.delaySamples);
            edge.gain += ramps.gain * (edge.targetGain - edge.gain);
            edgeSum += motor.readRear (edge.delaySamples) * edge.gain;
        }

        tap.edgeLpCoefficient += ramps.gain * (tap.edgeTargetLp - tap.edgeLpCoefficient);
        tap.edgeLpState += tap.edgeLpCoefficient * (edgeSum - tap.edgeLpState);
        sum += tap.edgeLpState;
    }

    return sum;
}

float PhysicalCabinet::readPorts (CloseMic& mic, const Dsp::Ramps& ramps) noexcept
{
    auto sum = 0.0f;
    const auto newest = (portWrite - 1) & portMask;

    for (int i = 0; i < activePorts; ++i)
    {
        auto& tap = mic.portTaps[(size_t) i];

        tap.delaySamples += ramps.delay * (tap.targetDelay - tap.delaySamples);
        tap.gain += ramps.gain * (tap.targetGain - tap.gain);

        auto heard = Dsp::readLinear (portRings[(size_t) i].data(), newest, portMask, juce::jmax (3.0f, tap.delaySamples));

        if (tap.filtered)
        {
            tap.lpCoefficient += ramps.gain * (tap.targetLp - tap.lpCoefficient);
            tap.lpState += tap.lpCoefficient * (heard - tap.lpState);
            heard = tap.lpState;
        }

        sum += heard * tap.gain;
    }

    return sum;
}

float PhysicalCabinet::capture (CloseMic& mic, float bafflePressure, float sidePressure, const Dsp::Ramps& ramps) noexcept
{
    auto microphone = readCones (mic, ramps);

    // A sealed box has no ports, and its sum is left exactly as it was. An open one has its hole here.
    if (activePorts > 0)
        microphone += readPorts (mic, ramps);

    microphone = mic.walls.addTo (microphone, bafflePressure, sidePressure, ramps.delay, ramps.gain);

    microphone = mic.echo.process (microphone, ramps.gain);

    return mic.capsule.process (microphone, ramps.drive);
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

    const auto ramps = Dsp::Ramps::forRate (sampleRate);
    auto peak = 0.0f;

    auto& primary = closeMics[0];

    for (int n = 0; n < numSamples; ++n)
    {
        // A model change fades to silence, swaps, and comes back.
        advanceFade (ramps.fadeStep);

        // Every control interval the model walks a little way towards what the knobs are
        // asking for and rebuilds what moved. Nothing a control feeds is ever stepped.
        if (++settleCounter >= settleInterval)
        {
            settleCounter = 0;
            settle();
        }

        driveGain += ramps.drive * (driveGainTarget - driveGain);
        roomSend += ramps.drive * (roomSendTarget - roomSend);

        //----------------------------------------------------------------------
        // The power amp, a capacitor stopping DC, and the coil. A NaN or an infinity from
        // upstream is refused at the door: everything after this point is a feedback
        // loop, and one non-finite sample let in would be every sample out from then on.
        const auto sample = std::isfinite (input[n]) ? input[n] : 0.0f;
        const auto voltage = inputHighPass.process (sample * driveGain);

        // Each size present is integrated once; its cones are read out of its ring. Each pushes
        // against the air inside the box as it is at its cones, and the air then moves on with what
        // every one of them put into it -- the box shared, its standing waves included.
        std::array<float, Physics::numSizes> flow {};

        // What the cabinet radiates into the room, summed over its sizes in proportion to the
        // cones of each: the room hears the cabinet, and not any one close microphone's
        // version of it.
        auto radiated = 0.0f;

        for (int s = 0; s < Physics::numSizes; ++s)
        {
            auto& motor = motors[(size_t) s];

            if (motor.cones() == 0)
                continue;

            motor.step (voltage, enclosure.pressureOn (s), peak);
            flow[(size_t) s] = motor.volumeVelocity();
            radiated += motor.radiatedPressure() * ((float) motor.cones() / (float) totalCones);
        }

        enclosure.step (flow);
        const auto bafflePressure = enclosure.bafflePressure();
        const auto sidePressure = enclosure.sidePressure();

        // The ports' air, each into its ring. The room hears a front port with the cones, from the
        // front; a back one and an open back's hole from the back, a source of its own that the room
        // places behind the box, so the back of the cones meets their front as late as the way round
        // the box makes it from wherever the room is listening (`Room`).
        auto radiatedBack = 0.0f;

        if (activePorts > 0)
        {
            auto ports = 0.0f;

            for (int p = 0; p < activePorts; ++p)
            {
                const auto out = enclosure.portRadiation (p);
                portRings[(size_t) p][(size_t) portWrite] = out;

                if (current.openBack || layout.ports[(size_t) p].rear)
                    radiatedBack += out;
                else
                    ports += out;
            }

            portWrite = (portWrite + 1) & portMask;
            radiated += ports / (float) totalCones;
            radiatedBack /= (float) totalCones;
        }

        //----------------------------------------------------------------------
        // The primary microphone. Its level is followed whether or not it is on: the room's share
        // is divided by it below, so a primary that stopped following would make the room jump when
        // it was switched off. Its capsule, cones and walls only run while it is on, and are landed
        // on their targets when it comes back on, as the others are.
        primary.levelSmooth += ramps.level * (primary.levelCompensation - primary.levelSmooth);
        primary.gain += ramps.gain * (primary.gainTarget - primary.gain);
        primary.panLeft += ramps.gain * (primary.panLeftTarget - primary.panLeft);
        primary.panRight += ramps.gain * (primary.panRightTarget - primary.panRight);

        if (primary.gainTarget == 0.0f && std::abs (primary.gain) < 1.0e-6f)
            primary.gain = 0.0f;

        auto microphone = 0.0f;

        if (primary.gainTarget == 0.0f && primary.gain == 0.0f)
        {
            primary.active = false;
        }
        else
        {
            if (! primary.active)
            {
                primary.reset();
                primary.landOnTargets();
                primary.active = true;
            }

            microphone = capture (primary, bafflePressure, sidePressure, ramps);
        }

        // Smoothstep rather than a straight line: a linear fade starts and stops with a
        // corner in its slope, and a corner in a gain is a small click on its own.
        const auto fadeCurve = fadeGain * fadeGain * (3.0f - 2.0f * fadeGain);

        // The room is fed the *faded* radiation. A model change swaps the model while the
        // output is silent, and a room fed the unfaded cabinet would store that step in its
        // delay lines and play it back at full gain a loop length later.
        // The room hears the cabinet from far off, where the baffle's edges take half of the bottom
        // away: the baffle step, (s + w/2) / (s + w), on what it is fed.
        baffleStepState += baffleStepCoefficient * (radiated - baffleStepState);
        const auto heardFarOff = radiated - 0.5f * baffleStepState;
        rearStepState += baffleStepCoefficient * (radiatedBack - rearStepState);
        const auto backFarOff = radiatedBack - 0.5f * rearStepState;

        const auto late = room.process (heardFarOff * fadeCurve, backFarOff * fadeCurve, ramps);

        // The drive is the speaker's, not a volume: the output is divided by the same gain the coil
        // was fed with, so a quiet note comes out at the level it would at no drive and only what
        // the speaker does with the extra current -- the coil heating, the cone running out of
        // travel and flex -- is heard. Exactly one at nought, so the sum is the one it was.
        const auto makeup = Physics::voltsAtFullScale / juce::jmax (1.0e-6f, driveGain);
        const auto gain = outputScale * primary.levelSmooth * (fadeCurve * makeup);

        // The primary's level and polarity, applied to its own capsule. At the default
        // they are exactly one, and the sum below is the sum it always was.
        const auto direct = microphone * primary.gain;

        // The room's share is divided by the primary's level compensation here, and `gain`
        // multiplies that same compensation back in, so the room never carries the primary's
        // level at all. Moving the close microphone, or changing its model, moves the close
        // sound and leaves the room where it was.
        const auto roomShare = roomSend * (Room::levelCalibration / primary.levelSmooth);

        // The direct sound and every distinct reflection are where they are, in both channels.
        // Mono is one room microphone in both channels; a pair is the first in the left and the
        // second in the right. The diffuse tail, which in a real room arrives from everywhere at
        // once, is in the room's output already.
        left[n] = (direct * primary.panLeft + roomShare * (late.earlyLeft + late.lateLeft)) * gain;
        right[n] = (direct * primary.panRight + roomShare * (late.earlyRight + late.lateRight)) * gain;

        //----------------------------------------------------------------------
        // The other close microphones, each added beside the primary. One that is off, and
        // whose gain has ramped to nothing, costs nothing: it is not run at all until it is
        // switched on again, and then it starts from its targets rather than from the state
        // it was left in.
        for (int i = 1; i < CabinetSettings::maxMics; ++i)
        {
            auto& mic = closeMics[(size_t) i];

            mic.gain += ramps.gain * (mic.gainTarget - mic.gain);
            mic.panLeft += ramps.gain * (mic.panLeftTarget - mic.panLeft);
            mic.panRight += ramps.gain * (mic.panRightTarget - mic.panRight);

            if (mic.gainTarget == 0.0f && std::abs (mic.gain) < 1.0e-6f)
                mic.gain = 0.0f;

            if (mic.gainTarget == 0.0f && mic.gain == 0.0f)
            {
                mic.active = false;
                continue;
            }

            if (! mic.active)
            {
                mic.reset();
                mic.snap();
                mic.panLeft = mic.panLeftTarget;
                mic.panRight = mic.panRightTarget;
                mic.active = true;
            }

            mic.levelSmooth += ramps.level * (mic.levelCompensation - mic.levelSmooth);

            const auto signal = capture (mic, bafflePressure, sidePressure, ramps);
            const auto term = signal * mic.gain * (outputScale * mic.levelSmooth * (fadeCurve * makeup));

            left[n] += term * mic.panLeft;
            right[n] += term * mic.panRight;
        }
    }

    // The meter's peak falls away over a time of its own rather than a share a block, so it reads
    // the same at any buffer size the host chooses.
    const auto previous = excursion.load (std::memory_order_relaxed);
    const auto fall = std::exp (-(float) numSamples / (excursionFallSeconds * (float) sampleRate));
    excursion.store (juce::jmax (peak, previous * fall), std::memory_order_relaxed);
}

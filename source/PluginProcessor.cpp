#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "plugin/LayoutState.h"
#include "physics/Physics.h"

namespace
{
    /** Where the room microphone stood before the room microphones could be placed: out from
        the cabinet along its front, at the distance the room control sets, and across the
        cabinet's axis by the close microphone's offset on the baffle, held inside the walls.
        The old on-axis placement, kept only so a session saved then opens where it sounded:
        it is not the model any more, and nothing else calls it.

        Returns the fractions of the usable floor that put the microphone there. */
    Physics::RoomPoint legacyRoomMicFractions (const Physics::RoomSpec& room, float closeOffsetAcrossM, float size) noexcept
    {
        const auto distance = 1.2f + 1.3f * juce::jlimit (0.0f, 1.0f, size);
        const auto yaw = juce::degreesToRadians (room.yawDegrees);
        const auto frontX = std::sin (yaw), frontY = std::cos (yaw);
        const auto rightX = std::cos (yaw), rightY = -std::sin (yaw);

        const auto x = juce::jlimit (Physics::roomMicMarginM, room.width - Physics::roomMicMarginM,
                                     room.positionX + closeOffsetAcrossM * rightX + distance * frontX);
        const auto y = juce::jlimit (Physics::roomMicMarginM, room.depth - Physics::roomMicMarginM,
                                     room.positionY + closeOffsetAcrossM * rightY + distance * frontY);

        return Physics::roomMicFractions (room, x, y);
    }
}

//==============================================================================
PluginProcessor::PluginProcessor()
    : AudioProcessor ([]
                      {
                          // The mix on the main pair, and every microphone on a mono output of its
                          // own after it -- off until a host that can route them turns them on.
                          auto buses = BusesProperties()
                                           .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true);

                          for (const auto* name : stemBusNames)
                              buses = buses.withOutput (name, juce::AudioChannelSet::mono(), false);

                          return buses;
                      }()),
      apvts (*this, nullptr, "PARAMETERS", Parameters::createLayout()),
      controls (apvts)
{
    // Until somebody builds one, the builder holds the cabinet the plugin opens on.
    builtCabinet.publish (Physics::layoutFor (ParamID::defaultCabinet));

    startTimer (pollIntervalMs);
}

PluginProcessor::~PluginProcessor()
{
    stopTimer();
}

PhysicalCabinet::Settings PluginProcessor::getPhysicsSettings() const noexcept
{
    auto settings = controls.read();
    settings.layout = getCustomLayout();
    return runningSettings (settings);
}

PhysicalCabinet::Settings PluginProcessor::runningSettings (PhysicalCabinet::Settings settings) const noexcept
{
    // A mono output is one channel: the left, which is room microphone A. A pair would put B
    // where nobody hears it, so the room is held to one microphone while the output is mono.
    if (isMonoOutput())
        settings.roomMicMode = 0;

    return settings;
}

//==============================================================================
void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store (sampleRate);

    const auto numChannels = juce::jmax (1, getMainBusNumOutputChannels());
    monoOutput.store (getMainBusNumOutputChannels() == 1);

    stemTrim.reset (sampleRate, 0.05);
    stemTrim.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (controls.outputGainDb()));
    stemOn.reset (sampleRate, 0.03);
    stemOn.setCurrentAndTargetValue (controls.bypassed() ? 0.0f : 1.0f);

    const juce::dsp::ProcessSpec spec { sampleRate,
                                        static_cast<juce::uint32> (samplesPerBlock),
                                        static_cast<juce::uint32> (numChannels) };

    outputGain.prepare (spec);
    outputGain.setRampDurationSeconds (0.05);

    // Set before the reset, not after: reset() snaps the smoother to its current
    // target and Gain's target starts at zero, so the other order is a 50 ms fade-in
    // on every transport start.
    outputGain.setGainDecibels (controls.outputGainDb());
    outputGain.reset();

    modelInput.setSize (1, samplesPerBlock, false, true, true);
    modelOutput.setSize (2, samplesPerBlock, false, true, true);
    bypass.prepare (sampleRate, samplesPerBlock, numChannels, controls.bypassed());

    // And the model is built before it is ever asked to run, so its readouts are real
    // numbers the first time the page is looked at rather than after the first note.
    physics.prepare (sampleRate);
    builtCabinet.syncAudioCopy();
    physics.setSettings (getPhysicsSettings());
}

void PluginProcessor::releaseResources()
{
    physics.reset();
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainIn = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    // The microphones' own outputs: each mono, or off.
    for (int bus = 1; bus < layouts.outputBuses.size(); ++bus)
    {
        const auto set = layouts.getChannelSet (false, bus);

        if (! set.isDisabled() && set != juce::AudioChannelSet::mono())
            return false;
    }

    // Refusing a mismatched pair rather than trying to fan out or fold down: a host
    // that wants mono-to-stereo can be told no, and every plugin that says yes to it
    // has to answer what "the other channel" contains.
    return mainIn == mainOut;
}

//==============================================================================
void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();
    const auto numChannels = juce::jmin (buffer.getNumChannels(), bypass.numChannels());

    // An output channel with no input behind it holds whatever the host last left there.
    for (auto i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, numSamples);

    const auto bypassed = controls.bypassed();

    // A block longer than the one prepared for is a host breaking its own promise.
    // Nothing here grows to meet it: the model has no dry signal to fall back on, so the
    // honest answer is silence rather than the input passed off as the model.
    if (numChannels <= 0 || numSamples > modelInput.getNumSamples())
    {
        if (! bypassed)
            buffer.clear();

        return;
    }

    const auto blending = bypass.begin (buffer, numChannels, numSamples, bypassed);

    // Run whatever the bypass says. A model not fed while bypassed keeps the room it had
    // when bypass was pressed, and on the way back in plays it over what is playing now.
    runModel (buffer, numChannels, numSamples);

    if (blending)
        bypass.finish (buffer, numChannels, numSamples);
}

void PluginProcessor::runModel (juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) noexcept
{
    // One speaker is driven by one signal, so the two channels are summed. A stereo
    // input to a single microphone in front of a single cone is one sound, and it is
    // what an amp with a mono input would have done.
    auto* mono = modelInput.getWritePointer (0);
    juce::FloatVectorOperations::copy (mono, buffer.getReadPointer (0), numSamples);

    if (numChannels > 1)
    {
        juce::FloatVectorOperations::add (mono, buffer.getReadPointer (1), numSamples);
        juce::FloatVectorOperations::multiply (mono, 0.5f, numSamples);
    }

    auto settings = controls.read();
    settings.layout = builtCabinet.pull();
    physics.setSettings (runningSettings (settings));

    // Each microphone's own output, where the host has turned it on: written by the model
    // straight into the host's channel for it.
    PhysicalCabinet::Stems stems {};
    auto anyStem = false;

    for (int stem = 0; stem < PhysicalCabinet::numStems; ++stem)
    {
        const auto bus = stem + 1;

        if (bus < getBusCount (false))
            if (auto* output = getBus (false, bus); output != nullptr && output->isEnabled() && output->getNumberOfChannels() > 0)
            {
                stems[(size_t) stem] = buffer.getWritePointer (getChannelIndexInProcessBlockBuffer (false, bus, 0));
                anyStem = true;
            }
    }

    physics.process (mono, modelOutput.getWritePointer (0), modelOutput.getWritePointer (1), numSamples,
                     anyStem ? &stems : nullptr);

    // Mono out takes the left: the close microphones and room microphone A.
    for (int channel = 0; channel < numChannels; ++channel)
        buffer.copyFrom (channel, 0, modelOutput, channel, 0, numSamples);

    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);
    outputGain.setGainDecibels (controls.outputGainDb());
    outputGain.process (juce::dsp::ProcessContextReplacing<float> (block));

    // The trim on the microphones' own outputs too, and the bypass as a fade to silence: each is
    // part of the mix, and is taken away with it.
    stemTrim.setTargetValue (juce::Decibels::decibelsToGain (controls.outputGainDb()));
    stemOn.setTargetValue (controls.bypassed() ? 0.0f : 1.0f);

    const auto startGain = stemTrim.getCurrentValue() * stemOn.getCurrentValue();
    stemTrim.skip (numSamples);
    stemOn.skip (numSamples);
    const auto endGain = stemTrim.getCurrentValue() * stemOn.getCurrentValue();

    for (auto* output : stems)
        if (output != nullptr)
        {
            auto gain = startGain;
            const auto step = (endGain - startGain) / (float) numSamples;

            for (int i = 0; i < numSamples; ++i, gain += step)
                output[i] *= gain;
        }
}

//==============================================================================
void PluginProcessor::timerCallback()
{
    followCabinetChange();
}

void PluginProcessor::followCabinetChange()
{
    // A different cabinet is a different baffle, and a microphone left where the last
    // one's cone was is now in the middle of a gap. Moving it onto the new first cone is
    // what somebody choosing a cabinet means -- and only a change of cabinet does it, so
    // a session being restored keeps the position it was saved with.
    const auto custom = controls.customSelected();
    const auto cabinet = custom ? customSelection : controls.presetCabinet();

    if (cabinetRestored.exchange (false))
        lastCabinetSeen = -1;

    if (lastCabinetSeen < 0)
    {
        lastCabinetSeen = cabinet;
        return;
    }

    if (cabinet == lastCabinetSeen)
        return;

    lastCabinetSeen = cabinet;

    const auto layout = custom ? getCustomLayout() : Physics::layoutFor (cabinet);

    // Every microphone, on or off: a microphone switched on later should stand where the
    // cabinet put it, not where the last one left it.
    if (layout.count > 0)
    {
        for (int slot = 0; slot < CabinetSettings::maxMics; ++slot)
        {
            const auto& cone = layout.drivers[(size_t) (slot % layout.count)];
            moveMicrophoneTo (slot, cone.x, cone.y);
        }
    }
}

void PluginProcessor::moveMicrophoneTo (int slot, float xMetres, float yMetres)
{
    const auto& ids = ParamID::mic[(size_t) slot];
    setParameterAsGesture (apvts, ids.offsetX, xMetres * 100.0f);
    setParameterAsGesture (apvts, ids.offsetY, yMetres * 100.0f);
}

//==============================================================================
void PluginProcessor::setCustomLayout (const Physics::CabinetLayout& requested)
{
    const auto previous = getCustomLayout();
    const auto layout = Physics::constrain (requested);

    if (layout == previous)
        return;

    // Into the session when the host asks for it (getStateInformation), not into the
    // live tree here: a host may be copying that tree on another thread right now.
    builtCabinet.publish (layout);

    // A microphone over a cone that has moved goes with it, each one that is on on its
    // own. Only while the built cabinet is the one being heard: moving a speaker in a box
    // nobody is listening to is no reason to move the microphones on the one they are.
    if (! controls.customSelected())
        return;

    for (int slot = 0; slot < CabinetSettings::maxMics; ++slot)
    {
        if (! controls.micEnabled (slot))
            continue;

        const auto micX = controls.micXMetres (slot);
        const auto micY = controls.micYMetres (slot);

        for (int i = 0; i < juce::jmin (previous.count, layout.count); ++i)
        {
            const auto& before = previous.drivers[(size_t) i];
            const auto& after = layout.drivers[(size_t) i];

            const auto wasOverThisCone = std::abs (micX - before.x) < 0.01f && std::abs (micY - before.y) < 0.01f;
            const auto coneMoved = ! juce::exactlyEqual (before.x, after.x) || ! juce::exactlyEqual (before.y, after.y);

            if (wasOverThisCone && coneMoved)
            {
                moveMicrophoneTo (slot, micX + after.x - before.x, micY + after.y - before.y);
                break;
            }
        }
    }
}

void PluginProcessor::startCustomFromPreset()
{
    setCustomLayout (Physics::layoutFor (controls.presetCabinet()));
    setParameterAsGesture (apvts, ParamID::physCustom, 1.0f);
    followCabinetChange();
}

void PluginProcessor::applyPlacementPreset (int index)
{
    const auto chosen = juce::jlimit (0, Physics::numPlacements - 1, index);
    const auto& preset = Physics::placementPresets[(size_t) chosen];

    setParameterAsGesture (apvts, ParamID::physRoomPlacement, (float) chosen);
    setParameterAsGesture (apvts, ParamID::physCabX, preset.x);
    setParameterAsGesture (apvts, ParamID::physCabY, preset.y);
    setParameterAsGesture (apvts, ParamID::physCabAngle, preset.angleDegrees);
}

void PluginProcessor::applyCabinetPreset (int index)
{
    const auto chosen = juce::jlimit (0, Physics::numCabinets - 1, index);
    const auto& spec = Physics::cabinets[(size_t) chosen];
    const auto size = Physics::sizeOf (*spec.driver);

    setParameterAsGesture (apvts, ParamID::physCabinet, (float) chosen);
    setParameterAsGesture (apvts, ParamID::physCustom, 0.0f);

    if (size == Physics::size12)
        setParameterAsGesture (apvts, ParamID::physSpeaker, (float) Physics::modelIndexOf (*spec.driver));
    else if (size == Physics::size10)
        setParameterAsGesture (apvts, ParamID::physSpeaker10, (float) Physics::modelIndexOf (*spec.driver));

    setParameterAsGesture (apvts, ParamID::physMaterial, (float) spec.material);
    setParameterAsGesture (apvts, ParamID::physBack, spec.backOff ? 1.0f : 0.0f);
    followCabinetChange();
}

juce::Result PluginProcessor::exportImpulseResponse (const juce::File& file, const IrExport::Options& options) const
{
    const auto settings = getPhysicsSettings();
    const auto ir = IrExport::render (settings, controls.outputGainDb(), options, currentSampleRate.load());
    return IrExport::writeWav (file, ir, exportRate (options));
}

//==============================================================================
juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor (*this);
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    if (! state.isValid())
        return;

    LayoutState::write (state, getCustomLayout());

    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);

    // Hosts have been known to hand a plugin somebody else's state, and replaceState
    // on a foreign tree throws away every parameter.
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    const auto incoming = juce::ValueTree::fromXml (*xml);
    const auto hasCabinetPlace = incoming.getChildWithProperty ("id", ParamID::physCabX).isValid();
    const auto hasRoomMicPlace = incoming.getChildWithProperty ("id", ParamID::physRoomMicX).isValid();
    const auto hasMicOneSwitch = incoming.getChildWithProperty ("id", ParamID::physMicOn1).isValid();
    const auto hasTenInchModel = incoming.getChildWithProperty ("id", ParamID::physSpeaker10).isValid();

    apvts.replaceState (incoming);

    // A session saved before the cabinets were the real ones (and the ten had a choice) stored an
    // index into the old table of nine; it is brought to the nearest cabinet in this one.
    if (! hasTenInchModel)
    {
        const auto old = juce::roundToInt (apvts.getRawParameterValue (ParamID::physCabinet)->load());
        setParameterAsGesture (apvts, ParamID::physCabinet, (float) Physics::legacyCabinetIndex (old));

        // And its twelve: the same index, but for the speaker taken out since.
        const auto speaker = juce::roundToInt (apvts.getRawParameterValue (ParamID::physSpeaker)->load());
        setParameterAsGesture (apvts, ParamID::physSpeaker, (float) Physics::legacySpeakerIndex (speaker));
    }

    // A session saved before the cabinet could be placed anywhere carries only the
    // placement chooser. The cabinet takes the place that chooser named, so the session
    // sounds as it did. Read after the replace, so it is the value the session restored.
    if (! hasCabinetPlace)
    {
        const auto chosen = juce::roundToInt (apvts.getRawParameterValue (ParamID::physRoomPlacement)->load());
        const auto& preset = Physics::placementPresets[(size_t) juce::jlimit (0, Physics::numPlacements - 1, chosen)];

        setParameterAsGesture (apvts, ParamID::physCabX, preset.x);
        setParameterAsGesture (apvts, ParamID::physCabY, preset.y);
        setParameterAsGesture (apvts, ParamID::physCabAngle, preset.angleDegrees);
    }

    // A session saved before microphone 1 had a switch was always on. replaceState leaves a
    // parameter the session does not carry where it was, so it is put back on here, whatever
    // this instance had switched off before the session was loaded.
    if (! hasMicOneSwitch)
        setParameterAsGesture (apvts, ParamID::physMicOn1, 1.0f);

    // A session saved before the builder existed: the builder starts on its preset.
    builtCabinet.publish (LayoutState::read (apvts.state)
                              .value_or (Physics::layoutFor (controls.presetCabinet())));

    // A session saved before the room microphones could be placed: the room microphone stood
    // on the cabinet's axis, and it is brought to exactly that place, as a Mono cardioid with the
    // second microphone at its default. Read after the cabinet is restored, because the place
    // depends on it.
    if (! hasRoomMicPlace)
    {
        const auto settings = getPhysicsSettings();
        const auto room = settings.placedRoom();
        const auto micOffsetAcross = settings.microphoneOffset (0).x;
        const auto fractions = legacyRoomMicFractions (room, micOffsetAcross, settings.roomSize);

        setParameterAsGesture (apvts, ParamID::physRoomMicMode, (float) Physics::defaultRoomMicMode);
        setParameterAsGesture (apvts, ParamID::physRoomMicPattern, (float) Physics::defaultRoomMicPattern);
        setParameterAsGesture (apvts, ParamID::physRoomMicX, fractions.x);
        setParameterAsGesture (apvts, ParamID::physRoomMicY, fractions.y);
        setParameterAsGesture (apvts, ParamID::physRoomMic2X, Physics::defaultRoomMics[1].x);
        setParameterAsGesture (apvts, ParamID::physRoomMic2Y, Physics::defaultRoomMics[1].y);
    }

    cabinetRestored.store (true);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}

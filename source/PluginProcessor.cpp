#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "plugin/LayoutState.h"
#include "physics/Physics.h"

//==============================================================================
PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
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
    // A mono output or Dual Mono mode cannot carry stereo room mics or mic panning: hold
    // the room to one microphone and centre every close mic while preserving the saved parameters.
    if (isStereoControlsLocked())
    {
        settings.roomMicMode = 0;

        for (auto& mic : settings.mics)
            mic.pan = 0.0f;
    }

    return settings;
}

//==============================================================================
void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store (sampleRate);

    const auto numChannels = juce::jmax (1, getMainBusNumOutputChannels());
    monoOutput.store (getMainBusNumOutputChannels() == 1);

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

    // Both engines are built before they are ever asked to run, so switching into Dual Mono
    // allocates nothing and readouts are real numbers before the first note.
    physics.prepare (sampleRate);
    physicsRight.prepare (sampleRate);
    builtCabinet.syncAudioCopy();
    const auto initial = getPhysicsSettings();
    physics.setSettings (initial);
    physicsRight.setSettings (initial);
    wasDualMono = isDualMono();
}

void PluginProcessor::releaseResources()
{
    physics.reset();
    physicsRight.reset();
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mainIn = layouts.getMainInputChannelSet();
    const auto mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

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
    if (numChannels <= 0 || numSamples <= 0 || numSamples > modelInput.getNumSamples())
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
    auto settings = controls.read();
    settings.layout = builtCabinet.pull();
    const auto activeSettings = runningSettings (settings);

    const auto dual = numChannels > 1 && controls.dualMono();

    if (dual)
    {
        if (! wasDualMono)
            physicsRight.reset();

        wasDualMono = true;

        physics.setSettings (activeSettings);
        physicsRight.setSettings (activeSettings);

        // Dual Mono: each input channel gets its own identical mono cabinet + mono room chain.
        auto* scratch = modelInput.getWritePointer (0);
        physics.process (buffer.getReadPointer (0), modelOutput.getWritePointer (0), scratch, numSamples);
        physicsRight.process (buffer.getReadPointer (1), modelOutput.getWritePointer (1), scratch, numSamples);

        buffer.copyFrom (0, 0, modelOutput, 0, 0, numSamples);
        buffer.copyFrom (1, 0, modelOutput, 1, 0, numSamples);
    }
    else
    {
        wasDualMono = false;

        // Stereo (or mono bus): sum stereo input (L + R) / 2 into one speaker chain, then output
        // stereo with mic panning and optional stereo room pair (or mono on a mono bus).
        auto* mono = modelInput.getWritePointer (0);
        juce::FloatVectorOperations::copy (mono, buffer.getReadPointer (0), numSamples);

        if (numChannels > 1)
        {
            juce::FloatVectorOperations::add (mono, buffer.getReadPointer (1), numSamples);
            juce::FloatVectorOperations::multiply (mono, 0.5f, numSamples);
        }

        physics.setSettings (activeSettings);
        physics.process (mono, modelOutput.getWritePointer (0), modelOutput.getWritePointer (1), numSamples);

        for (int channel = 0; channel < numChannels; ++channel)
            buffer.copyFrom (channel, 0, modelOutput, channel, 0, numSamples);
    }

    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);
    outputGain.setGainDecibels (controls.outputGainDb());
    outputGain.process (juce::dsp::ProcessContextReplacing<float> (block));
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

    setParameterAsGesture (apvts, ParamID::physCabX, preset.x);
    setParameterAsGesture (apvts, ParamID::physCabY, preset.y);
    setParameterAsGesture (apvts, ParamID::physCabAngle, preset.angleDegrees);
}

void PluginProcessor::applyAmplifierPreset (int index)
{
    const auto& shape = Physics::amplifiers[(size_t) juce::jlimit (0, Physics::numAmplifiers - 1, index)].shape;

    setParameterAsGesture (apvts, ParamID::physAmpImpedance, shape.impedance);
    setParameterAsGesture (apvts, ParamID::physAmpResonance, shape.resonance);
    setParameterAsGesture (apvts, ParamID::physAmpPresence, shape.presence);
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
    const auto ir = IrExport::render (settings, options);
    return IrExport::writeWav (file, ir);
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

    apvts.replaceState (juce::ValueTree::fromXml (*xml));

    // The built cabinet the session holds; a state with none in it -- a host's fresh one -- opens
    // the builder on its preset.
    builtCabinet.publish (LayoutState::read (apvts.state)
                              .value_or (Physics::layoutFor (controls.presetCabinet())));

    cabinetRestored.store (true);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}

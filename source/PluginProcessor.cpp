#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", Parameters::createLayout())
{
    bypassParameter = apvts.getRawParameterValue (ParamID::bypass);
    outputGainParameter = apvts.getRawParameterValue (ParamID::outputGain);

    cabinetParameter = apvts.getRawParameterValue (ParamID::physCabinet);
    customParameter = apvts.getRawParameterValue (ParamID::physCustom);
    micParameter = apvts.getRawParameterValue (ParamID::physMic);
    speakerParameter = apvts.getRawParameterValue (ParamID::physSpeaker);
    backParameter = apvts.getRawParameterValue (ParamID::physBack);
    materialParameter = apvts.getRawParameterValue (ParamID::physMaterial);
    distanceParameter = apvts.getRawParameterValue (ParamID::physDistance);
    offsetXParameter = apvts.getRawParameterValue (ParamID::physOffsetX);
    offsetYParameter = apvts.getRawParameterValue (ParamID::physOffsetY);
    angleParameter = apvts.getRawParameterValue (ParamID::physAngle);
    driveParameter = apvts.getRawParameterValue (ParamID::physDrive);
    roomMixParameter = apvts.getRawParameterValue (ParamID::physRoomMix);
    roomSizeParameter = apvts.getRawParameterValue (ParamID::physRoomSize);
    roomDampingParameter = apvts.getRawParameterValue (ParamID::physRoomDamping);
    placementParameter = apvts.getRawParameterValue (ParamID::physRoomPlacement);

    // Until somebody builds one, the builder holds the cabinet the plugin opens on.
    publishLayout (Physics::layoutFor (ParamID::defaultCabinet));

    startTimer (pollIntervalMs);
}

PluginProcessor::~PluginProcessor()
{
    stopTimer();
}

//==============================================================================
PhysicalCabinet::Settings PluginProcessor::getPhysicsSettings() const noexcept
{
    auto settings = readControls();
    settings.layout = getCustomLayout();
    return settings;
}

PhysicalCabinet::Settings PluginProcessor::readControls() const noexcept
{
    PhysicalCabinet::Settings settings;
    settings.customLayout = customParameter->load() > 0.5f;

    settings.cabinet = (int) cabinetParameter->load();
    settings.mic = (int) micParameter->load();
    settings.speaker = (int) speakerParameter->load();
    settings.material = (int) materialParameter->load();
    settings.openBack = backParameter->load() > 0.5f;

    settings.distanceCm = distanceParameter->load();
    settings.offsetXCm = offsetXParameter->load();
    settings.offsetYCm = offsetYParameter->load();
    settings.angleDegrees = angleParameter->load();
    settings.driveDb = driveParameter->load();
    settings.roomMix = roomMixParameter->load();
    settings.roomSize = roomSizeParameter->load();
    settings.roomDamping = roomDampingParameter->load();
    settings.roomPlacement = (int) placementParameter->load();

    return settings;
}

//==============================================================================
void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store (sampleRate);

    const auto numChannels = juce::jmax (1, getMainBusNumOutputChannels());

    const juce::dsp::ProcessSpec spec { sampleRate,
                                        static_cast<juce::uint32> (samplesPerBlock),
                                        static_cast<juce::uint32> (numChannels) };

    outputGain.prepare (spec);
    outputGain.setRampDurationSeconds (0.05);

    // Set before the reset, not after: reset() snaps the smoother to its current
    // target and Gain's target starts at zero, so the other order is a 50 ms fade-in
    // on every transport start.
    outputGain.setGainDecibels (outputGainParameter->load());
    outputGain.reset();

    modelInput.setSize (1, samplesPerBlock, false, true, true);
    modelOutput.setSize (2, samplesPerBlock, false, true, true);
    bypassDry.setSize (numChannels, samplesPerBlock, false, true, true);

    // Landed where the bypass already stands: a session opened bypassed should not fade
    // out of a cabinet it never played.
    bypassMix.reset (sampleRate, bypassFadeSeconds);
    bypassMix.setCurrentAndTargetValue (bypassParameter->load() > 0.5f ? 0.0f : 1.0f);

    // And the model is built before it is ever asked to run, so its readouts are real
    // numbers the first time the page is looked at rather than after the first note.
    physics.prepare (sampleRate);
    audioLayoutVersion = layoutVersion.load();
    audioLayout = getCustomLayout();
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

    // Refusing a mismatched pair rather than trying to fan out or fold down: a host
    // that wants mono-to-stereo can be told no, and every plugin that says yes to it
    // has to answer what "the other channel" contains.
    return mainIn == mainOut;
}

//==============================================================================
void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);

    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();
    const auto numChannels = juce::jmin (buffer.getNumChannels(), bypassDry.getNumChannels());

    // An output channel with no input behind it holds whatever the host last left there.
    for (auto i = getTotalNumInputChannels(); i < getTotalNumOutputChannels(); ++i)
        buffer.clear (i, 0, numSamples);

    const auto bypassed = bypassParameter->load() > 0.5f;

    // A block longer than the one prepared for is a host breaking its own promise.
    // Nothing here grows to meet it: the model has no dry signal to fall back on, so the
    // honest answer is silence rather than the input passed off as the model.
    if (numChannels <= 0 || numSamples > modelInput.getNumSamples())
    {
        if (! bypassed)
            buffer.clear();

        return;
    }

    bypassMix.setTargetValue (bypassed ? 0.0f : 1.0f);

    // Settled on the plugin, none of the input is heard, so there is nothing to keep.
    const auto blendingDry = bypassed || bypassMix.isSmoothing();

    if (blendingDry)
        for (int channel = 0; channel < numChannels; ++channel)
            bypassDry.copyFrom (channel, 0, buffer, channel, 0, numSamples);

    // Run whatever the bypass says. A model not fed while bypassed keeps the room it had
    // when bypass was pressed, and on the way back in plays it over what is playing now.
    runModel (buffer, numChannels, numSamples);

    if (blendingDry)
        mixBypass (buffer, numChannels, numSamples);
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

    // The built cabinet, if it has moved and the message thread is not halfway through
    // writing it. Otherwise last block's, which is at most a block out of date.
    if (const auto version = layoutVersion.load (std::memory_order_acquire); version != audioLayoutVersion)
    {
        const juce::SpinLock::ScopedTryLockType lock (layoutLock);

        if (lock.isLocked())
        {
            audioLayout = sharedLayout;
            audioLayoutVersion = version;
        }
    }

    auto settings = readControls();
    settings.layout = audioLayout;
    physics.setSettings (settings);
    physics.process (mono, modelOutput.getWritePointer (0), modelOutput.getWritePointer (1), numSamples);

    // Mono out takes the left: one microphone, and the two channels differ only in the
    // diffuse tail.
    for (int channel = 0; channel < numChannels; ++channel)
        buffer.copyFrom (channel, 0, modelOutput, channel, 0, numSamples);

    applyOutputGain (buffer, outputGainParameter->load());
}

void PluginProcessor::mixBypass (juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) noexcept
{
    if (! bypassMix.isSmoothing())
    {
        // Landed on the bypass: the input, untouched.
        for (int channel = 0; channel < numChannels; ++channel)
            buffer.copyFrom (channel, 0, bypassDry, channel, 0, numSamples);

        return;
    }

    // A copy of the ramp per channel so every channel walks the same one, and the real
    // one is advanced once, below.
    for (int channel = 0; channel < numChannels; ++channel)
    {
        auto* out = buffer.getWritePointer (channel);
        const auto* in = bypassDry.getReadPointer (channel);
        auto mix = bypassMix;

        for (int i = 0; i < numSamples; ++i)
        {
            const auto amount = mix.getNextValue();
            out[i] = out[i] * amount + in[i] * (1.0f - amount);
        }
    }

    bypassMix.skip (numSamples);
}

void PluginProcessor::applyOutputGain (juce::AudioBuffer<float>& buffer, float decibels) noexcept
{
    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);

    outputGain.setGainDecibels (decibels);
    outputGain.process (context);
}

//==============================================================================
void PluginProcessor::timerCallback()
{
    // A different cabinet is a different baffle, and a microphone left where the last
    // one's cone was is now in the middle of a gap. Moving it onto the new first cone is
    // what somebody choosing a cabinet means -- and only a change of cabinet does it, so
    // a session being restored keeps the position it was saved with.
    const auto custom = customParameter->load() > 0.5f;
    const auto cabinet = custom ? customSelection : (int) cabinetParameter->load();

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

    if (layout.count <= 0)
        return;

    for (const auto& axis : { std::pair { ParamID::physOffsetX, layout.drivers[0].x },
                              std::pair { ParamID::physOffsetY, layout.drivers[0].y } })
        if (auto* parameter = apvts.getParameter (axis.first))
        {
            // A gesture, so a host writing automation records the move as one edit
            // rather than as a value that changed with nobody touching it.
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (axis.second * 100.0f));
            parameter->endChangeGesture();
        }
}

//==============================================================================
juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor (*this);
}

void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    writeLayoutToState (state, getCustomLayout());

    if (! state.isValid())
        return;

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
    readLayoutFromState();
    cabinetRestored.store (true);
}

//==============================================================================
namespace
{
    const juce::Identifier layoutTag { "CABINET" };
    const juce::Identifier driverTag { "DRIVER" };
}

Physics::CabinetLayout PluginProcessor::constrain (Physics::CabinetLayout layout) noexcept
{
    using namespace Physics;

    const auto finite = [] (float v, float fallback) { return std::isfinite (v) ? v : fallback; };

    layout.widthM = juce::jlimit (minWidthM, maxWidthM, finite (layout.widthM, 0.60f));
    layout.heightM = juce::jlimit (minHeightM, maxHeightM, finite (layout.heightM, 0.55f));
    layout.depthM = juce::jlimit (minDepthM, maxDepthM, finite (layout.depthM, 0.30f));
    layout.boxLitres = juce::jlimit (5.0f, 600.0f,
                                     finite (layout.boxLitres, internalLitres (layout.widthM, layout.heightM, layout.depthM)));
    layout.tuningHz = juce::jlimit (0.0f, 120.0f, finite (layout.tuningHz, 0.0f));
    layout.grilleDepthM = juce::jlimit (0.005f, 0.04f, finite (layout.grilleDepthM, 0.02f));
    layout.openBack = juce::jlimit (0.05f, 1.0f, finite (layout.openBack, 0.4f));
    layout.levelTrimDb = juce::jlimit (-12.0f, 12.0f, finite (layout.levelTrimDb, 0.0f));
    layout.count = juce::jlimit (0, maxLayoutDrivers, layout.count);

    for (int i = 0; i < layout.count; ++i)
    {
        auto& d = layout.drivers[(size_t) i];
        d.size = juce::jlimit (0, numSizes - 1, d.size);

        // On the baffle: a cone hanging off the edge is not a cone in this box.
        const auto radius = 0.5f * sizeDiametersM[(size_t) d.size];
        const auto halfW = juce::jmax (0.0f, 0.5f * layout.widthM - radius);
        const auto halfH = juce::jmax (0.0f, 0.5f * layout.heightM - radius);
        d.x = juce::jlimit (-halfW, halfW, finite (d.x, 0.0f));
        d.y = juce::jlimit (-halfH, halfH, finite (d.y, 0.0f));
    }

    for (int i = layout.count; i < maxLayoutDrivers; ++i)
        layout.drivers[(size_t) i] = {};

    return layout;
}

Physics::CabinetLayout PluginProcessor::getCustomLayout() const noexcept
{
    const juce::SpinLock::ScopedLockType lock (layoutLock);
    return sharedLayout;
}

void PluginProcessor::publishLayout (const Physics::CabinetLayout& layout) noexcept
{
    {
        const juce::SpinLock::ScopedLockType lock (layoutLock);
        sharedLayout = layout;
    }

    layoutVersion.fetch_add (1, std::memory_order_release);
}

void PluginProcessor::setCustomLayout (const Physics::CabinetLayout& requested)
{
    const auto previous = getCustomLayout();
    const auto layout = constrain (requested);

    if (layout == previous)
        return;

    // Into the session when the host asks for it (getStateInformation), not into the
    // live tree here: a host may be copying that tree on another thread right now.
    publishLayout (layout);

    // A microphone over a cone that has moved goes with it. Only while the built cabinet
    // is the one being heard: moving a speaker in a box nobody is listening to is no
    // reason to move the microphone on the one they are.
    if (customParameter->load() < 0.5f)
        return;

    const auto micX = offsetXParameter->load() * 0.01f;
    const auto micY = offsetYParameter->load() * 0.01f;

    for (int i = 0; i < juce::jmin (previous.count, layout.count); ++i)
    {
        const auto& before = previous.drivers[(size_t) i];
        const auto& after = layout.drivers[(size_t) i];

        if (std::abs (micX - before.x) < 0.01f && std::abs (micY - before.y) < 0.01f
            && (before.x != after.x || before.y != after.y))
        {
            for (const auto& axis : { std::pair { ParamID::physOffsetX, micX + after.x - before.x },
                                      std::pair { ParamID::physOffsetY, micY + after.y - before.y } })
                if (auto* parameter = apvts.getParameter (axis.first))
                {
                    parameter->beginChangeGesture();
                    parameter->setValueNotifyingHost (parameter->convertTo0to1 (axis.second * 100.0f));
                    parameter->endChangeGesture();
                }

            break;
        }
    }
}

void PluginProcessor::startCustomFromPreset()
{
    setCustomLayout (Physics::layoutFor ((int) cabinetParameter->load()));

    if (auto* parameter = apvts.getParameter (ParamID::physCustom))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (1.0f);
        parameter->endChangeGesture();
    }
}

void PluginProcessor::writeLayoutToState (juce::ValueTree& state, const Physics::CabinetLayout& layout)
{
    juce::ValueTree tree (layoutTag);
    tree.setProperty ("width", layout.widthM, nullptr);
    tree.setProperty ("height", layout.heightM, nullptr);
    tree.setProperty ("depth", layout.depthM, nullptr);
    tree.setProperty ("litres", layout.boxLitres, nullptr);
    tree.setProperty ("tuning", layout.tuningHz, nullptr);
    tree.setProperty ("grille", layout.grilleDepthM, nullptr);
    tree.setProperty ("openBack", layout.openBack, nullptr);
    tree.setProperty ("trim", layout.levelTrimDb, nullptr);

    for (int i = 0; i < layout.count; ++i)
    {
        const auto& d = layout.drivers[(size_t) i];
        juce::ValueTree driver (driverTag);
        driver.setProperty ("size", d.size, nullptr);
        driver.setProperty ("x", d.x, nullptr);
        driver.setProperty ("y", d.y, nullptr);
        tree.appendChild (driver, nullptr);
    }

    if (auto existing = state.getChildWithName (layoutTag); existing.isValid())
        state.removeChild (existing, nullptr);

    state.appendChild (tree, nullptr);
}

void PluginProcessor::readLayoutFromState()
{
    const auto tree = apvts.state.getChildWithName (layoutTag);

    // A session saved before the builder existed: the builder starts on its preset.
    if (! tree.isValid())
    {
        publishLayout (Physics::layoutFor ((int) cabinetParameter->load()));
        return;
    }

    Physics::CabinetLayout layout;
    layout.widthM = (float) tree.getProperty ("width", layout.widthM);
    layout.heightM = (float) tree.getProperty ("height", layout.heightM);
    layout.depthM = (float) tree.getProperty ("depth", layout.depthM);
    layout.boxLitres = (float) tree.getProperty ("litres", layout.boxLitres);
    layout.tuningHz = (float) tree.getProperty ("tuning", layout.tuningHz);
    layout.grilleDepthM = (float) tree.getProperty ("grille", layout.grilleDepthM);
    layout.openBack = (float) tree.getProperty ("openBack", layout.openBack);
    layout.levelTrimDb = (float) tree.getProperty ("trim", layout.levelTrimDb);
    layout.count = 0;

    for (const auto& driver : tree)
    {
        if (! driver.hasType (driverTag) || layout.count >= Physics::maxLayoutDrivers)
            continue;

        layout.drivers[(size_t) layout.count++] = { (int) driver.getProperty ("size", Physics::size12),
                                                     (float) driver.getProperty ("x", 0.0f),
                                                     (float) driver.getProperty ("y", 0.0f) };
    }

    publishLayout (constrain (layout));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginProcessor();
}

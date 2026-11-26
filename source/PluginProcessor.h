#pragma once

#include "Parameters.h"
#include "dsp/PhysicalCabinet.h"
#include "plugin/BypassCrossfade.h"
#include "plugin/IrExport.h"
#include "plugin/ModelControls.h"
#include "plugin/SharedLayout.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>

/**
    PHONICS: a speaker, a microphone and a room, as a physical model.

    There is no impulse response anywhere in it. The input is the voltage a power amp
    puts across a voice coil, and everything after that is solved -- see PhysicalCabinet.
    This class is the plugin around that model:

    - its parameters, read as the model's settings (`ModelControls`);
    - the built cabinet, kept in the session (`LayoutState`) and handed to the audio
      thread without it ever waiting (`SharedLayout`);
    - its bypass (`BypassCrossfade`) and output trim;
    - its outputs: the mix on the main bus, mono or stereo, and each microphone on a mono bus
      of its own for a host that takes them (`stemBusNames`);
    - and the one piece of message-thread behaviour it has, which is putting the
      microphone back on a cone when the cabinet changes.
*/
class PluginProcessor : public juce::AudioProcessor,
                        private juce::Timer
{
public:
    PluginProcessor();
    ~PluginProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    /** The plugin's own Bypass, handed to the host as its bypass. Without it the host
        makes a second one of its own, which neither moves the button on the toolbar nor
        goes through the crossfade -- two switches that could disagree about whether the
        plugin is on. */
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (ParamID::bypass); }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }

    /** The room's longest tail, as a constant: a tail length that moved with the room
        controls would have to be announced, and announcing it makes hosts re-plan their
        graph. */
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==============================================================================
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    double getSampleRate() const noexcept { return currentSampleRate.load(); }

    /** The model, for the page that draws it. The interface reads the same geometry the
        engine runs on, so a cone in the picture is where the cone is. */
    PhysicalCabinet& getPhysics() noexcept { return physics; }
    const PhysicalCabinet& getPhysics() const noexcept { return physics; }

    /** The controls as they stand, as the model's settings. Message thread. */
    PhysicalCabinet::Settings getPhysicsSettings() const noexcept;

    //==============================================================================
    // The cab builder.

    /** The cabinet the builder holds, whether or not it is the one being heard. */
    Physics::CabinetLayout getCustomLayout() const noexcept { return builtCabinet.get(); }

    /** Message thread. Holds the layout to the builder's limits, keeps it in the session,
        and hands it to the audio thread. A microphone that was over a cone that moved is
        moved with it, so dragging a speaker does not leave the capsule over a hole. */
    void setCustomLayout (const Physics::CabinetLayout&);

    /** Message thread. Puts the builder on the preset the cabinet menu names and switches
        to it -- what editing a preset means: it becomes a cabinet of your own. */
    void startCustomFromPreset();

    //==============================================================================
    /** Message thread. Moves the cabinet to the room placement `index` names -- Corner,
        Wall or Center -- as gestures: the three placement controls take the preset's values,
        and the placement chooser records which preset was picked. The cabinet can be
        moved from there, so a preset is where you start, not a lock. */
    void applyPlacementPreset (int index);

    /** Message thread. Sets the amplifier's three output-impedance controls to the amp `index`
        names in `Physics::amplifiers`, as gestures. They can be moved from there; the page then
        calls it CUSTOM. */
    void applyAmplifierPreset (int index);

    /** Message thread. Sets the speaker's three impedance-shape controls to the curve `index`
        names in `Physics::speakerCurves`, as gestures; moved from there, the page calls it CUSTOM. */
    void applySpeakerCurve (int index);

    /** Chooses a cabinet preset as the page does: the box, and with it what the cabinet it is drawn
        from comes with -- its speakers' model, its board and its back. A host moving the cabinet
        parameter alone changes only the box. */
    void applyCabinetPreset (int index);

    /** Message thread. If the cabinet chosen is not the one last seen, puts every microphone on
        the new cabinet's cones -- mic n on cone n, round the cones -- at once. The page calls it
        straight after choosing a cabinet, so the microphones' move reaches the model with the
        cabinet and lands inside the same fade; the timer calls it for a host that changed the
        cabinet itself. Left to the timer alone, the new cabinet played for a moment with the
        microphones where the old one's cones were, its makeup raised for the cone that was not
        there, and then rang loud as they walked onto it. */
    void followCabinetChange();

    /** The microphones' own outputs, in the order the engine hands them out
        (`PhysicalCabinet::Stems`): each a mono bus, off until the host turns it on. */
    static constexpr std::array<const char*, PhysicalCabinet::numStems> stemBusNames {
        "Close 1", "Close 2", "Close 3", "Close 4", "Room A", "Room B"
    };

    /** Writes the model as it stands to `file` as an impulse response (see `IrExport`). Message
        thread: it renders on a copy of the model, and never touches the one that is playing. */
    juce::Result exportImpulseResponse (const juce::File& file, const IrExport::Options&) const;

    /** The rate an export would be written at with these options. */

    /** Whether the main output is mono, so the room has one microphone (the page greys the pair). */
    bool isMonoOutput() const noexcept { return monoOutput.load (std::memory_order_relaxed); }

    /** The layout the model runs on now: the built one or the preset's. Message thread. */
    Physics::CabinetLayout getEffectiveLayout() const noexcept { return getPhysicsSettings().effectiveLayout(); }

private:
    //==============================================================================
    /** Audio thread: runs the model over the block, folding the input to mono first and
        writing the result to every channel, trim included. */
    void runModel (juce::AudioBuffer<float>&, int numChannels, int numSamples) noexcept;

    /** Message thread: a different cabinet is a different baffle, so every microphone goes
        onto a cone of it -- microphone `i` onto cone `i`, wrapping if there are fewer cones
        than microphones. */
    void timerCallback() override;

    /** Moves a close microphone to a point on the baffle, in metres, as one gesture. */
    void moveMicrophoneTo (int slot, float xMetres, float yMetres);

    juce::AudioProcessorValueTreeState apvts;
    ModelControls controls;
    SharedLayout builtCabinet;

    PhysicalCabinet physics;
    BypassCrossfade bypass;
    juce::dsp::Gain<float> outputGain;

    /** The microphones' own outputs' trim and bypass: the main output's, as a ramped gain, since
        there is no dry signal to cross to -- bypassed, a microphone's own output is silent. */
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> stemTrim;
    juce::SmoothedValue<float> stemOn;

    /** The model's settings as this plugin runs them: the parameters, the built cabinet, and one
        room microphone when the main output is mono -- a mono output has no second channel for
        the second microphone to be heard in. */
    PhysicalCabinet::Settings runningSettings (PhysicalCabinet::Settings) const noexcept;

    /** Whether the main output is mono, as the host last laid the buses out. */
    std::atomic<bool> monoOutput { false };

    /** The model's mono input and stereo output, sized in prepareToPlay. */
    juce::AudioBuffer<float> modelInput, modelOutput;

    /** The last cabinet the timer saw -- the preset's index, or `customSelection` for the
        built one -- so a cone can be found when a different cabinet is chosen. Negative
        until the first tick, which must not move anything: a session being restored is
        not somebody choosing a cabinet. */
    int lastCabinetSeen = -1;
    static constexpr int customSelection = 1000;

    /** Set by setStateInformation, on whichever thread the host calls it from, so the
        timer takes the restored cabinet as its starting point rather than as a choice --
        whether the restore lands before the first tick or, as some hosts do it, after. */
    std::atomic<bool> cabinetRestored { false };

    /** Written by prepareToPlay, on whichever thread the host chooses, and read by the
        editor. Atomic because those are not the same thread. */
    std::atomic<double> currentSampleRate { 44100.0 };

    static constexpr int pollIntervalMs = 40;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};

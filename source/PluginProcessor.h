#pragma once

#include "Parameters.h"
#include "dsp/PhysicalCabinet.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>

/**
    PHONICS: a speaker, a microphone and a room, as a physical model.

    There is no impulse response anywhere in it. The input is the voltage a power amp
    puts across a voice coil, and everything after that is solved -- see PhysicalCabinet.
    This class is the plugin around that model: its parameters, its bypass, its output
    trim, and the one piece of message-thread behaviour it has, which is putting the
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

    /** The controls as they stand, as the model's settings. Message thread: it takes the
        built cabinet's lock, which the audio thread never waits on. */
    PhysicalCabinet::Settings getPhysicsSettings() const noexcept;

    //==============================================================================
    // The cab builder.

    /** The cabinet the builder holds, whether or not it is the one being heard. */
    Physics::CabinetLayout getCustomLayout() const noexcept;

    /** Message thread. Holds the layout to the builder's limits, keeps it in the session,
        and hands it to the audio thread. A microphone that was over a cone that moved is
        moved with it, so dragging a speaker does not leave the capsule over a hole. */
    void setCustomLayout (const Physics::CabinetLayout&);

    /** Message thread. Puts the builder on the preset the cabinet menu names and switches
        to it -- what editing a preset means: it becomes a cabinet of your own. */
    void startCustomFromPreset();

    /** The layout the model runs on now: the built one or the preset's. Message thread. */
    Physics::CabinetLayout getEffectiveLayout() const noexcept { return getPhysicsSettings().effectiveLayout(); }

    /** The builder's rules, as a pure function so the tests can hold it to them: sizes in
        range, the box inside its limits, every cone on the baffle. */
    static Physics::CabinetLayout constrain (Physics::CabinetLayout) noexcept;

private:
    /** Every control but the built cabinet, which the caller fills in. */
    PhysicalCabinet::Settings readControls() const noexcept;

    /** Into a state tree: the live one as getStateInformation copies it; never the live tree,
        which a host may be copying on another thread. */
    static void writeLayoutToState (juce::ValueTree&, const Physics::CabinetLayout&);
    void readLayoutFromState();
    void publishLayout (const Physics::CabinetLayout&) noexcept;

    //==============================================================================
    /** Audio thread: runs the model over the block, folding the input to mono first and
        writing the result to both channels, trim included. */
    void runModel (juce::AudioBuffer<float>&, int numChannels, int numSamples) noexcept;

    /** Audio thread: blends what the model made with the copy of the input taken before
        it, towards the input while bypassed and away from it while not. */
    void mixBypass (juce::AudioBuffer<float>&, int numChannels, int numSamples) noexcept;

    void applyOutputGain (juce::AudioBuffer<float>&, float decibels) noexcept;

    void timerCallback() override;

    juce::AudioProcessorValueTreeState apvts;

    PhysicalCabinet physics;

    std::atomic<float>* bypassParameter = nullptr;
    std::atomic<float>* outputGainParameter = nullptr;

    std::atomic<float>* cabinetParameter = nullptr;
    std::atomic<float>* customParameter = nullptr;
    std::atomic<float>* micParameter = nullptr;
    std::atomic<float>* speakerParameter = nullptr;
    std::atomic<float>* backParameter = nullptr;
    std::atomic<float>* materialParameter = nullptr;
    std::atomic<float>* distanceParameter = nullptr;
    std::atomic<float>* offsetXParameter = nullptr;
    std::atomic<float>* offsetYParameter = nullptr;
    std::atomic<float>* angleParameter = nullptr;
    std::atomic<float>* driveParameter = nullptr;
    std::atomic<float>* roomMixParameter = nullptr;
    std::atomic<float>* roomSizeParameter = nullptr;
    std::atomic<float>* roomDampingParameter = nullptr;
    std::atomic<float>* placementParameter = nullptr;

    /** The built cabinet, written by the message thread under `layoutLock` and copied by
        the audio thread with a try-lock when `layoutVersion` says it has moved. A try that
        fails keeps the copy it had, one block longer -- the audio thread never waits. */
    mutable juce::SpinLock layoutLock;
    Physics::CabinetLayout sharedLayout;
    std::atomic<int> layoutVersion { 0 };
    Physics::CabinetLayout audioLayout;
    int audioLayoutVersion = -1;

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

    /** How much of the output is the plugin rather than the input, 1 when it is on and
        0 when it is bypassed. AURA's figure, so the same switch feels the same in both:
        long enough not to be heard as a click, short enough to feel like a switch.

        The model keeps running while bypassed. A model not fed while bypassed keeps the
        room it had when bypass was pressed, and plays it back on the way in. */
    static constexpr double bypassFadeSeconds = 0.03;
    juce::SmoothedValue<float> bypassMix;

    // The audio thread's working buffers, sized in prepareToPlay. `bypassDry` is the
    // input as it arrived, kept only while bypass is on or moving.
    juce::AudioBuffer<float> modelInput, modelOutput, bypassDry;

    juce::dsp::Gain<float> outputGain;

    /** Written by prepareToPlay, on whichever thread the host chooses, and read by the
        editor. Atomic because those are not the same thread. */
    std::atomic<double> currentSampleRate { 44100.0 };

    static constexpr int pollIntervalMs = 40;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};

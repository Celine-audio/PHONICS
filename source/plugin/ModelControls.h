#pragma once

#include "dsp/CabinetSettings.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

/**
    The plugin's parameters, read as the model's settings.

    Holds the raw values JUCE keeps for each parameter, looked up once by ID, so reading
    them is an atomic load and nothing else -- safe on the audio thread, every block.
    The built cabinet is not a parameter and is not read here; the caller fills in
    `CabinetSettings::layout`.
*/
class ModelControls
{
public:
    explicit ModelControls (juce::AudioProcessorValueTreeState&);

    /** Every control but the built cabinet. */
    CabinetSettings read() const noexcept;

    bool bypassed() const noexcept { return bypass->load() > 0.5f; }
    float outputGainDb() const noexcept { return outputGain->load(); }

    /** Whether the built cabinet is the one being heard, rather than a preset. */
    bool customSelected() const noexcept { return custom->load() > 0.5f; }
    int presetCabinet() const noexcept { return (int) cabinet->load(); }

    /** The microphone's offset on the baffle as the parameters hold it, in metres. */
    float micXMetres() const noexcept { return offsetX->load() * 0.01f; }
    float micYMetres() const noexcept { return offsetY->load() * 0.01f; }

private:
    std::atomic<float>* bypass = nullptr;
    std::atomic<float>* outputGain = nullptr;

    std::atomic<float>* cabinet = nullptr;
    std::atomic<float>* custom = nullptr;
    std::atomic<float>* mic = nullptr;
    std::atomic<float>* speaker = nullptr;
    std::atomic<float>* back = nullptr;
    std::atomic<float>* material = nullptr;
    std::atomic<float>* distance = nullptr;
    std::atomic<float>* offsetX = nullptr;
    std::atomic<float>* offsetY = nullptr;
    std::atomic<float>* angle = nullptr;
    std::atomic<float>* drive = nullptr;
    std::atomic<float>* roomMix = nullptr;
    std::atomic<float>* roomSize = nullptr;
    std::atomic<float>* roomDamping = nullptr;
    std::atomic<float>* placement = nullptr;
};

/** Moves a parameter as one gesture, so a host writing automation records the move as
    one edit rather than as a value that changed with nobody touching it. `value` is in
    the parameter's own units. Message thread. */
void setParameterAsGesture (juce::AudioProcessorValueTreeState&, const char* id, float value);

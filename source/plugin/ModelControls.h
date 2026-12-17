#pragma once

#include "dsp/CabinetSettings.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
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
    bool dualMono() const noexcept { return routing->load() > 0.5f; }

    /** Whether the built cabinet is the one being heard, rather than a preset. */
    bool customSelected() const noexcept { return custom->load() > 0.5f; }
    int presetCabinet() const noexcept { return (int) cabinet->load(); }

    /** Whether a close microphone is on. Every slot has a switch, the first included. */
    bool micEnabled (int slot) const noexcept
    {
        return mics[(size_t) slot].enabled->load() > 0.5f;
    }

    /** A close microphone's offset on the baffle as the parameters hold it, in metres. */
    float micXMetres (int slot) const noexcept { return mics[(size_t) slot].offsetX->load() * 0.01f; }
    float micYMetres (int slot) const noexcept { return mics[(size_t) slot].offsetY->load() * 0.01f; }

private:
    /** The raw values of one close microphone's controls. */
    struct MicControls
    {
        std::atomic<float>* enabled = nullptr;
        std::atomic<float>* model = nullptr;
        std::atomic<float>* distance = nullptr;
        std::atomic<float>* offsetX = nullptr;
        std::atomic<float>* offsetY = nullptr;
        std::atomic<float>* angle = nullptr;
        std::atomic<float>* angleV = nullptr;
        std::atomic<float>* level = nullptr;
        std::atomic<float>* pan = nullptr;
        std::atomic<float>* invert = nullptr;
        std::atomic<float>* rear = nullptr;
    };

    std::atomic<float>* bypass = nullptr;
    std::atomic<float>* outputGain = nullptr;
    std::atomic<float>* routing = nullptr;

    std::atomic<float>* cabinet = nullptr;
    std::atomic<float>* custom = nullptr;
    std::atomic<float>* speaker = nullptr;
    std::atomic<float>* speaker10 = nullptr;
    std::atomic<float>* back = nullptr;
    std::atomic<float>* material = nullptr;
    std::atomic<float>* drive = nullptr;
    std::atomic<float>* ampImpedance = nullptr;
    std::atomic<float>* ampResonance = nullptr;
    std::atomic<float>* ampPresence = nullptr;
    std::atomic<float>* roomMix = nullptr;
    std::atomic<float>* roomSize = nullptr;
    std::atomic<float>* roomDamping = nullptr;
    std::atomic<float>* cabX = nullptr;
    std::atomic<float>* cabY = nullptr;
    std::atomic<float>* cabAngle = nullptr;
    std::atomic<float>* cabTilt = nullptr;
    std::atomic<float>* roomMicMode = nullptr;
    std::atomic<float>* roomMicPattern = nullptr;
    std::atomic<float>* roomMicX = nullptr;
    std::atomic<float>* roomMicY = nullptr;
    std::atomic<float>* roomMic2X = nullptr;
    std::atomic<float>* roomMic2Y = nullptr;

    std::array<MicControls, CabinetSettings::maxMics> mics {};
};

/** Moves a parameter as one gesture, so a host writing automation records the move as
    one edit rather than as a value that changed with nobody touching it. `value` is in
    the parameter's own units. Message thread. */
void setParameterAsGesture (juce::AudioProcessorValueTreeState&, const char* id, float value);

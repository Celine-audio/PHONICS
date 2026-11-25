#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/**
    The plugin's bypass: a crossfade between what the model made and a copy of the input
    taken before it.

    Thirty milliseconds, AURA's figure, so the same switch feels the same in both: long
    enough not to be heard as a click, short enough to feel like a switch. The model keeps
    running while bypassed -- a model not fed while bypassed keeps the room it had when
    bypass was pressed, and plays it back on the way in -- so this only ever blends.
*/
class BypassCrossfade
{
public:
    /** Message thread. Lands where the bypass already stands: a session opened bypassed
        should not fade out of a cabinet it never played. */
    void prepare (double sampleRate, int maxBlockSize, int numChannels, bool bypassed);

    int numChannels() const noexcept { return dry.getNumChannels(); }

    /** Audio thread, before the model runs. Sets where the fade is heading and keeps the
        input if any of it will be heard. Returns whether `finish` has work to do. */
    bool begin (const juce::AudioBuffer<float>&, int numChannels, int numSamples, bool bypassed) noexcept;

    /** Audio thread, after the model has written `buffer`: blends the input back in. */
    void finish (juce::AudioBuffer<float>&, int numChannels, int numSamples) noexcept;

private:
    static constexpr double fadeSeconds = 0.03;

    /** How much of the output is the plugin rather than the input: 1 on, 0 bypassed. */
    juce::SmoothedValue<float> mix;

    /** The input as it arrived, kept only while bypass is on or moving. */
    juce::AudioBuffer<float> dry;
};

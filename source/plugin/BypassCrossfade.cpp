#include "BypassCrossfade.h"

void BypassCrossfade::prepare (double sampleRate, int maxBlockSize, int channels, bool bypassed)
{
    dry.setSize (channels, maxBlockSize, false, true, true);
    mix.reset (sampleRate, fadeSeconds);
    mix.setCurrentAndTargetValue (bypassed ? 0.0f : 1.0f);
}

bool BypassCrossfade::begin (const juce::AudioBuffer<float>& buffer, int channels, int numSamples, bool bypassed) noexcept
{
    mix.setTargetValue (bypassed ? 0.0f : 1.0f);

    // Settled on the plugin, none of the input is heard, so there is nothing to keep.
    const auto blending = bypassed || mix.isSmoothing();

    if (blending)
        for (int channel = 0; channel < channels; ++channel)
            dry.copyFrom (channel, 0, buffer, channel, 0, numSamples);

    return blending;
}

void BypassCrossfade::finish (juce::AudioBuffer<float>& buffer, int channels, int numSamples) noexcept
{
    if (! mix.isSmoothing())
    {
        // Landed on the bypass: the input, untouched.
        for (int channel = 0; channel < channels; ++channel)
            buffer.copyFrom (channel, 0, dry, channel, 0, numSamples);

        return;
    }

    // A copy of the ramp per channel so every channel walks the same one, and the real
    // one is advanced once, below.
    for (int channel = 0; channel < channels; ++channel)
    {
        auto* out = buffer.getWritePointer (channel);
        const auto* in = dry.getReadPointer (channel);
        auto ramp = mix;

        for (int i = 0; i < numSamples; ++i)
        {
            const auto amount = ramp.getNextValue();
            out[i] = out[i] * amount + in[i] * (1.0f - amount);
        }
    }

    mix.skip (numSamples);
}

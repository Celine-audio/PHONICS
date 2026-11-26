#include "Capsule.h"

#include "physics/Constants.h"

void Capsule::reset() noexcept
{
    for (auto& filter : filters)
        filter.reset();

    history.fill (0.0f);
    historyWrite = 0;
}

void Capsule::build (const Physics::MicSpec& mic, double sampleRate) noexcept
{
    // There is no proximity shelf here any more: the proximity effect is the gradient part's near
    // field, taken from each arc of the cone at its own distance and angle before the capsule
    // (`PhysicalCabinet::rebuildMicGeometry`), so it follows how close the cone really is and
    // which way the microphone points. What is left is the capsule's own acoustic network.
    buildDiffraction (mic, sampleRate);

    // Shape, never state: assigning a whole biquad would zero it every time the microphone
    // changed, and a reset filter in front of a running signal is a click.
    filters[0].setShape (Dsp::Biquad::lowShelf (mic.proximityCornerHz, 0.0f, 0.7f, sampleRate));
    filters[1].setShape (Dsp::Biquad::highPass (mic.lowCutHz, mic.lowCutQ, sampleRate));
    filters[2].setShape (Dsp::Biquad::peak (mic.resonanceHz, mic.resonanceDb, mic.resonanceQ, sampleRate));
    filters[3].setShape (Dsp::Biquad::lowPass (mic.highCutHz, mic.highCutQ, sampleRate));

    // The cloth and the air between the cone and the capsule: a gentle top-end loss,
    // part of the cabinet rather than of the microphone, and the same one every time.
    filters[4].setShape (Dsp::Biquad::onePoleLowPass (15000.0f, sampleRate));

    auto response = 1.0f;

    for (const auto& filter : filters)
        response *= filter.magnitudeAt (1000.0f, sampleRate);

    makeupTarget = 1.0f / juce::jmax (1.0e-3f, response);
    diffuse = mic.diffuseSensitivity();
}

void Capsule::buildDiffraction (const Physics::MicSpec& mic, double sampleRate) noexcept
{
    diffraction.fill (0.0f);
    diffraction[0] = 1.0f;

    // The body is an obstacle. Sound reaches the capsule directly and again around the
    // body, a little later and a little weaker, and the two comb-filter each other.
    const auto delaySamples = juce::jmax (1.0f, 2.0f * mic.bodyRadiusM / Physics::speedOfSound
                                                   * (float) sampleRate);

    auto amount = juce::jlimit (0.0f, 0.6f, mic.diffraction);

    for (int k = 1; k < diffractionTaps / 2; ++k)
    {
        const auto index = juce::jlimit (1, diffractionTaps - 1,
                                         juce::roundToInt ((float) k * delaySamples));

        const auto sign = (k % 2 == 0) ? 1.0f : -1.0f;
        diffraction[(size_t) index] += sign * amount;
        amount *= 0.62f;
    }

    // Flat at low frequency: a body does not change the pressure a bass note makes, it
    // only delays part of it. Normalising the sum to one is what says so.
    auto sum = 0.0f;

    for (auto tap : diffraction)
        sum += tap;

    if (std::abs (sum) > 1.0e-4f)
        for (auto& tap : diffraction)
            tap /= sum;
}

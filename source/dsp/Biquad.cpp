#include "Biquad.h"

#include "DspMath.h"

#include <cmath>

namespace Dsp
{
Biquad Biquad::lowShelf (float hz, float gainDb, float q, double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto w0 = twoPi * f / (float) rate;
    const auto cosw = std::cos (w0);
    const auto sinw = std::sin (w0);
    const auto alpha = sinw / (2.0f * juce::jmax (0.1f, q));
    const auto a = std::pow (10.0f, gainDb / 40.0f);
    const auto sqrtA = std::sqrt (a);

    const auto a0 = (a + 1.0f) + (a - 1.0f) * cosw + 2.0f * sqrtA * alpha;

    Biquad b;
    b.b0 = a * ((a + 1.0f) - (a - 1.0f) * cosw + 2.0f * sqrtA * alpha) / a0;
    b.b1 = 2.0f * a * ((a - 1.0f) - (a + 1.0f) * cosw) / a0;
    b.b2 = a * ((a + 1.0f) - (a - 1.0f) * cosw - 2.0f * sqrtA * alpha) / a0;
    b.a1 = -2.0f * ((a - 1.0f) + (a + 1.0f) * cosw) / a0;
    b.a2 = ((a + 1.0f) + (a - 1.0f) * cosw - 2.0f * sqrtA * alpha) / a0;
    return b;
}

Biquad Biquad::bandPass (float hz, float q, double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto w0 = twoPi * f / (float) rate;
    const auto cosw = std::cos (w0);
    const auto alpha = std::sin (w0) / (2.0f * juce::jmax (0.1f, q));
    const auto a0 = 1.0f + alpha;

    Biquad b;
    b.b0 = alpha / a0;
    b.b1 = 0.0f;
    b.b2 = -alpha / a0;
    b.a1 = -2.0f * cosw / a0;
    b.a2 = (1.0f - alpha) / a0;
    return b;
}

Biquad Biquad::highPass (float hz, float q, double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto w0 = twoPi * f / (float) rate;
    const auto cosw = std::cos (w0);
    const auto alpha = std::sin (w0) / (2.0f * juce::jmax (0.1f, q));
    const auto a0 = 1.0f + alpha;

    Biquad b;
    b.b0 = (1.0f + cosw) * 0.5f / a0;
    b.b1 = -(1.0f + cosw) / a0;
    b.b2 = (1.0f + cosw) * 0.5f / a0;
    b.a1 = -2.0f * cosw / a0;
    b.a2 = (1.0f - alpha) / a0;
    return b;
}

Biquad Biquad::lowPass (float hz, float q, double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto w0 = twoPi * f / (float) rate;
    const auto cosw = std::cos (w0);
    const auto alpha = std::sin (w0) / (2.0f * juce::jmax (0.1f, q));
    const auto a0 = 1.0f + alpha;

    Biquad b;
    b.b0 = (1.0f - cosw) * 0.5f / a0;
    b.b1 = (1.0f - cosw) / a0;
    b.b2 = (1.0f - cosw) * 0.5f / a0;
    b.a1 = -2.0f * cosw / a0;
    b.a2 = (1.0f - alpha) / a0;
    return b;
}

Biquad Biquad::peak (float hz, float gainDb, float q, double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto w0 = twoPi * f / (float) rate;
    const auto cosw = std::cos (w0);
    const auto sinw = std::sin (w0);
    const auto alpha = sinw / (2.0f * juce::jmax (0.1f, q));
    const auto a = std::pow (10.0f, gainDb / 40.0f);

    const auto a0 = 1.0f + alpha / a;

    Biquad b;
    b.b0 = (1.0f + alpha * a) / a0;
    b.b1 = -2.0f * cosw / a0;
    b.b2 = (1.0f - alpha * a) / a0;
    b.a1 = -2.0f * cosw / a0;
    b.a2 = (1.0f - alpha / a) / a0;
    return b;
}

Biquad Biquad::onePoleLowPass (float hz, double rate) noexcept
{
    const auto f = clampFrequency (hz, rate);
    const auto coefficient = 1.0f - std::exp (-twoPi * f / (float) rate);

    Biquad b;
    b.b0 = coefficient;
    b.b1 = 0.0f;
    b.b2 = 0.0f;
    b.a1 = -(1.0f - coefficient);
    b.a2 = 0.0f;
    return b;
}

float Biquad::magnitudeAt (float hz, double rate) const noexcept
{
    const auto w = twoPi * hz / (float) rate;
    const auto cw = std::cos (w);
    const auto sw = std::sin (w);
    const auto c2 = std::cos (2.0f * w);
    const auto s2 = std::sin (2.0f * w);

    const auto numRe = b0 + b1 * cw + b2 * c2;
    const auto numIm = -(b1 * sw + b2 * s2);
    const auto denRe = 1.0f + a1 * cw + a2 * c2;
    const auto denIm = -(a1 * sw + a2 * s2);

    const auto num = std::sqrt (numRe * numRe + numIm * numIm);
    const auto den = std::sqrt (denRe * denRe + denIm * denIm);

    return num / juce::jmax (1.0e-9f, den);
}
} // namespace Dsp

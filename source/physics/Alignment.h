#pragma once

#include "CabinetLayout.h"

namespace Physics
{
    /** What the model can say about itself without processing a sample: the alignment
        numbers a speaker designer would put on the drawing. The interface reads these,
        so the panel and the sound are the same model. */
    struct Alignment
    {
        float freeAirResonanceHz = 0.0f;
        float boxResonanceHz = 0.0f;   // fc for a sealed box, fb for a ported one
        float qtc = 0.0f;
        float complianceEquivalentLitres = 0.0f;
        float f3Hz = 0.0f;
        float portLengthMm = 0.0f;
    };

    /** For the driver actually in the box: the chosen twelve-inch for a cabinet that
        takes one, which is not the cabinet's table entry. */
    inline Alignment alignmentFor (const CabinetLayout& cabinet, const DriverSpec& driver) noexcept
    {
        Alignment result;

        // The driver's suspension and the box's air are two springs in series, and the
        // box is shared between however many cones are pushing on it.
        const auto cms = driver.compliance();
        const auto perDriverLitres = cabinet.boxLitres / (float) juce::jmax (1, cabinet.count);
        const auto cab = perDriverLitres * 0.001f / (airDensity * speedOfSound * speedOfSound);

        // The box is an acoustic compliance -- cubic metres per pascal -- and the
        // suspension is a mechanical one, newtons per metre. To put them in series they
        // have to be in the same domain, so the box is referred through the cone's area:
        // a box of Cab looks, from the cone, like Cab / Sd^2.
        const auto boxReferred = cab / (driver.sd * driver.sd);

        result.freeAirResonanceHz = driver.fs;
        result.complianceEquivalentLitres = cab * airDensity * speedOfSound * speedOfSound * 1000.0f;

        const auto totalR = driver.mechanicalResistance() + driver.bl * driver.bl / driver.re;

        if (cabinet.tuningHz > 0.0f)
        {
            result.boxResonanceHz = cabinet.tuningHz;

            // The port's air mass against the box's compliance. Reported as the length
            // a duct of the obvious diameter would need.
            const auto wb = 2.0f * juce::MathConstants<float>::pi * cabinet.tuningHz;
            const auto map = 1.0f / (wb * wb * cab);
            const auto diameter = 0.075f;
            const auto area = juce::MathConstants<float>::pi * diameter * diameter * 0.25f;
            const auto length = juce::jmax (0.02f, map * area / airDensity);

            result.portLengthMm = length * 1000.0f;
            result.qtc = 0.0f;
            result.f3Hz = cabinet.tuningHz * 0.85f;
        }
        else
        {
            const auto ct = (cms * boxReferred) / (cms + boxReferred);
            const auto wc = 1.0f / std::sqrt (driver.mms * ct);

            result.boxResonanceHz = wc / (2.0f * juce::MathConstants<float>::pi);

            // Q of a series resonance is sqrt(M / C) / R. This used to be R sqrt(C / M),
            // which is its reciprocal: a tight 4x12 read as an overdamped one.
            result.qtc = std::sqrt (driver.mms / ct) / juce::jmax (1.0e-6f, totalR);

            // The -3 dB point of a second-order high-pass with that Q: fc itself at
            // Q = 0.707, below it when the box peaks and above it when it is overdamped.
            const auto k = 1.0f / (2.0f * result.qtc * result.qtc) - 1.0f;
            result.f3Hz = result.boxResonanceHz * std::sqrt (k + std::sqrt (k * k + 1.0f));
        }

        return result;
    }

    inline Alignment alignmentFor (const CabinetSpec& cabinet, const DriverSpec& driver) noexcept
    {
        return alignmentFor (layoutFor (cabinet), driver);
    }
} // namespace Physics

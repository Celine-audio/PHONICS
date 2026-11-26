#pragma once

#include "Style.h"

#include <cmath>

/**
    A plot against frequency, as the page's foot draws two of them: the cab's response and the
    speaker's impedance. 20 Hz to 20 kHz on a log axis, a line at each of the usual frequencies on a
    well-coloured ground, and their names in a band under it. Information, so plain: no box.
*/
namespace FrequencyPlot
{
    namespace Theme = Celine::Theme;

    inline constexpr float lowestHz = 20.0f, highestHz = 20000.0f;

    /** The band under a plot that holds its frequencies' names. */
    inline constexpr float scaleHeight = 14.0f;

    inline juce::Font scaleFont() { return Ui::mono (7.0f); }

    /** Where `hz` is across `plot`. */
    inline float xFor (juce::Rectangle<float> plot, float hz)
    {
        return plot.getX() + plot.getWidth() * std::log (hz / lowestHz) / std::log (highestHz / lowestHz);
    }

    /** `area` less the band its scale takes at the foot: where the curve goes. */
    inline juce::Rectangle<float> plotIn (juce::Rectangle<float> area) { return area.withTrimmedBottom (scaleHeight); }

    /** The ground, the frequency lines, and their names under the plot. */
    inline void drawGround (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const auto plot = plotIn (area);
        const auto scale = area.withTop (plot.getBottom());

        g.setColour (Theme::phWell());
        g.fillRect (plot);

        for (const auto hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const auto x = xFor (plot, hz);
            g.setColour (Theme::phRule());
            g.fillRect (x, plot.getY(), 1.0f, plot.getHeight());

            const auto label = hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "K" : juce::String ((int) hz);
            Ui::text (g, label, scale.withX (x - 30.0f).withWidth (60.0f), scaleFont(), Theme::phDim(), juce::Justification::centred);
        }

        Ui::text (g, "HZ", scale, scaleFont(), Theme::phDim(), juce::Justification::centredRight);
    }

    /** A level line across the plot at `y`, named at its right end just over it. */
    inline void drawLevel (juce::Graphics& g, juce::Rectangle<float> plot, float y, const juce::String& name)
    {
        g.setColour (Theme::phRule());
        g.fillRect (plot.getX(), y, plot.getWidth(), 1.0f);

        constexpr float labelHeight = 10.0f;
        Ui::text (g, name, { plot.getRight() - 48.0f - (float) Ui::Space::inner, y - labelHeight, 48.0f, labelHeight },
                  scaleFont(), Theme::phDim(), juce::Justification::centredRight);
    }
}

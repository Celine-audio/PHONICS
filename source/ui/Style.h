#pragma once

#include <CelineUI/Fonts.h>
#include <CelineUI/Theme.h>

#include <juce_gui_basics/juce_gui_basics.h>

/**
    The page's typography and the handful of things every part of it draws the same way.

    Two faces: Inter for every label and button, in Bold and ExtraBold, and the kit's
    JetBrains Mono for every number -- numbers line up in columns, and a readout that
    shifts sideways as its value changes reads as a control that is jittering. Inter is
    embedded (assets/inter) for the reason the kit embeds Jura: a plugin cannot assume a
    font is installed, and a fallback is a different width on every label.

    Sizes are pixels, taken off the design at the size the page is laid out at; the window
    scales the whole page rather than re-laying it out, so they are never recomputed.
*/
namespace Ui
{
    using namespace Celine;

    /** Inter, 700. */
    juce::Font bold (float height);

    /** Inter, 800. */
    juce::Font heavy (float height);

    /** JetBrains Mono. */
    inline juce::Font mono (float height) { return Fonts::mono (height); }

    /** A font with letter-spacing in pixels, the way the design states it. */
    juce::Font spaced (juce::Font font, float letterSpacingPx);

    /** A control's title, "MICROPHONE", in the label grey. */
    void drawTitle (juce::Graphics&, juce::Rectangle<float> area, const juce::String& title, float height = 9.0f);

    /** A label on the left and a value on the right, in mono: the readout rows. */
    void drawReadout (juce::Graphics&, juce::Rectangle<float> row, const juce::String& label,
                      const juce::String& value, juce::Colour valueColour);

    /** Text drawn into a rectangle, single line, in the given font and colour. */
    void text (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Font,
               juce::Colour, juce::Justification = juce::Justification::centredLeft);

    /** The design's mono values are upper-case: "7.0 CM", "0.34 S". */
    inline juce::String upper (const juce::String& s) { return s.toUpperCase(); }

    /** Draws a view at a scale about its centre and at an opacity, while it moves between two
        places on the page, and keeps everything inside its own bounds.

        This is done in paint rather than with a component transform, because a transformed
        component is not clipped to where it was: a view grown by a quarter to draw the room
        larger painted over the cabinet beside it. Here the clip is set first, to the pane,
        and the scale is added after it. Restores the graphics context when it goes out of
        scope. */
    class PresentationScope
    {
    public:
        PresentationScope (juce::Graphics&, juce::Rectangle<float> bounds, float scale, float alpha);
        ~PresentationScope();

        PresentationScope (const PresentationScope&) = delete;
        PresentationScope& operator= (const PresentationScope&) = delete;

    private:
        juce::Graphics& graphics;
        bool layer;
    };
}

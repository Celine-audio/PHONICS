#include "Style.h"

#include <BinaryData.h>

namespace Ui
{
    namespace
    {
        juce::Typeface::Ptr load (const char* filename)
        {
            for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            {
                const auto* resource = BinaryData::namedResourceList[i];

                if (juce::String (filename) != BinaryData::getNamedResourceOriginalFilename (resource))
                    continue;

                int size = 0;

                if (const auto* data = BinaryData::getNamedResource (resource, size); data != nullptr && size > 0)
                    return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
            }

            return nullptr;
        }

        /** Parsed once per process, and held for its life: fonts are asked for on every
            paint, and parsing a typeface is not a paint-time cost. */
        struct Faces
        {
            juce::Typeface::Ptr bold = load ("Inter-Bold.ttf");
            juce::Typeface::Ptr heavy = load ("Inter-ExtraBold.ttf");
        };

        Faces& faces()
        {
            static Faces instance;
            return instance;
        }

        juce::Font make (const juce::Typeface::Ptr& face, float height)
        {
            // A missing face falls back to the kit's bold rather than the platform sans,
            // so the page still looks like one design.
            if (face == nullptr)
                return Fonts::bold (height);

            return juce::Font (juce::FontOptions (face).withHeight (height));
        }
    }

    juce::Font bold (float height) { return make (faces().bold, height); }
    juce::Font heavy (float height) { return make (faces().heavy, height); }

    juce::Font spaced (juce::Font font, float letterSpacingPx)
    {
        return font.withExtraKerningFactor (letterSpacingPx / juce::jmax (1.0f, font.getHeight()));
    }

    void text (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> area, juce::Font font,
               juce::Colour colour, juce::Justification justification)
    {
        g.setFont (font);
        g.setColour (colour);
        g.drawText (s, area, justification, false);
    }

    void drawTitle (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& title, float height)
    {
        text (g, title, area, spaced (bold (height), 1.2f), Theme::phLabel());
    }

    void drawReadout (juce::Graphics& g, juce::Rectangle<float> row, const juce::String& label,
                      const juce::String& value, juce::Colour valueColour)
    {
        text (g, label, row, mono (8.0f), Theme::phLabel());
        text (g, value, row, mono (9.5f), valueColour, juce::Justification::centredRight);
    }

    PresentationScope::PresentationScope (juce::Graphics& g, juce::Rectangle<float> bounds, float scale, float alpha)
        : graphics (g), layer (alpha < 1.0f)
    {
        g.saveState();
        g.reduceClipRegion (bounds.getSmallestIntegerContainer());

        if (scale != 1.0f)
            g.addTransform (juce::AffineTransform::scale (scale, scale, bounds.getCentreX(), bounds.getCentreY()));

        if (layer)
            g.beginTransparencyLayer (juce::jlimit (0.0f, 1.0f, alpha));
    }

    PresentationScope::~PresentationScope()
    {
        if (layer)
            graphics.endTransparencyLayer();

        graphics.restoreState();
    }
}

#pragma once

#include "Style.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

/**
    The page's small controls, each drawn the one way the design draws it: square
    corners, the accent for what is selected and the greys for everything else.

    None of these owns a parameter's state. Choices are set from `refresh()` by the page
    and report a click through a callback; the dials and the fader are attached to their
    parameter, so a host moving one moves the picture without the page being involved.
*/
namespace Ui
{
    //==========================================================================
    /** A row (or column) of buttons, one of which is selected. */
    class Segments : public juce::Component,
                     public juce::SettableTooltipClient
    {
    public:
        Segments() = default;

        void setOptions (const juce::StringArray& labels);

        /** A short label in front of the buttons, in the faint mono: "DYN", "PORT". */
        void setPrefix (const juce::String& prefix, int width);

        /** Mono numerals rather than Inter capitals, and the height of either. */
        void setStyle (bool monoText, float textHeight);

        void setVertical (bool shouldBeVertical);

        /** -1 for none: a group of the microphone row whose capsule is not in use. */
        void setSelected (int index);
        int getSelected() const noexcept { return selected; }

        /** A locked row is drawn at a third and does not answer; its selection is still
            shown, in grey, because "this is what it is, and you cannot change it here"
            is the message. */
        void setLocked (bool shouldBeLocked);

        /** Per-button tooltips, by index. */
        void setOptionTooltips (const juce::StringArray& tips) { optionTips = tips; }

        std::function<void (int)> onSelect;

        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        juce::String getTooltip() override;

    private:
        juce::Rectangle<float> buttonBounds (int index) const;
        int indexAt (juce::Point<float>) const;

        juce::StringArray options, optionTips;
        juce::String prefixText;
        int prefixWidth = 0;
        bool mono = false;
        float height = 11.0f;
        bool vertical = false;
        bool locked = false;
        int selected = -1;
        int hovered = -1;
        int pressed = -1;
    };

    //==========================================================================
    /** A small dial in a tile, with its name and value under it, attached to a
        parameter. The parameter can be changed while the dial is on the page: the dial
        page shows the selected microphone's controls, and they move with the selection. */
    class CompactDial : public juce::Slider
    {
    public:
        CompactDial() = default;

        /** Attaches the dial to `parameterID`, labelled `name`. `format`, when given, writes
            the value under the dial in place of the parameter's own text. */
        void bind (juce::AudioProcessorValueTreeState&, const char* parameterID, const juce::String& name,
                   std::function<juce::String (float)> format = nullptr);

        /** The parameter this dial is attached to, or nullptr before it is bound. */
        const char* getBoundParameterID() const noexcept { return boundID; }

        void paint (juce::Graphics&) override;

    private:
        juce::String name;
        const char* boundID = nullptr;
        juce::RangedAudioParameter* parameter = nullptr;
        std::function<juce::String (float)> format;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };

    //==========================================================================
    /** A level in decibels, Ableton-style: drag up and down to change it, shift for the fine
        steps, double-click to return it to its default. The value it shows is the one the
        page last gave it, unless the user is dragging it. */
    class LevelBox : public juce::Component,
                     public juce::SettableTooltipClient
    {
    public:
        LevelBox();

        void setValue (float db);
        void setRange (float low, float high, float defaultDb);
        void setDimmed (bool shouldBeDimmed);

        /** Brackets a drag, so the host sees one gesture rather than a change per pixel. */
        std::function<void (bool begin)> onGesture;
        std::function<void (float db)> onChange;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        void setDragging (bool);

        float value = 0.0f, low = -30.0f, high = 6.0f, defaultValue = 0.0f;
        float lastY = 0.0f;
        bool dragging = false, dimmed = false;
    };

    //==========================================================================
    /** The toolbar's output trim: a label, a thin horizontal track filled from the centre,
        and the value. */
    class OutputFader : public juce::Component
    {
    public:
        OutputFader (juce::AudioProcessorValueTreeState&, const char* parameterID);

        void paint (juce::Graphics&) override;
        void resized() override;

        static constexpr int preferredWidth = 254;

    private:
        struct Track : juce::Slider
        {
            void paint (juce::Graphics&) override;
        };

        Track track;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        juce::Rectangle<float> labelArea, valueArea;
    };

    //==========================================================================
    /** A field holding a number with a letter in front and a unit behind: "W 78 CM". */
    class NumberField : public juce::Component,
                        public juce::SettableTooltipClient
    {
    public:
        NumberField (const juce::String& letter, const juce::String& unit);

        void setValue (float value, int decimals = 0);
        void setLocked (bool shouldBeLocked);

        std::function<void (float)> onCommit;

        void paint (juce::Graphics&) override;
        void resized() override;
        void lookAndFeelChanged() override { applyColours(); }

    private:
        void applyColours();

        juce::String letter, unit;
        juce::Label editor;
        bool locked = false;
    };

    //==========================================================================
    /** A button painted by its owner. For the ones whose face is a small layout of its
        own: the preset menu, the speaker model picker, the toolbar's two icons. */
    class PaintedButton : public juce::Button
    {
    public:
        using Painter = std::function<void (juce::Graphics&, juce::Rectangle<float>, bool hovered, bool down)>;

        explicit PaintedButton (const juce::String& name) : juce::Button (name) {}

        Painter painter;

        void paintButton (juce::Graphics& g, bool hovered, bool down) override
        {
            if (painter)
                painter (g, getLocalBounds().toFloat(), hovered, down);
        }
    };

    /** A down chevron, the design's 9 px one. */
    void drawChevron (juce::Graphics&, juce::Point<float> centre, juce::Colour);

    /** The fill of a choice: accent when selected, the control grey when not, both lifted
        under the pointer. */
    juce::Colour choiceFill (bool selected, bool hovered, bool down);
}

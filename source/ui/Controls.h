#pragma once

#include "Style.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

/**
    The page's small controls, each drawn the one way the design draws it: square corners, the
    accent for what is selected or being touched, and the greys for everything else.

    **Editable and information are drawn differently, and that is the point.** An editable value
    sits in a field -- a box with a rule round it -- so it is visibly something you can grab. A
    readout that cannot be changed is plain text with no box at all. Nothing is a box by accident.

    **Press state is never kept past its gesture.** A control is "held" from its mouse-down until
    its mouse-up, and a held control whose mouse-up never arrives (because it was hidden or moved
    under the pointer by the zoom) would stay lit until somebody clicked it again. So every control
    here clears its held and hovered state when it is hidden, disabled or left, and none of them
    takes keyboard focus, which is the other way a control stays lit after it has been used. The
    one thing that does is the editor a right-click opens over a number box to type a value, and
    because nothing round it takes the focus away, a `ClickAway` closes it on the next click.

    None of these owns a parameter's state. Choices and values are set from `refresh()` by the page
    and report an edit through a callback, so the page is the one place that writes to the processor.
*/
namespace Ui
{
    /** The box a value sits in. Its fill lifts under the pointer; its rule turns to the accent while
        the value is being changed or is switched on. Drawn inside `area`, which the caller has
        already inset by half a cell so that two fields are a cell's width apart. */
    void drawField (juce::Graphics&, juce::Rectangle<float> area, bool hovered, bool active, bool dimmed = false);

    //==========================================================================
    /** A row (or column) of buttons, one of which is selected. */
    class Segments : public juce::Component,
                     public juce::SettableTooltipClient
    {
    public:
        Segments();

        void setOptions (const juce::StringArray& labels);

        /** A short label in front of the buttons, in the faint mono: "DYN", "PORT". */
        void setPrefix (const juce::String& prefix, int width);

        /** Mono numerals rather than Inter capitals, and the height of either. */
        void setStyle (bool monoText, float textHeight);

        void setVertical (bool shouldBeVertical);

        /** -1 for none. */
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
        void visibilityChanged() override;
        void enablementChanged() override;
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
    /** While it exists, calls `onAway` after any click outside `owner` -- the end of a typed
        value. Clicking a control here takes no keyboard focus, so a text editor's own
        focus-lost never comes, and a value being typed would stay open under the next click. */
    struct ClickAway : juce::MouseListener
    {
        ClickAway (juce::Component& owner, std::function<void()> onAway);
        ~ClickAway() override;

        void mouseDown (const juce::MouseEvent&) override;

    private:
        juce::Component::SafePointer<juce::Component> owner;
        std::function<void()> onAway;
    };

    //==========================================================================
    /** A number you drag, Ableton-style. Drag up to raise it and down to lower it; shift makes
        the steps a tenth of the size; a right-click types a value; a double-click or alt-click
        returns it to its default.

        It is a field at rest, filled from the left up to its value -- from zero where the range
        runs either side of it -- in `phFill()`, as Ableton draws one: the box is what says the
        number can be changed, the fill how far along it is. The field's rule
        turns to the accent while a drag holds it, and the drag is bracketed by `onGesture` so the
        host sees one gesture rather than one per pixel. A drag that is cut off -- the box is hidden
        under the pointer -- ends its gesture as it clears, rather than leaving the host waiting for
        a release that is never coming. */
    class NumberBox : public juce::Component,
                      public juce::SettableTooltipClient
    {
    public:
        NumberBox();
        ~NumberBox() override;

        /** The range the value is held to, the value a double- or alt-click returns to, the number of
            decimals shown and rounded to, and an upper-case unit written after it. */
        void setRange (float low, float high, float defaultValue, int decimals, const juce::String& unit = {});

        /** The value the page last gave it. Ignored while a drag holds the box: a drag is the user's. */
        void setValue (float value);
        void setDimmed (bool shouldBeDimmed);
        void setJustification (juce::Justification);

        /** True while a drag holds the box: the only time its rule is the accent. */
        bool isDragging() const noexcept { return dragging; }

        std::function<void (float)> onChange;
        std::function<void (bool begin)> onGesture;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void visibilityChanged() override;
        void enablementChanged() override;
        void resized() override;

        /** Opens the field for a value to be typed, as a right-click does. Return or a click
            anywhere else keeps what was typed, Escape what was there. */
        void beginTyping();
        bool isTyping() const noexcept { return typing != nullptr; }

    private:
        void setDragging (bool);
        void endDrag();
        void endTyping (bool keep);
        void resetToDefault();
        void commit (float next);
        juce::String shownText() const;

        // Only there while a value is being typed.
        std::unique_ptr<juce::TextEditor> typing;
        std::unique_ptr<ClickAway> clickAway;

        float value = 0.0f, exact = 0.0f, low = -1.0f, high = 1.0f, defaultValue = 0.0f;
        int decimals = 1;
        juce::String unit;
        juce::Justification justification = juce::Justification::centred;
        float lastY = 0.0f;
        bool dragging = false, dimmed = false;
    };

    //==========================================================================
    /** A choice shown as its current name, with a small chevron, that opens a menu when it is
        clicked. The menu is the owner's: the button reports the click and the owner builds
        whatever it offers. A field like a number box, so it reads as a thing to change. */
    class Chooser : public juce::Button
    {
    public:
        explicit Chooser (const juce::String& name);

        void setText (const juce::String& newText);
        void setDimmed (bool shouldBeDimmed);

        void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

        /** A press that is cut off clears here, as the button is hidden, instead of staying down. */
        void visibilityChanged() override;
        void enablementChanged() override;

    private:
        juce::String label;
        bool dimmed = false;
    };

    //==========================================================================
    /** A switch drawn as a field: the glyph it is given ("ON", "Ø") in the field's ink, lit in the
        accent when it is on. There is no inner box, so the switch and the value cells in its row
        are the same kind of thing. */
    class Toggle : public juce::Button
    {
    public:
        explicit Toggle (const juce::String& name);

        void setGlyph (const juce::String& glyph);
        void setDimmed (bool shouldBeDimmed);

        void paintButton (juce::Graphics&, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

        void visibilityChanged() override;
        void enablementChanged() override;

    private:
        juce::String glyph;
        bool dimmed = false;
    };

    //==========================================================================
    /** The drawing the sheets share: a row's label and a cell's ground. */
    namespace Sheet
    {
        /** A row's label, in the tiny capitals the design writes labels in, left-aligned. */
        void drawLabel (juce::Graphics&, juce::Rectangle<float> area, const juce::String& label);

        /** A section's heading: small capitals over a rule. */
        void drawHeading (juce::Graphics&, juce::Rectangle<float> area, const juce::String& heading);

        /** A column's name in a heading's band (`band`, the heading's own area), over the field at
            `x` and `width`: centred on the same capitals as the heading, so the two read as one line. */
        void drawHint (juce::Graphics&, juce::Rectangle<float> band, float x, float width, const juce::String& hint);
    }

    //==========================================================================
    /** The page's mode switch, written as a breadcrumb: "ROOM  ›  CABINET". The current place is
        ink; the others are links in the label grey that underline under the pointer. Clicking a
        link moves the stage to it. */
    class Crumbs : public juce::Component
    {
    public:
        Crumbs();

        void setItems (const juce::StringArray& names);
        void setCurrent (int index);
        int getCurrent() const noexcept { return current; }

        std::function<void (int index)> onSelect;

        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void visibilityChanged() override;

    private:
        /** Where each name is drawn, in this component's own pixels. Measured once, and again when
            the names change, so the picture and the hit test cannot disagree. */
        juce::Array<juce::Rectangle<float>> layoutItems() const;
        int indexAt (juce::Point<float>) const;

        juce::StringArray names;
        int current = 0;
        int hovered = -1;
    };

    //==========================================================================
    /** A horizontal slider in the house's horizontal style: a thin track filled from its start to
        the value, and a thumb. A label is set on its left and a readout on its right, so a control
        reads as one line. Its value is in the parameter's own units, and a drag is bracketed by
        `onGesture` like every other edit here. */
    class BarSlider : public juce::Component,
                      public juce::SettableTooltipClient
    {
    public:
        explicit BarSlider (const juce::String& label);

        void setRange (float low, float high, float defaultValue);
        void setValue (float value);
        void setReadout (const juce::String& text);

        std::function<void (float)> onChange;
        std::function<void (bool begin)> onGesture;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void visibilityChanged() override;

    private:
        juce::Rectangle<float> trackArea() const;
        float valueAt (float x) const;
        void setDragging (bool);
        void commit (float next);

        juce::String labelText, readout;
        float value = 0.0f, exact = 0.0f, low = 0.0f, high = 1.0f, defaultValue = 0.0f;
        bool dragging = false;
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
    /** A field holding a number with a letter in front and a unit behind: "W 78 CM". A click
        types into it; Return or a click anywhere else keeps what was typed. */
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
        std::unique_ptr<ClickAway> clickAway;
        bool locked = false;
    };

    //==========================================================================
    /** A button painted by its owner. For the ones whose face is a small layout of its
        own: the preset menu, the speaker model picker, the toolbar's two icons. */
    class PaintedButton : public juce::Button
    {
    public:
        using Painter = std::function<void (juce::Graphics&, juce::Rectangle<float>, bool hovered, bool down)>;

        explicit PaintedButton (const juce::String& name) : juce::Button (name)
        {
            setWantsKeyboardFocus (false);
            setMouseClickGrabsKeyboardFocus (false);
        }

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

#include "Controls.h"

#include <cmath>

namespace Ui
{
    namespace
    {
        constexpr float corner = 2.0f;
        constexpr float gap = 2.0f;

        const juce::Colour selectedText { 0xffffffff };
    }

    juce::Colour choiceFill (bool selected, bool hovered, bool down)
    {
        return Theme::underPointer (selected ? Theme::accent() : Theme::phControl(), hovered, down);
    }

    void drawChevron (juce::Graphics& g, juce::Point<float> centre, juce::Colour colour)
    {
        juce::Path chevron;
        chevron.startNewSubPath (centre.translated (-2.7f, -1.35f));
        chevron.lineTo (centre.translated (0.0f, 1.35f));
        chevron.lineTo (centre.translated (2.7f, -1.35f));

        g.setColour (colour);
        g.strokePath (chevron, juce::PathStrokeType (1.35f));
    }

    //==========================================================================
    void Segments::setOptions (const juce::StringArray& labels)
    {
        options = labels;
        repaint();
    }

    void Segments::setPrefix (const juce::String& prefix, int width)
    {
        prefixText = prefix;
        prefixWidth = width;
        repaint();
    }

    void Segments::setStyle (bool monoText, float textHeight)
    {
        mono = monoText;
        height = textHeight;
        repaint();
    }

    void Segments::setVertical (bool shouldBeVertical)
    {
        vertical = shouldBeVertical;
        repaint();
    }

    void Segments::setSelected (int index)
    {
        if (index != selected)
        {
            selected = index;
            repaint();
        }
    }

    void Segments::setLocked (bool shouldBeLocked)
    {
        if (locked != shouldBeLocked)
        {
            locked = shouldBeLocked;
            setMouseCursor (locked ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
            repaint();
        }
    }

    juce::Rectangle<float> Segments::buttonBounds (int index) const
    {
        auto area = getLocalBounds().toFloat();
        area.removeFromLeft ((float) prefixWidth);

        const auto n = (float) juce::jmax (1, options.size());

        if (vertical)
        {
            const auto h = (area.getHeight() - gap * (n - 1.0f)) / n;
            return { area.getX(), area.getY() + (float) index * (h + gap), area.getWidth(), h };
        }

        const auto w = (area.getWidth() - gap * (n - 1.0f)) / n;
        return { area.getX() + (float) index * (w + gap), area.getY(), w, area.getHeight() };
    }

    int Segments::indexAt (juce::Point<float> p) const
    {
        for (int i = 0; i < options.size(); ++i)
            if (buttonBounds (i).contains (p))
                return i;

        return -1;
    }

    void Segments::paint (juce::Graphics& g)
    {
        if (locked)
            g.beginTransparencyLayer (0.35f);

        if (prefixWidth > 0)
            text (g, prefixText, getLocalBounds().toFloat().withWidth ((float) prefixWidth),
                  Ui::mono (9.0f), Theme::phFaint());

        for (int i = 0; i < options.size(); ++i)
        {
            const auto area = buttonBounds (i);
            const auto isSelected = i == selected;
            const auto isHovered = ! locked && i == hovered;

            auto fill = choiceFill (isSelected, isHovered, ! locked && i == pressed);

            // Locked and selected: the grey a step up from the control, because the accent
            // says "you chose this" and nobody did.
            if (locked && isSelected)
                fill = Theme::phControl().brighter (0.25f);

            g.setColour (fill);
            g.fillRoundedRectangle (area, corner);

            const auto font = mono ? Ui::mono (height)
                                   : (isSelected ? heavy (height) : bold (height));
            const auto colour = isSelected ? (locked ? Theme::phInk() : selectedText) : Theme::phDim();

            text (g, options[i], area, font, colour, juce::Justification::centred);
        }

        if (locked)
            g.endTransparencyLayer();
    }

    void Segments::mouseMove (const juce::MouseEvent& e)
    {
        const auto index = indexAt (e.position);

        if (index != hovered)
        {
            hovered = index;
            repaint();
        }
    }

    void Segments::mouseExit (const juce::MouseEvent&)
    {
        hovered = -1;
        repaint();
    }

    void Segments::mouseDown (const juce::MouseEvent& e)
    {
        if (locked)
            return;

        pressed = indexAt (e.position);
        repaint();
    }

    void Segments::mouseUp (const juce::MouseEvent& e)
    {
        const auto index = indexAt (e.position);
        const auto clicked = ! locked && index >= 0 && index == pressed;
        pressed = -1;
        repaint();

        if (clicked && onSelect)
            onSelect (index);
    }

    juce::String Segments::getTooltip()
    {
        if (hovered >= 0 && hovered < optionTips.size() && optionTips[hovered].isNotEmpty())
            return optionTips[hovered];

        return SettableTooltipClient::getTooltip();
    }

    //==========================================================================
    void CompactDial::bind (juce::AudioProcessorValueTreeState& state, const char* parameterID,
                            const juce::String& displayName, std::function<juce::String (float)> textFor)
    {
        // The attachment goes before the parameter it points at, so nothing is ever attached
        // to a parameter that has been let go of.
        attachment.reset();

        boundID = parameterID;
        name = displayName;
        format = std::move (textFor);
        parameter = state.getParameter (parameterID);
        jassert (parameter != nullptr);

        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                             juce::MathConstants<float>::pi * 2.75f, true);
        setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);

        setDoubleClickReturnValue (true, parameter->convertFrom0to1 (parameter->getDefaultValue()));
        setTitle (displayName);
        setTooltip (displayName);

        attachment = std::make_unique<juce::SliderParameterAttachment> (*parameter, *this);
        repaint();
    }

    void CompactDial::paint (juce::Graphics& g)
    {
        // Unbound until the page first chooses what it shows; nothing to draw before then.
        if (parameter == nullptr)
            return;

        const auto bounds = getLocalBounds().toFloat();
        const auto hovered = isMouseOverOrDragging();

        g.setColour (Theme::underPointer (Theme::phTile(), hovered, isMouseButtonDown()));
        g.fillRoundedRectangle (bounds, 2.0f);

        // Dial, name and value as one column, centred in the tile.
        constexpr float dialSize = 30.0f, nameHeight = 8.0f, valueHeight = 13.0f;
        const auto column = dialSize + 1.0f + nameHeight + 1.0f + valueHeight;
        auto y = bounds.getCentreY() - column * 0.5f;

        const auto dial = juce::Rectangle<float> (dialSize, dialSize).withCentre ({ bounds.getCentreX(), y + dialSize * 0.5f });
        y += dialSize + 1.0f;

        // The design's dial is drawn at 61 units across, its arc at a radius of 24.55
        // with a stroke of 6, and the pointer a stroke of 4 reaching 17.8 from the middle.
        const auto unit = dialSize / 61.0f;
        const auto centre = dial.getCentre();
        const auto radius = 24.55f * unit;

        const auto rotary = getRotaryParameters();
        const auto proportion = (float) valueToProportionOfLength (getValue());
        const auto angle = rotary.startAngleRadians + proportion * (rotary.endAngleRadians - rotary.startAngleRadians);

        // A control whose range spans zero fills from zero, the way the design draws
        // the offsets, the angle and the drive: nothing lit is "at rest".
        const auto& range = parameter->getNormalisableRange();
        const auto origin = (range.start < 0.0f && range.end > 0.0f)
                              ? (float) valueToProportionOfLength (0.0)
                              : 0.0f;
        const auto originAngle = rotary.startAngleRadians + origin * (rotary.endAngleRadians - rotary.startAngleRadians);

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                             rotary.startAngleRadians, rotary.endAngleRadians, true);
        g.setColour (Theme::phTrack());
        g.strokePath (track, juce::PathStrokeType (6.0f * unit));

        if (std::abs (angle - originAngle) > 0.01f)
        {
            juce::Path fill;
            fill.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                                juce::jmin (originAngle, angle), juce::jmax (originAngle, angle), true);
            g.setColour (Theme::accent());
            g.strokePath (fill, juce::PathStrokeType (6.0f * unit));
        }

        const auto reach = 17.8f * unit;
        g.setColour (Theme::phInk());
        g.drawLine ({ centre, centre.getPointOnCircumference (reach, angle) }, 4.0f * unit);

        text (g, name, { bounds.getX(), y, bounds.getWidth(), nameHeight },
              spaced (bold (7.5f), 1.0f), Theme::phLabel(), juce::Justification::centred);
        y += nameHeight + 1.0f;

        const auto value = (float) getValue();
        const auto shown = format ? format (value) : parameter->getCurrentValueAsText();
        text (g, shown, { bounds.getX(), y, bounds.getWidth(), valueHeight },
              mono (10.5f), Theme::phInk(), juce::Justification::centred);
    }

    //==========================================================================
    OutputFader::OutputFader (juce::AudioProcessorValueTreeState& state, const char* parameterID)
    {
        auto& parameter = *state.getParameter (parameterID);

        track.setSliderStyle (juce::Slider::LinearHorizontal);
        track.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        track.setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue()));
        track.setTitle ("Output");
        track.setTooltip ("Output trim. Double-click for 0 dB.");
        track.onValueChange = [this] { repaint(); };
        addAndMakeVisible (track);

        attachment = std::make_unique<juce::SliderParameterAttachment> (parameter, track);
    }

    void OutputFader::resized()
    {
        auto area = getLocalBounds().toFloat();
        labelArea = area.removeFromLeft (50.0f);
        area.removeFromLeft (10.0f);
        valueArea = area.removeFromRight (44.0f);
        area.removeFromRight (10.0f);
        track.setBounds (area.toNearestInt());
    }

    void OutputFader::paint (juce::Graphics& g)
    {
        text (g, "OUTPUT", labelArea, spaced (bold (9.0f), 1.2f), Theme::phLabel(), juce::Justification::centredRight);

        const auto value = track.getValue();
        text (g, juce::String (value, 1) + " dB", valueArea, mono (11.0f), Theme::phInk());
    }

    void OutputFader::Track::paint (juce::Graphics& g)
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto bar = bounds.withSizeKeepingCentre (bounds.getWidth(), 4.0f);

        g.setColour (Theme::underPointer (Theme::phControl(), isMouseOverOrDragging(), false));
        g.fillRect (bar);

        const auto x = bounds.getX() + (float) valueToProportionOfLength (getValue()) * bounds.getWidth();
        const auto zero = bounds.getX() + (float) valueToProportionOfLength (0.0) * bounds.getWidth();

        g.setColour (Theme::accent());
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (x, zero), bar.getY(),
                                                                juce::jmax (x, zero), bar.getBottom()));

        g.setColour (Theme::phInk());
        g.fillRect (juce::Rectangle<float> (2.0f, 18.0f).withCentre ({ juce::jlimit (1.0f, bounds.getRight() - 1.0f, x),
                                                                      bounds.getCentreY() }));
    }

    //==========================================================================
    NumberField::NumberField (const juce::String& letterText, const juce::String& unitText)
        : letter (letterText), unit (unitText)
    {
        editor.setEditable (true, true, false);
        editor.setJustificationType (juce::Justification::centredRight);
        editor.setFont (mono (13.0f));
        editor.setTitle (letterText);
        editor.onTextChange = [this]
        {
            const auto value = editor.getText().getFloatValue();

            if (onCommit && std::isfinite (value) && value > 0.0f)
                onCommit (value);
        };

        addAndMakeVisible (editor);
        applyColours();
    }

    void NumberField::applyColours()
    {
        editor.setColour (juce::Label::textColourId, Theme::phInk());
        editor.setColour (juce::Label::textWhenEditingColourId, Theme::phInk());
        editor.setColour (juce::Label::backgroundWhenEditingColourId, Theme::phTile());
        editor.setColour (juce::Label::outlineWhenEditingColourId, Theme::accent());
        editor.setColour (juce::TextEditor::highlightColourId, Theme::accent().withAlpha (0.4f));
        editor.setColour (juce::TextEditor::textColourId, Theme::phInk());
        editor.setColour (juce::CaretComponent::caretColourId, Theme::accent());
    }

    void NumberField::setValue (float value, int decimals)
    {
        if (! editor.isBeingEdited())
            editor.setText (juce::String (value, decimals), juce::dontSendNotification);
    }

    void NumberField::setLocked (bool shouldBeLocked)
    {
        locked = shouldBeLocked;
        editor.setEditable (! locked, ! locked, false);
        repaint();
    }

    void NumberField::resized()
    {
        auto area = getLocalBounds().reduced (10, 0);
        area.removeFromLeft (14);
        area.removeFromRight (20);
        editor.setBounds (area);
    }

    void NumberField::paint (juce::Graphics& g)
    {
        const auto bounds = getLocalBounds().toFloat();

        g.setColour (Theme::underPointer (Theme::phControl(), ! locked && isMouseOver (true), false));
        g.fillRoundedRectangle (bounds, 2.0f);

        auto inner = bounds.reduced (10.0f, 0.0f);
        text (g, letter, inner.removeFromLeft (14.0f), mono (9.0f), Theme::phLabel());
        text (g, unit, inner.removeFromRight (18.0f), mono (8.5f), Theme::phLabel(), juce::Justification::centredRight);
    }
    //==========================================================================
    LevelBox::LevelBox()
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setTitle ("Level");
        setTooltip ("Drag up or down. Shift for fine steps. Double-click for 0 dB.");
    }

    void LevelBox::setValue (float db)
    {
        // A drag is the user's; the page's value is only what the model says between drags.
        if (! dragging)
            value = db;

        repaint();
    }

    void LevelBox::setRange (float newLow, float newHigh, float newDefault)
    {
        low = newLow;
        high = newHigh;
        defaultValue = newDefault;
    }

    void LevelBox::setDimmed (bool shouldBeDimmed)
    {
        if (dimmed != shouldBeDimmed)
        {
            dimmed = shouldBeDimmed;
            repaint();
        }
    }

    void LevelBox::setDragging (bool shouldDrag)
    {
        if (dragging != shouldDrag)
        {
            dragging = shouldDrag;
            repaint();
        }
    }

    void LevelBox::paint (juce::Graphics& g)
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto hovered = isMouseOver (true);

        g.setColour (Theme::underPointer (Theme::phControl(), hovered, dragging));
        g.fillRoundedRectangle (bounds, 2.0f);

        if (dragging)
        {
            g.setColour (Theme::accent());
            g.drawRoundedRectangle (bounds.reduced (0.5f), 2.0f, 1.0f);
        }

        // A level within a tenth of a decibel of nothing is nothing, and is not "-0.0".
        const auto shown = std::abs (value) < 0.05f ? 0.0f : value;
        const auto ink = dimmed ? Theme::phFaint() : Theme::phInk();
        text (g, juce::String (shown, 1) + " DB", bounds.reduced (6.0f, 0.0f), mono (9.0f), ink,
              juce::Justification::centredRight);
    }

    void LevelBox::mouseDown (const juce::MouseEvent& e)
    {
        lastY = e.position.y;
        setDragging (true);

        if (onGesture)
            onGesture (true);
    }

    void LevelBox::mouseDrag (const juce::MouseEvent& e)
    {
        // A pixel moves about a third of a decibel, so the whole range is a hand's travel;
        // shift makes a pixel a tenth of that, for the last few tenths.
        constexpr float decibelsPerPixel = 0.36f;
        const auto fine = e.mods.isShiftDown() ? 0.1f : 1.0f;

        value += (lastY - e.position.y) * decibelsPerPixel * fine;
        value = juce::jlimit (low, high, std::round (value * 10.0f) / 10.0f);
        lastY = e.position.y;

        repaint();

        if (onChange)
            onChange (value);
    }

    void LevelBox::mouseUp (const juce::MouseEvent&)
    {
        setDragging (false);

        if (onGesture)
            onGesture (false);
    }

    void LevelBox::mouseDoubleClick (const juce::MouseEvent&)
    {
        value = defaultValue;
        repaint();

        if (onGesture)
            onGesture (true);

        if (onChange)
            onChange (value);

        if (onGesture)
            onGesture (false);
    }
}

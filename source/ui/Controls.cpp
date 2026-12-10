#include "Controls.h"

#include <cmath>

namespace Ui
{
    namespace
    {

        /** The gap between the buttons of a segmented row. */
        constexpr float gap = 2.0f;

        /** The ink of a selected segment: the accent is the fill, so the words are white. */
        const juce::Colour selectedText { 0xffffffff };

        /** The gap either side of a breadcrumb's separator. */
        constexpr float crumbGap = 8.0f;

        /** How far the pointer is held to the field's text on each side. */
        constexpr float textInset = 6.0f;
    }

    void drawField (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool active, bool dimmed)
    {
        juce::ignoreUnused (dimmed);

        // A field is a flat box: the fill lifts under the pointer and the rule says it can be
        // changed. A square, so there is no corner to round and nothing to shadow.
        g.setColour (Theme::underPointer (Theme::phControl(), hovered, active));
        g.fillRect (area);

        g.setColour (active ? Theme::accent() : Theme::phRule());
        g.drawRect (area.reduced (0.5f), 1.0f);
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

    juce::Colour choiceFill (bool selected, bool hovered, bool down)
    {
        return Theme::underPointer (selected ? Theme::accent() : Theme::phControl(), hovered, down);
    }

    //==========================================================================
    Segments::Segments()
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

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
            g.fillRect (area);

            // The selected one a step heavier than the rest, not two: its fill already says it is chosen.
            const auto font = mono ? Ui::mono (height)
                                   : (isSelected ? bold (height) : medium (height));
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

    void Segments::mouseExit (const juce::MouseEvent& e)
    {
        hovered = -1;

        // A press is the mouse's until it is released, and JUCE keeps delivering the release to
        // this component even outside it; so a press survives leaving only when no button is down.
        if (! e.mods.isAnyMouseButtonDown())
            pressed = -1;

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

    void Segments::visibilityChanged()
    {
        // Hidden under the pointer, the release never comes: nothing it was doing may outlive it.
        if (! isVisible())
        {
            hovered = -1;
            pressed = -1;
        }

        repaint();
    }

    void Segments::enablementChanged()
    {
        if (! isEnabled())
        {
            hovered = -1;
            pressed = -1;
        }

        repaint();
    }

    juce::String Segments::getTooltip()
    {
        if (hovered >= 0 && hovered < optionTips.size() && optionTips[hovered].isNotEmpty())
            return optionTips[hovered];

        return SettableTooltipClient::getTooltip();
    }

    //==========================================================================
    ClickAway::ClickAway (juce::Component& c, std::function<void()> callback)
        : owner (&c), onAway (std::move (callback))
    {
        juce::Desktop::getInstance().addGlobalMouseListener (this);
    }

    ClickAway::~ClickAway()
    {
        juce::Desktop::getInstance().removeGlobalMouseListener (this);
    }

    void ClickAway::mouseDown (const juce::MouseEvent& e)
    {
        // A click in the owner is editing -- the click that opened it reaches here too -- and
        // anywhere else is away. Called after this click has been delivered, so nothing is
        // taken away from under the desktop, and only if the owner is still there.
        if (owner == nullptr || e.eventComponent == owner.getComponent() || owner->isParentOf (e.eventComponent))
            return;

        juce::MessageManager::callAsync ([safe = owner, callback = onAway]
        {
            if (safe != nullptr && callback != nullptr)
                callback();
        });
    }

    //==========================================================================
    NumberBox::NumberBox()
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setTitle ("Value");
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    NumberBox::~NumberBox()
    {
        clickAway.reset();
        endDrag();
    }

    void NumberBox::setRange (float newLow, float newHigh, float newDefault, int newDecimals, const juce::String& newUnit)
    {
        low = newLow;
        high = newHigh;
        defaultValue = newDefault;
        decimals = juce::jmax (0, newDecimals);
        unit = newUnit;
        repaint();
    }

    void NumberBox::setValue (float next)
    {
        // A drag is the user's; between drags the number is whatever the model says.
        if (dragging)
            return;

        if (! juce::exactlyEqual (value, next))
        {
            value = next;
            exact = next;
            repaint();
        }
    }

    void NumberBox::setDimmed (bool shouldBeDimmed)
    {
        if (dimmed != shouldBeDimmed)
        {
            dimmed = shouldBeDimmed;
            repaint();
        }
    }

    void NumberBox::setJustification (juce::Justification newJustification)
    {
        justification = newJustification;
        repaint();
    }

    void NumberBox::setDragging (bool shouldDrag)
    {
        if (dragging != shouldDrag)
        {
            dragging = shouldDrag;
            repaint();
        }
    }

    void NumberBox::endDrag()
    {
        // The gesture the host was told about is closed here, as well as the box's own state,
        // so a drag that is cut off cannot leave the host thinking the parameter is still moving.
        if (! dragging)
            return;

        setDragging (false);

        if (onGesture)
            onGesture (false);
    }

    void NumberBox::commit (float next)
    {
        // The unrounded value is what the drag moves; the rounded one is what is shown and
        // sent. Rounding the drag itself would throw away every shift-step smaller than a
        // tenth, so a fine drag would never move.
        exact = juce::jlimit (low, high, next);

        const auto scale = std::pow (10.0f, (float) decimals);
        const auto rounded = std::round (exact * scale) / scale;

        if (! juce::exactlyEqual (rounded, value))
        {
            value = rounded;
            repaint();

            if (onChange)
                onChange (value);
        }
    }

    juce::String NumberBox::shownText() const
    {
        const auto scale = std::pow (10.0f, (float) decimals);
        auto shown = std::round (value * scale) / scale;

        // A value within half a step of nothing is nothing, and is not "-0.0".
        if (std::abs (shown) < 0.5f / scale)
            shown = 0.0f;

        auto result = juce::String (shown, decimals);

        if (unit.isNotEmpty())
            result += " " + unit;

        return result;
    }

    void NumberBox::paint (juce::Graphics& g)
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto hovered = isEnabled() && isMouseOver (true);
        drawField (g, bounds, hovered, dragging, dimmed);

        // The value as a bar, as Ableton draws one: from the left, or from zero where the range
        // runs either side of it, so a cut and a boost grow away from the middle.
        if (high > low)
        {
            const auto proportionOf = [this] (float v) { return juce::jlimit (0.0f, 1.0f, (v - low) / (high - low)); };
            const auto origin = low < 0.0f && high > 0.0f ? proportionOf (0.0f) : 0.0f;
            const auto proportion = proportionOf (value);

            const auto inner = bounds.reduced (1.0f);
            const auto x0 = inner.getX() + inner.getWidth() * juce::jmin (origin, proportion);
            const auto x1 = inner.getX() + inner.getWidth() * juce::jmax (origin, proportion);

            const auto fill = Theme::phFill();
            g.setColour (dimmed ? fill.withMultipliedAlpha (0.5f) : Theme::underPointer (fill, hovered, dragging));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x0, inner.getY(), x1, inner.getBottom()));
        }

        // While a value is typed, the editor over the field says it instead.
        if (typing == nullptr)
        {
            const auto ink = dimmed ? Theme::phFaint() : Theme::phInk();
            text (g, shownText(), bounds.reduced (textInset, 0.0f), mono (9.5f), ink, justification);
        }
    }

    void NumberBox::mouseDown (const juce::MouseEvent& e)
    {
        // A right-click types a value; it is what a field offers when asked.
        if (e.mods.isPopupMenu())
        {
            beginTyping();
            return;
        }

        // Alt-click puts the value back to its default, as it does in Ableton.
        if (e.mods.isAltDown())
        {
            resetToDefault();
            return;
        }

        lastY = e.position.y;
        setDragging (true);

        if (onGesture)
            onGesture (true);
    }

    void NumberBox::mouseDrag (const juce::MouseEvent& e)
    {
        // Only a drag that began as one: a right-click or an alt-click did not start it.
        if (! dragging)
            return;

        // A pixel moves the value by a sixtieth of its range, so a full sweep is a hand's
        // travel; shift makes a pixel a tenth of that for the last decimal places.
        const auto fine = e.mods.isShiftDown() ? 0.1f : 1.0f;
        const auto perPixel = (high - low) / 160.0f * fine;

        const auto next = exact + (lastY - e.position.y) * perPixel;
        lastY = e.position.y;
        commit (next);
    }

    void NumberBox::mouseUp (const juce::MouseEvent&)
    {
        endDrag();
    }

    void NumberBox::mouseExit (const juce::MouseEvent& e)
    {
        // Leaving while nothing is held is the end of the hover, and a hover is all there is to
        // clear. A drag that leaves is still the user's, and ends at its release.
        if (! e.mods.isAnyMouseButtonDown())
            endDrag();

        repaint();
    }

    void NumberBox::mouseDoubleClick (const juce::MouseEvent& e)
    {
        if (! e.mods.isPopupMenu())
            resetToDefault();
    }

    void NumberBox::resetToDefault()
    {
        // The press that came before it opened a gesture of its own; close it first, so the
        // reset is one gesture and not one inside another.
        endDrag();

        if (onGesture)
            onGesture (true);

        commit (defaultValue);

        if (onGesture)
            onGesture (false);
    }

    void NumberBox::beginTyping()
    {
        if (typing != nullptr || ! isEnabled())
            return;

        endDrag();

        typing = std::make_unique<juce::TextEditor> (getTitle());
        auto& editor = *typing;

        // Read at the moment it opens: it lives only as long as the typing does.
        editor.setFont (mono (9.5f));
        editor.setJustification (justification);
        editor.setIndents (0, 0);
        editor.setBorder ({});
        editor.setColour (juce::TextEditor::backgroundColourId, Theme::phTile());
        editor.setColour (juce::TextEditor::textColourId, Theme::phInk());
        editor.setColour (juce::TextEditor::highlightColourId, Theme::accent().withAlpha (0.4f));
        editor.setColour (juce::TextEditor::highlightedTextColourId, Theme::phInk());
        editor.setColour (juce::TextEditor::outlineColourId, Theme::accent());
        editor.setColour (juce::TextEditor::focusedOutlineColourId, Theme::accent());
        editor.setColour (juce::CaretComponent::caretColourId, Theme::accent());

        // The number alone, so typing over it does not have to step round a unit.
        auto number = shownText();
        if (unit.isNotEmpty())
            number = number.dropLastCharacters (unit.length() + 1);

        editor.setText (number, false);
        editor.selectAll();

        // Return keeps what was typed, Escape what was there; clicking away keeps it, as a
        // host's own fields do.
        editor.onReturnKey = [this] { endTyping (true); };
        editor.onEscapeKey = [this] { endTyping (false); };
        editor.onFocusLost = [this] { endTyping (true); };

        addAndMakeVisible (editor);
        clickAway = std::make_unique<ClickAway> (*this, [this] { endTyping (true); });
        resized();

        if (isShowing())
            editor.grabKeyboardFocus();

        repaint();
    }

    void NumberBox::endTyping (bool keep)
    {
        if (typing == nullptr)
            return;

        // Taken out of the member first: losing focus as it goes would end it a second time.
        auto editor = std::move (typing);
        const auto typed = editor->getText().trim();

        // A number, whatever unit follows it ("-12", "+3 dB", "78cm"), and the range has the last
        // word. Text with no number in it is not a value, and leaves the one there alone.
        if (keep && typed.containsAnyOf ("0123456789"))
        {
            const auto number = typed.substring (juce::jmax (0, typed.indexOfAnyOf ("+-.0123456789"))).getFloatValue();

            if (std::isfinite (number))
            {
                if (onGesture)
                    onGesture (true);

                exact = value;
                commit (number);

                if (onGesture)
                    onGesture (false);
            }
        }

        clickAway.reset();
        removeChildComponent (editor.get());

        // Deleted once this call has unwound: the editor may be inside its own key handler.
        juce::MessageManager::callAsync ([doomed = std::shared_ptr<juce::TextEditor> (editor.release())] {});
        repaint();
    }

    void NumberBox::resized()
    {
        if (typing != nullptr)
            typing->setBounds (getLocalBounds());
    }

    void NumberBox::visibilityChanged()
    {
        if (! isVisible())
        {
            endDrag();
            endTyping (false);
        }

        repaint();
    }

    void NumberBox::enablementChanged()
    {
        if (! isEnabled())
        {
            endDrag();
            endTyping (false);
        }

        repaint();
    }

    //==========================================================================
    Chooser::Chooser (const juce::String& name) : juce::Button (name)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void Chooser::setText (const juce::String& newText)
    {
        if (label != newText)
        {
            label = newText;
            repaint();
        }
    }

    void Chooser::setDimmed (bool shouldBeDimmed)
    {
        if (dimmed != shouldBeDimmed)
        {
            dimmed = shouldBeDimmed;
            repaint();
        }
    }

    void Chooser::paintButton (juce::Graphics& g, bool hovered, bool down)
    {
        const auto bounds = getLocalBounds().toFloat();

        // Held, the field takes the accent while the press lasts; the menu it opens is the
        // owner's, and it is a field at rest like every other value on the page.
        drawField (g, bounds, hovered, down, dimmed);

        const auto ink = dimmed ? Theme::phFaint() : Theme::phInk();
        Ui::text (g, label, bounds.withTrimmedLeft (textInset).withTrimmedRight (18.0f), medium (8.5f), ink);
        drawChevron (g, { bounds.getRight() - 10.0f, bounds.getCentreY() }, dimmed ? Theme::phFaint() : Theme::phDim());
    }

    void Chooser::visibilityChanged()
    {
        // A press cut off by the zoom would leave the field held with nothing to release it.
        if (! isVisible())
            setState (juce::Button::buttonNormal);

        repaint();
    }

    void Chooser::enablementChanged()
    {
        if (! isEnabled())
            setState (juce::Button::buttonNormal);

        repaint();
    }

    //==========================================================================
    Toggle::Toggle (const juce::String& name) : juce::Button (name)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void Toggle::setGlyph (const juce::String& newGlyph)
    {
        if (glyph != newGlyph)
        {
            glyph = newGlyph;
            repaint();
        }
    }

    void Toggle::setDimmed (bool shouldBeDimmed)
    {
        if (dimmed != shouldBeDimmed)
        {
            dimmed = shouldBeDimmed;
            repaint();
        }
    }

    void Toggle::paintButton (juce::Graphics& g, bool hovered, bool down)
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto lit = getToggleState();

        // Lit is the accent: on the glyph and on the box's rule. The box stays, so the switch
        // is a cell like the values beside it; the glyph is the only thing that changes.
        drawField (g, bounds, hovered, lit, dimmed);

        if (glyph.isNotEmpty())
        {
            const auto ink = lit ? Theme::accent() : (dimmed ? Theme::phFaint() : Theme::phDim());
            Ui::text (g, glyph, bounds, medium (9.0f), ink, juce::Justification::centred);
        }

        juce::ignoreUnused (down);
    }

    void Toggle::visibilityChanged()
    {
        if (! isVisible())
            setState (juce::Button::buttonNormal);

        repaint();
    }

    void Toggle::enablementChanged()
    {
        if (! isEnabled())
            setState (juce::Button::buttonNormal);

        repaint();
    }

    //==========================================================================
    namespace Sheet
    {
        void drawLabel (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& label)
        {
            text (g, label, area, spaced (medium (7.5f), 1.0f), Theme::phLabel());
        }

        void drawHint (juce::Graphics& g, juce::Rectangle<float> band, float x, float width, const juce::String& hint)
        {
            textOnCaps (g, hint, { x, band.getY(), width, band.getHeight() - 1.0f }, spaced (medium (8.0f), 1.0f), Theme::phFaint(),
                        juce::Justification::centred);
        }

        void drawHeading (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& heading)
        {
            // A heading takes its own band and a rule under it: the rule is what separates one group
            // of rows from the next, so the groups need no gap between them.
            // On its capitals, in the band above the rule, so a column's name set in the same band
            // (`drawHint`) sits on the same line.
            textOnCaps (g, heading, area.withTrimmedBottom (1.0f), spaced (medium (8.0f), 1.2f), Theme::phLabel());

            g.setColour (Theme::phRule());
            g.fillRect (juce::Rectangle<float> (area.getX(), area.getBottom() - 1.0f, area.getWidth(), 1.0f));
        }
    }

    //==========================================================================
    Crumbs::Crumbs()
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void Crumbs::setItems (const juce::StringArray& newNames)
    {
        names = newNames;
        repaint();
    }

    void Crumbs::setCurrent (int index)
    {
        if (index != current)
        {
            current = index;
            repaint();
        }
    }

    juce::Array<juce::Rectangle<float>> Crumbs::layoutItems() const
    {
        const auto font = spaced (medium (9.5f), 1.2f);

        // Between two names, a gap either side of a one-pixel rule.
        const auto step = 1.0f + 2.0f * crumbGap;

        // Right-aligned: the breadcrumb sits at the end of the title row it belongs to.
        auto total = 0.0f;

        for (int i = 0; i < names.size(); ++i)
            total += juce::GlyphArrangement::getStringWidth (font, names[i].toUpperCase()) + (i > 0 ? step : 0.0f);

        juce::Array<juce::Rectangle<float>> rects;
        auto x = (float) getWidth() - total;

        for (int i = 0; i < names.size(); ++i)
        {
            const auto w = juce::GlyphArrangement::getStringWidth (font, names[i].toUpperCase());

            if (i > 0)
                x += step;

            rects.add ({ x, 0.0f, w, (float) getHeight() });
            x += w;
        }

        return rects;
    }

    int Crumbs::indexAt (juce::Point<float> p) const
    {
        const auto rects = layoutItems();

        for (int i = 0; i < rects.size(); ++i)
            if (rects.getReference (i).expanded (4.0f, 0.0f).contains (p))
                return i;

        return -1;
    }

    void Crumbs::paint (juce::Graphics& g)
    {
        const auto font = spaced (medium (9.5f), 1.2f);
        const auto rects = layoutItems();

        for (int i = 0; i < rects.size(); ++i)
        {
            const auto area = rects.getReference (i);
            const auto isCurrent = i == current;

            // Centred on the capitals, as the section's title beside it is, so the two sit level.
            textOnCaps (g, names[i].toUpperCase(), area, font, isCurrent ? Theme::phInk() : Theme::phLabel());

            const auto caps = capHeight (font);

            // The link under the pointer is underlined, just under the capitals; the place you are at
            // is not a link.
            if (! isCurrent && i == hovered)
            {
                g.setColour (Theme::phLabel());
                g.fillRect (juce::Rectangle<float> (area.getX(), area.getCentreY() + 0.5f * caps + 2.5f, area.getWidth(), 1.0f));
            }

            // The separator: a hairline the height of the capitals, half way between the two names.
            if (i > 0)
            {
                const auto x = std::floor (0.5f * (rects.getReference (i - 1).getRight() + area.getX()));
                g.setColour (Theme::phFaint());
                g.fillRect (juce::Rectangle<float> (x, area.getCentreY() - 0.5f * caps, 1.0f, caps));
            }
        }
    }

    void Crumbs::mouseMove (const juce::MouseEvent& e)
    {
        const auto index = indexAt (e.position);
        const auto link = index >= 0 && index != current;

        setMouseCursor (link ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);

        if (index != hovered)
        {
            hovered = index;
            repaint();
        }
    }

    void Crumbs::mouseExit (const juce::MouseEvent&)
    {
        hovered = -1;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        repaint();
    }

    void Crumbs::mouseUp (const juce::MouseEvent& e)
    {
        const auto index = indexAt (e.position);

        if (index >= 0 && index != current && onSelect)
            onSelect (index);
    }

    void Crumbs::visibilityChanged()
    {
        if (! isVisible())
            hovered = -1;

        repaint();
    }

    //==========================================================================
    BarSlider::BarSlider (const juce::String& label) : labelText (label)
    {
        setTitle (label);
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    void BarSlider::setRange (float newLow, float newHigh, float newDefault)
    {
        low = newLow;
        high = newHigh;
        defaultValue = newDefault;
    }

    void BarSlider::setValue (float next)
    {
        if (dragging)
            return;

        if (! juce::exactlyEqual (value, next))
        {
            value = next;
            exact = next;
            repaint();
        }
    }

    void BarSlider::setReadout (const juce::String& next)
    {
        if (readout != next)
        {
            readout = next;
            repaint();
        }
    }

    juce::Rectangle<float> BarSlider::trackArea() const
    {
        const auto bounds = getLocalBounds().toFloat().reduced ((float) Space::inner, 0.0f);
        const auto labelWidth = juce::GlyphArrangement::getStringWidth (spaced (medium (7.5f), 1.0f), labelText);
        const auto readoutWidth = juce::GlyphArrangement::getStringWidth (mono (9.5f), readout);

        const auto left = bounds.getX() + labelWidth + 12.0f;
        const auto right = bounds.getRight() - readoutWidth - 12.0f;

        return { left, bounds.getCentreY() - 6.0f, juce::jmax (1.0f, right - left), 12.0f };
    }

    float BarSlider::valueAt (float x) const
    {
        const auto track = trackArea();
        const auto proportion = juce::jlimit (0.0f, 1.0f, (x - track.getX()) / track.getWidth());
        return low + proportion * (high - low);
    }

    void BarSlider::setDragging (bool shouldDrag)
    {
        if (dragging != shouldDrag)
        {
            dragging = shouldDrag;
            repaint();
        }
    }

    void BarSlider::commit (float next)
    {
        exact = juce::jlimit (low, high, next);

        if (! juce::exactlyEqual (exact, value))
        {
            value = exact;
            repaint();

            if (onChange)
                onChange (value);
        }
    }

    void BarSlider::paint (juce::Graphics& g)
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto bar = bounds.reduced ((float) Space::inner, 0.0f);

        g.setColour (Theme::phWell().withAlpha (0.92f));
        g.fillRect (bounds);

        text (g, labelText, bar, spaced (medium (7.5f), 1.0f), Theme::phLabel());
        text (g, readout, bar, mono (9.5f), Theme::phInk(), juce::Justification::centredRight);

        const auto track = trackArea();
        const auto proportion = juce::jlimit (0.0f, 1.0f, (value - low) / juce::jmax (1.0e-6f, high - low));
        const auto thumbX = track.getX() + proportion * track.getWidth();

        g.setColour (Theme::phControl());
        g.fillRect (juce::Rectangle<float> (track.getX(), track.getCentreY() - 2.0f, track.getWidth(), 4.0f));

        g.setColour (Theme::accent());
        g.fillRect (juce::Rectangle<float> (track.getX(), track.getCentreY() - 2.0f, thumbX - track.getX(), 4.0f));

        g.setColour (Theme::phInk());
        g.fillRect (juce::Rectangle<float> (2.0f, 18.0f).withCentre ({ thumbX, track.getCentreY() }));
    }

    void BarSlider::mouseDown (const juce::MouseEvent& e)
    {
        // Alt-click puts the value back to its default, as a double-click does.
        if (e.mods.isAltDown())
        {
            mouseDoubleClick (e);
            return;
        }

        setDragging (true);

        if (onGesture)
            onGesture (true);

        commit (valueAt (e.position.x));
    }

    void BarSlider::mouseDrag (const juce::MouseEvent& e)
    {
        if (dragging)
            commit (valueAt (e.position.x));
    }

    void BarSlider::mouseUp (const juce::MouseEvent&)
    {
        if (dragging)
        {
            setDragging (false);

            if (onGesture)
                onGesture (false);
        }
    }

    void BarSlider::mouseDoubleClick (const juce::MouseEvent&)
    {
        if (onGesture)
            onGesture (true);

        commit (defaultValue);

        if (onGesture)
            onGesture (false);
    }

    void BarSlider::visibilityChanged()
    {
        if (! isVisible() && dragging)
        {
            setDragging (false);

            if (onGesture)
                onGesture (false);
        }

        repaint();
    }

    //==========================================================================
    OutputFader::OutputFader (juce::AudioProcessorValueTreeState& state, const char* parameterID)
    {
        auto& parameter = *state.getParameter (parameterID);

        track.setSliderStyle (juce::Slider::LinearHorizontal);
        track.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        track.setDoubleClickReturnValue (true, parameter.convertFrom0to1 (parameter.getDefaultValue()));
        track.setTitle ("Output");
        track.setTooltip ("Output gain trim");
        track.onValueChange = [this] { repaint(); };
        addAndMakeVisible (track);

        attachment = std::make_unique<juce::SliderParameterAttachment> (parameter, track);
    }

    void OutputFader::resized()
    {
        // The label and the readout as wide as their text at the page's type size -- the readout
        // as wide as its widest value, "-12.0 dB" -- and the track the rest of the house's width.
        auto area = getLocalBounds().toFloat();
        const auto labelWidth = juce::GlyphArrangement::getStringWidth (spaced (medium (9.0f), 1.2f), "OUTPUT") + 2.0f;
        const auto valueWidth = juce::GlyphArrangement::getStringWidth (mono (11.0f), "-12.0 dB") + 2.0f;
        labelArea = area.removeFromLeft (labelWidth);
        area.removeFromLeft (10.0f);
        valueArea = area.removeFromRight (valueWidth);
        area.removeFromRight (10.0f);
        track.setBounds (area.toNearestInt());
    }

    void OutputFader::paint (juce::Graphics& g)
    {
        text (g, "OUTPUT", labelArea, spaced (medium (9.0f), 1.2f), Theme::phLabel(), juce::Justification::centredRight);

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

        // Clicking away keeps what was typed: nothing else here takes the keyboard focus, so the
        // editor's own focus-lost would never come.
        editor.onEditorShow = [this]
        {
            clickAway = std::make_unique<ClickAway> (editor, [this] { editor.hideEditor (false); });
        };
        editor.onEditorHide = [this] { clickAway.reset(); };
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

        drawField (g, bounds, ! locked && isMouseOver (true), false);

        auto inner = bounds.reduced (10.0f, 0.0f);
        text (g, letter, inner.removeFromLeft (14.0f), mono (9.0f), Theme::phLabel());
        text (g, unit, inner.removeFromRight (18.0f), mono (8.5f), Theme::phLabel(), juce::Justification::centredRight);
    }
}

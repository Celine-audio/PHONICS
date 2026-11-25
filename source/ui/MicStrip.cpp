#include "MicStrip.h"

#include "Style.h"

#include "physics/Physics.h"

#include <cmath>

using namespace Ui;

namespace
{
    const juce::String dot = juce::String::fromUTF8 ("\xc2\xb7");
    const juce::String oStroke = juce::String::fromUTF8 ("\xc3\x98");

    // The strip's grid, in the design's pixels: four slots across the left half, each with
    // its own tile, and the controls inside them at fixed places so a slot reads the same
    // whatever microphone it holds.
    constexpr float slotWidth = 176.0f, slotGap = 4.0f, slotHeight = 36.0f;
    constexpr float controlHeight = 24.0f, controlTop = 6.0f;
    constexpr float numberLeft = 5.0f, numberWidth = 13.0f;
    constexpr float chooserLeft = 22.0f, chooserWidth = 80.0f;
    constexpr float levelLeft = 106.0f, levelWidth = 46.0f;
    constexpr float polarityLeft = 156.0f, polarityWidth = 13.0f;

    constexpr float levelLow = -30.0f, levelHigh = 6.0f;
}

//==============================================================================
namespace Ui::Mics
{
    const std::array<std::vector<int>, 3>& families()
    {
        // Grouped by the kind each capsule is, in the order the menu lists them. Built once:
        // the table is a constant, so the grouping never changes.
        static const auto grouped = [] ()
        {
            const std::array<const char*, 3> kinds { "Dynamic", "Ribbon", "Condenser" };
            std::array<std::vector<int>, 3> result;

            for (size_t f = 0; f < kinds.size(); ++f)
                for (int i = 0; i < Physics::numMics; ++i)
                    if (juce::String (Physics::mics[(size_t) i].kind) == kinds[f])
                        result[f].push_back (i);

            return result;
        }();

        return grouped;
    }

    const std::array<const char*, 3>& familyHeadings()
    {
        static constexpr std::array<const char*, 3> headings { "DYNAMIC", "RIBBON", "CONDENSER" };
        return headings;
    }

    juce::String menuLabel (int micIndex)
    {
        const auto& mic = Physics::mics[(size_t) juce::jlimit (0, Physics::numMics - 1, micIndex)];
        return juce::String (mic.name) + " " + dot + " " + juce::String (mic.inspiredBy);
    }

    juce::String patternName (float polar)
    {
        if (polar < 0.3f)  return "OMNI";
        if (polar < 0.58f) return "CARD";
        if (polar < 0.72f) return "HYPER";
        return "FIG 8";
    }

    float proximityDb (const Physics::MicSpec& mic, float distanceM) noexcept
    {
        const auto distance = juce::jmax (0.005f, distanceM);
        return 20.0f * std::log10 (1.0f + mic.proximity * 0.035f / distance);
    }
}

//==============================================================================
struct MicStrip::Slot
{
    Slot (MicStrip& o, int i)
        : owner (o), index (i)
    {
        number.setTitle ("Microphone " + juce::String (i + 1));
        number.setTooltip (i == 0 ? "Microphone 1 is always on" : "Microphone " + juce::String (i + 1) + ", on or off");

        number.painter = [this] (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool down)
        {
            const auto lit = on;
            g.setColour (lit ? Theme::phInk() : Theme::underPointer (Theme::phControl(), hovered, down));
            g.fillRoundedRectangle (area, 2.0f);
            text (g, juce::String (index + 1), area, mono (9.5f),
                  lit ? Theme::phWell() : Theme::phDim(), juce::Justification::centred);
        };

        chooser.setTitle ("Microphone model " + juce::String (index + 1));
        chooser.setTooltip ("Choose the microphone model");
        chooser.painter = [this] (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool down)
        {
            g.setColour (Theme::underPointer (Theme::phControl(), hovered, down));
            g.fillRoundedRectangle (area, 2.0f);

            const auto name = juce::String (Physics::mics[(size_t) juce::jlimit (0, Physics::numMics - 1, model)].name).toUpperCase();
            const auto ink = enabled ? Theme::phInk() : Theme::phFaint();
            text (g, name, area.reduced (7.0f, 0.0f).withTrimmedRight (10.0f), bold (8.5f), ink);
            drawChevron (g, { area.getRight() - 9.0f, area.getCentreY() }, enabled ? Theme::phDim() : Theme::phFaint());
        };

        polarity.setTitle ("Polarity " + juce::String (index + 1));
        polarity.setTooltip ("Flip the polarity. Two microphones that hear the same thing cancel when one is flipped.");
        polarity.painter = [this] (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool down)
        {
            g.setColour (invert ? Theme::phInk() : Theme::underPointer (Theme::phControl(), hovered, down));
            g.fillRoundedRectangle (area, 2.0f);

            const auto ink = invert ? Theme::phWell() : (enabled ? Theme::phDim() : Theme::phFaint());
            text (g, oStroke, area, bold (9.0f), ink, juce::Justification::centred);
        };

        level.setRange (levelLow, levelHigh, 0.0f);
        level.onGesture = [this] (bool begin)
        {
            if (begin && owner.onSelected)
                owner.onSelected (index);

            if (owner.onLevelGesture)
                owner.onLevelGesture (index, begin);
        };
        level.onChange = [this] (float db)
        {
            if (owner.onLevel)
                owner.onLevel (index, db);
        };

        number.onClick = [this]
        {
            if (owner.onSelected)
                owner.onSelected (index);

            if (owner.onEnabled)
                owner.onEnabled (index, ! on);
        };

        chooser.onClick = [this] { showModelMenu(); };

        polarity.onClick = [this]
        {
            if (owner.onSelected)
                owner.onSelected (index);

            if (owner.onInvert)
                owner.onInvert (index, ! invert);
        };
    }

    void showModelMenu()
    {
        if (owner.onSelected)
            owner.onSelected (index);

        juce::PopupMenu menu;
        const auto& families = Mics::families();

        for (size_t f = 0; f < families.size(); ++f)
        {
            menu.addSectionHeader (Mics::familyHeadings()[f]);

            for (const auto micIndex : families[f])
            {
                juce::PopupMenu::Item item (Mics::menuLabel (micIndex));
                item.setTicked (micIndex == model);
                item.setAction ([this, micIndex]
                {
                    if (owner.onModel)
                        owner.onModel (index, micIndex);
                });
                menu.addItem (item);
            }
        }

        menu.setLookAndFeel (&owner.getLookAndFeel());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&chooser));
    }

    MicStrip& owner;
    const int index;

    // What the strip was last told about this slot. The painters read these at paint time.
    bool on = false;
    bool enabled = false;
    int model = 0;
    bool invert = false;

    PaintedButton number { "Microphone" };
    PaintedButton chooser { "Microphone model" };
    LevelBox level;
    PaintedButton polarity { "Polarity" };
};

//==============================================================================
MicStrip::~MicStrip() = default;

MicStrip::MicStrip()
{
    for (int i = 0; i < slotCount; ++i)
    {
        slots[(size_t) i] = std::make_unique<Slot> (*this, i);
        auto& slot = *slots[(size_t) i];

        // The first microphone is always on, so its square is a label rather than a switch:
        // it takes no clicks of its own and a click on it selects the slot like the rest.
        if (i == 0)
            slot.number.setInterceptsMouseClicks (false, false);

        addAndMakeVisible (slot.number);
        addAndMakeVisible (slot.chooser);
        addAndMakeVisible (slot.level);
        addAndMakeVisible (slot.polarity);
    }

    setSize (716, (int) slotHeight);
}

void MicStrip::setState (const PhysicalCabinet::Settings& next, int selectedSlot)
{
    settings = next;
    selected = juce::jlimit (0, slotCount - 1, selectedSlot);

    for (int i = 0; i < slotCount; ++i)
    {
        const auto& mic = settings.mics[(size_t) i];
        auto& slot = *slots[(size_t) i];

        slot.on = i == 0 || mic.enabled;
        slot.enabled = slot.on;
        slot.model = mic.model;
        slot.invert = mic.invert;

        slot.level.setDimmed (! slot.enabled);
        slot.level.setValue (mic.levelDb);
    }

    repaint();
}

void MicStrip::resized()
{
    for (int i = 0; i < slotCount; ++i)
    {
        auto& slot = *slots[(size_t) i];
        const auto area = slotBounds (i);
        const auto top = area.getY() + controlTop;

        slot.number.setBounds (juce::Rectangle<float> (area.getX() + numberLeft, top, numberWidth, controlHeight).toNearestInt());
        slot.chooser.setBounds (juce::Rectangle<float> (area.getX() + chooserLeft, top, chooserWidth, controlHeight).toNearestInt());
        slot.level.setBounds (juce::Rectangle<float> (area.getX() + levelLeft, top, levelWidth, controlHeight).toNearestInt());
        slot.polarity.setBounds (juce::Rectangle<float> (area.getX() + polarityLeft, top, polarityWidth, controlHeight).toNearestInt());
    }
}

void MicStrip::paint (juce::Graphics& g)
{
    for (int i = 0; i < slotCount; ++i)
    {
        const auto area = slotBounds (i);

        g.setColour (Theme::phTile());
        g.fillRoundedRectangle (area, 2.0f);

        // The accent marks the slot being edited and nothing else in the strip.
        if (i == selected)
        {
            g.setColour (Theme::accent());
            g.drawRoundedRectangle (area.reduced (0.5f), 2.0f, 1.0f);
        }
    }
}

juce::Rectangle<float> MicStrip::slotBounds (int slot) const
{
    return { (float) slot * (slotWidth + slotGap), 0.0f, slotWidth, slotHeight };
}

int MicStrip::slotAt (juce::Point<float> p) const
{
    for (int i = 0; i < slotCount; ++i)
        if (slotBounds (i).contains (p))
            return i;

    return -1;
}

void MicStrip::mouseDown (const juce::MouseEvent& e)
{
    if (const auto slot = slotAt (e.position); slot >= 0 && onSelected)
        onSelected (slot);
}

#include "EnclosurePanel.h"

#include "Parameters.h"
#include "Style.h"

#include "physics/Materials.h"

#include <cmath>

using namespace Ui;

namespace
{
    constexpr int rowHeight = Space::row;
    constexpr int headingHeight = Space::sectionHeader;
    constexpr int cell = Space::cell;
    constexpr int third = CabinetColumn::third;

    juce::Rectangle<int> rowRect (int row)
    {
        return { 0, headingHeight + row * rowHeight, CabinetColumn::width, rowHeight };
    }

    /** The `k`th of the three columns right of the label, `span` columns wide, in a row: a field's
        rectangle, its cell less half a gap above and below so rows of fields stand apart. */
    juce::Rectangle<int> fieldIn (int row, int k, int span = 1)
    {
        const auto x = CabinetColumn::fieldsLeft + k * (third + cell);
        return { x, rowRect (row).getY() + cell / 2, span * third + (span - 1) * cell, rowHeight - cell };
    }

}

EnclosurePanel::EnclosurePanel()
{
    // The three outside sizes, in centimetres, each held to the builder's limits.
    const auto bind = [this] (Ui::NumberBox& box, float Physics::CabinetLayout::* member, float low, float high)
    {
        box.setRange (low * 100.0f, high * 100.0f, 0.5f * (low + high) * 100.0f, 0);
        box.setJustification (juce::Justification::centred);
        box.onChange = [this, member] (float cm) { resizeBox (member, cm); };
        addAndMakeVisible (box);
    };

    bind (width, &Physics::CabinetLayout::widthM, Physics::minWidthM, Physics::maxWidthM);
    bind (height, &Physics::CabinetLayout::heightM, Physics::minHeightM, Physics::maxHeightM);
    bind (depth, &Physics::CabinetLayout::depthM, Physics::minDepthM, Physics::maxDepthM);

    front.setOptions ({ "STRAIGHT", "SLANTED" });
    front.setStyle (false, 8.5f);
    front.setTitle ("Front");
    front.onSelect = [this] (int i)
    {
        auto next = layout;
        next.slantDegrees = i == 0 ? 0.0f : (layout.slantDegrees > 0.0f ? layout.slantDegrees : defaultSlantDegrees);
        edit (next);
    };
    addAndMakeVisible (front);

    slant.setRange (1.0f, Physics::maxSlantDegrees, defaultSlantDegrees, 0, juce::String::fromUTF8 ("\xc2\xb0"));
    slant.setJustification (juce::Justification::centred);
    slant.onChange = [this] (float degrees)
    {
        auto next = layout;
        next.slantDegrees = degrees;
        edit (next);
    };
    addAndMakeVisible (slant);

    back.setOptions ({ "CLOSED", "OPEN" });
    back.setStyle (false, 8.5f);
    back.setTitle ("Back");
    back.onSelect = [this] (int i) { if (onParameter) onParameter (ParamID::physBack, (float) i); };
    addAndMakeVisible (back);

    // How much of the back is open when it is off: a part of the cabinet, like its size, so a
    // whole layout -- and the box's air is left as it is, which a combo's chassis is part of.
    openness.setRange (5.0f, 100.0f, 50.0f, 0, "%");
    openness.setJustification (juce::Justification::centred);
    openness.onChange = [this] (float percent)
    {
        auto next = layout;
        next.openBack = percent * 0.01f;

        if (onLayout)
            onLayout (next);
    };
    addAndMakeVisible (openness);

    panels.onClick = [this] { showPanelsMenu(); };
    addAndMakeVisible (panels);

    setTitle ("Enclosure");
    setSize (designWidth, designHeight);
}

void EnclosurePanel::showPanelsMenu()
{
    juce::PopupMenu menu;

    for (int i = 0; i < Physics::numMaterials; ++i)
    {
        juce::PopupMenu::Item item (Physics::materials[(size_t) i].name);
        item.setTicked (i == settings.material);
        item.setAction ([this, i] { if (onParameter) onParameter (ParamID::physMaterial, (float) i); });
        menu.addItem (item);
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&panels));
}

void EnclosurePanel::edit (Physics::CabinetLayout next)
{
    // The air inside follows the box: a changed size or slant is a different volume.
    next.boxLitres = Physics::internalLitres (next.widthM, next.heightM, next.depthM, next.slantDegrees);

    if (onLayout)
        onLayout (next);
}

void EnclosurePanel::resizeBox (float Physics::CabinetLayout::* member, float centimetres)
{
    auto next = layout;
    next.*member = centimetres * 0.01f;

    // Never smaller than what is on the baffle: a box cut down to a speaker's or a port's edge stops there.
    for (int i = 0; i < next.count; ++i)
    {
        const auto& d = next.drivers[(size_t) i];
        const auto r = Physics::sizeDiametersM[(size_t) d.size] * 0.5f;
        next.widthM = juce::jmax (next.widthM, 2.0f * (std::abs (d.x) + r));
        next.heightM = juce::jmax (next.heightM, 2.0f * (std::abs (d.y) + r));
    }

    for (int i = 0; i < next.portCount; ++i)
    {
        const auto& p = next.ports[(size_t) i];
        next.widthM = juce::jmax (next.widthM, 2.0f * (std::abs (p.x) + p.halfWidth()));
        next.heightM = juce::jmax (next.heightM, 2.0f * (std::abs (p.y) + p.halfHeight()));
    }

    edit (next);
}

void EnclosurePanel::setState (const CabinetSettings& next, const Physics::CabinetLayout& nextLayout)
{
    const auto changed = ! (next == settings) || nextLayout != layout;

    settings = next;
    layout = nextLayout;

    width.setValue (layout.widthM * 100.0f);
    height.setValue (layout.heightM * 100.0f);
    depth.setValue (layout.depthM * 100.0f);

    const auto slanted = layout.slantDegrees > 0.0f;
    front.setSelected (slanted ? 1 : 0);
    slant.setValue (slanted ? layout.slantDegrees : defaultSlantDegrees);
    slant.setDimmed (! slanted);
    slant.setInterceptsMouseClicks (slanted, slanted);

    back.setSelected (settings.openBack ? 1 : 0);
    openness.setValue (layout.openBack * 100.0f);
    openness.setDimmed (! settings.openBack);
    openness.setInterceptsMouseClicks (settings.openBack, settings.openBack);
    panels.setText (juce::String (Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, settings.material)].name)
                        .toUpperCase());

    if (changed)
        repaint();
}

void EnclosurePanel::resized()
{
    width.setBounds (fieldIn (sizeRow, 0));
    height.setBounds (fieldIn (sizeRow, 1));
    depth.setBounds (fieldIn (sizeRow, 2));

    // The front's choice over the first two columns, and its angle in the third, under D.
    front.setBounds (fieldIn (frontRow, 0, 2));
    slant.setBounds (fieldIn (frontRow, 2));

    // The back's choice over the first two columns, and how open it is in the third, as the front.
    back.setBounds (fieldIn (backRow, 0, 2));
    openness.setBounds (fieldIn (backRow, 2));
    panels.setBounds (fieldIn (panelsRow, 0, 3));
}

void EnclosurePanel::paint (juce::Graphics& g)
{
    Sheet::drawHeading (g, { 0.0f, 0.0f, (float) getWidth(), (float) headingHeight }, "ENCLOSURE");

    // The three sizes' names, over their fields, in the heading's band.
    const auto hint = spaced (bold (7.5f), 1.0f);
    const std::array<const char*, 3> names { "W CM", "H CM", "D CM" };

    for (int k = 0; k < 3; ++k)
    {
        const auto field = fieldIn (sizeRow, k);
        text (g, names[(size_t) k], juce::Rectangle<int> (field.getX(), 0, field.getWidth(), headingHeight - 3).toFloat(),
              hint, Theme::phFaint(), juce::Justification::centred);
    }

    const std::array<const char*, rowCount> labels { "SIZE", "FRONT", "BACK", "PANELS" };

    for (int r = 0; r < rowCount; ++r)
        Sheet::drawLabel (g, rowRect (r).withWidth (CabinetColumn::fieldsLeft - Space::cell).toFloat(), labels[(size_t) r]);
}

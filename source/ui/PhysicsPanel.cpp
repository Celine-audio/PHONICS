#include "PhysicsPanel.h"

using namespace Ui;

namespace
{
    const juce::String dot = juce::String::fromUTF8 ("\xc2\xb7");

    // The microphones by family, in the order the menu lists them: the table's index of
    // each, and the family's prefix on the row.
    const std::array<std::vector<int>, 3> micFamilies { { { 0, 4 }, { 1 }, { 2, 3, 5, 6, 7, 8 } } };
    const std::array<const char*, 3> familyPrefixes { "DYN", "RBN", "CND" };

    /** "Birch plywood" is BIRCH and "Solid pine" is PINE: the word that names the wood. */
    juce::String materialLabel (const char* name)
    {
        auto words = juce::StringArray::fromTokens (name, " ", "");
        const auto word = words.size() > 1 && words[0] == "Solid" ? words[1] : words[0];
        return word.toUpperCase();
    }

    bool isPresetLayout (const Physics::CabinetLayout& layout)
    {
        for (int c = 0; c < Physics::numCabinets; ++c)
            if (Physics::layoutFor (c) == layout)
                return true;

        return false;
    }

    // The page's grid, in the design's pixels.
    constexpr int left = 11, right = 751, half = 716;
    constexpr int rowHeight = 36;
}

//==============================================================================
PhysicsPanel::PhysicsPanel (PluginProcessor& p)
    : processorRef (p)
{
    buildMicChoices();
    buildCabinetControls();

    addAndMakeVisible (room);
    room.onMicrophoneMoved = [this] (float x, float y)
    {
        setParameter (ParamID::physOffsetX, x);
        setParameter (ParamID::physOffsetY, y);
    };
    room.onDragStarted = [this]
    {
        for (const auto* id : { ParamID::physOffsetX, ParamID::physOffsetY })
            processorRef.getAPVTS().getParameter (id)->beginChangeGesture();
    };
    room.onDragEnded = [this]
    {
        for (const auto* id : { ParamID::physOffsetX, ParamID::physOffsetY })
            processorRef.getAPVTS().getParameter (id)->endChangeGesture();
    };
    room.onPlacementChosen = [this] (int index) { setParameter (ParamID::physRoomPlacement, (float) index); };

    auto& state = processorRef.getAPVTS();
    const auto oneDecimal = [] (float v) { return juce::String (v, 1); };

    dials[0] = std::make_unique<CompactDial> (state, ParamID::physDistance, "DISTANCE");
    dials[1] = std::make_unique<CompactDial> (state, ParamID::physOffsetX, "MIC X");
    dials[2] = std::make_unique<CompactDial> (state, ParamID::physOffsetY, "MIC Y");
    dials[3] = std::make_unique<CompactDial> (state, ParamID::physAngle, "ANGLE");
    dials[4] = std::make_unique<CompactDial> (state, ParamID::physRoomMix, "ROOM");
    dials[5] = std::make_unique<CompactDial> (state, ParamID::physRoomSize, "SIZE");
    dials[6] = std::make_unique<CompactDial> (state, ParamID::physRoomDamping, "DAMPING");
    dials[7] = std::make_unique<CompactDial> (state, ParamID::physDrive, "DRIVE");

    for (auto i : { 0, 1, 2 })
        dials[(size_t) i]->format = oneDecimal;

    dials[3]->format = [] (float v) { return juce::String (juce::roundToInt (v)) + juce::String::fromUTF8 ("\xc2\xb0"); };
    dials[7]->format = oneDecimal;

    for (auto& dial : dials)
        addAndMakeVisible (*dial);

    addAndMakeVisible (builder);
    builder.onLayoutChanged = [this] (const Physics::CabinetLayout& next) { applyLayout (next); };
    builder.onPaletteChosen = [this] (int size)
    {
        paletteSize = size;
        builder.setPaletteSize (size);
        modelButton.repaint();
        repaint();
    };
    builder.onHighlightChanged = [this] { repaint(); };

    setSize (designWidth, designHeight);
    refresh();
}

PhysicsPanel::~PhysicsPanel() = default;

void PhysicsPanel::buildMicChoices()
{
    for (size_t f = 0; f < micFamilies.size(); ++f)
    {
        auto& group = micGroups[f];
        juce::StringArray labels, tips;

        for (size_t k = 0; k < micFamilies[f].size(); ++k)
        {
            const auto& mic = Physics::mics[(size_t) micFamilies[f][k]];
            labels.add (juce::String ((int) k + 1));
            tips.add (juce::String (mic.name) + ", inspired by " + mic.inspiredBy);
        }

        group.setOptions (labels);
        group.setOptionTooltips (tips);
        group.setPrefix (familyPrefixes[f], 34);
        group.setStyle (true, 12.0f);
        group.setTitle (juce::String ("Microphone, ") + familyPrefixes[f]);
        group.onSelect = [this, f] (int k) { setParameter (ParamID::physMic, (float) micFamilies[f][(size_t) k]); };
        addAndMakeVisible (group);
    }
}

void PhysicsPanel::buildCabinetControls()
{
    presetButton.painter = [this] (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool down)
    {
        const auto chosen = ! settings.customLayout;
        g.setColour (choiceFill (chosen, hovered, down));
        g.fillRoundedRectangle (area, 2.0f);

        const auto name = juce::String (Physics::cabinetNames[(size_t) juce::jlimit (0, Physics::numCabinets - 1, settings.cabinet)]);
        const auto ink = chosen ? juce::Colours::white : Theme::phDim();
        text (g, name.toUpperCase(), area.reduced (8.0f, 0.0f), chosen ? heavy (11.0f) : bold (11.0f), ink);
        drawChevron (g, { area.getRight() - 12.0f, area.getCentreY() }, ink);
    };
    presetButton.setTooltip ("Cabinet presets");
    presetButton.onClick = [this] { showPresetMenu(); };

    customButton.painter = [this] (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool down)
    {
        const auto chosen = settings.customLayout;
        g.setColour (choiceFill (chosen, hovered, down));
        g.fillRoundedRectangle (area, 2.0f);
        text (g, "CUSTOM", area, chosen ? heavy (11.0f) : bold (11.0f), chosen ? juce::Colours::white : Theme::phDim(),
              juce::Justification::centred);
    };
    customButton.setTooltip ("The cabinet you build below");
    customButton.onClick = [this] { chooseCustom(); };

    const auto dimension = [this] (Ui::NumberField& field, float Physics::CabinetLayout::*member, float low, float high)
    {
        field.onCommit = [this, member, low, high] (float cm)
        {
            auto next = layout;
            next.*member = juce::jlimit (low, high, cm * 0.01f);

            // Never smaller than the speakers on it.
            for (int i = 0; i < next.count; ++i)
            {
                const auto& d = next.drivers[(size_t) i];
                const auto r = Physics::sizeDiametersM[(size_t) d.size] * 0.5f;
                next.widthM = juce::jmax (next.widthM, 2.0f * (std::abs (d.x) + r));
                next.heightM = juce::jmax (next.heightM, 2.0f * (std::abs (d.y) + r));
            }

            next.boxLitres = Physics::internalLitres (next.widthM, next.heightM, next.depthM);
            applyLayout (next);
        };
        addAndMakeVisible (field);
    };

    dimension (widthField, &Physics::CabinetLayout::widthM, Physics::minWidthM, Physics::maxWidthM);
    dimension (heightField, &Physics::CabinetLayout::heightM, Physics::minHeightM, Physics::maxHeightM);
    dimension (depthField, &Physics::CabinetLayout::depthM, Physics::minDepthM, Physics::maxDepthM);
    widthField.setTooltip ("Width, " + juce::String (juce::roundToInt (Physics::minWidthM * 100.0f)) + " to "
                           + juce::String (juce::roundToInt (Physics::maxWidthM * 100.0f)) + " cm");
    heightField.setTooltip ("Height, " + juce::String (juce::roundToInt (Physics::minHeightM * 100.0f)) + " to "
                            + juce::String (juce::roundToInt (Physics::maxHeightM * 100.0f)) + " cm");
    depthField.setTooltip ("Depth, " + juce::String (juce::roundToInt (Physics::minDepthM * 100.0f)) + " to "
                           + juce::String (juce::roundToInt (Physics::maxDepthM * 100.0f)) + " cm");

    addAndMakeVisible (presetButton);
    addAndMakeVisible (customButton);

    backChoice.setOptions ({ "CLOSED", "OPEN" });
    backChoice.setTitle ("Back");
    backChoice.onSelect = [this] (int i) { setParameter (ParamID::physBack, (float) i); };
    addAndMakeVisible (backChoice);

    {
        juce::StringArray labels, tips;

        for (const auto& material : Physics::materials)
        {
            labels.add (materialLabel (material.name));
            tips.add (material.name);
        }

        materialChoice.setOptions (labels);
        materialChoice.setOptionTooltips (tips);
        materialChoice.setStyle (false, 10.0f);
        materialChoice.setTitle ("Panels");
        materialChoice.onSelect = [this] (int i) { setParameter (ParamID::physMaterial, (float) i); };
        addAndMakeVisible (materialChoice);
    }

    modelButton.painter = [this] (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool down)
    {
        g.setColour (Theme::underPointer (Theme::phControl(), hovered, down));
        g.fillRoundedRectangle (area, 2.0f);

        const auto& driver = Physics::driverForSize (paletteSize, settings.speaker);
        const auto models = Physics::modelsForSize (paletteSize);
        const auto which = paletteSize == Physics::size12 ? juce::jlimit (0, models - 1, settings.speaker) : 0;

        auto inner = area.reduced (12.0f, 0.0f);
        const auto put = [&g, &inner] (const juce::String& s, juce::Font font, juce::Colour colour)
        {
            const auto w = juce::GlyphArrangement::getStringWidth (font, s);
            text (g, s, inner.removeFromLeft (w + 1.0f), font, colour);
            inner.removeFromLeft (10.0f);
        };

        put (Physics::sizeNames[(size_t) paletteSize], mono (11.0f), Theme::accent());
        put (juce::String (driver.name).toUpperCase(), heavy (11.0f), Theme::phInk());
        put (juce::String (driver.inspiredBy).toUpperCase() + " " + dot + " " + juce::String (which + 1) + " OF "
                 + juce::String (models) + " FOR THIS SIZE",
             mono (9.0f), Theme::phLabel());

        drawChevron (g, { area.getRight() - 16.0f, area.getCentreY() }, Theme::phDim());
    };
    modelButton.setTooltip ("Which speaker of this size is in the box");
    modelButton.onClick = [this] { showModelMenu(); };
    addAndMakeVisible (modelButton);

    // ENCLOSURE: what the box is, and the port and front choices still to come. Locked.
    boxChoice.setOptions ({ "SEALED", "PORTED" });
    portShape.setOptions ({ "SLOT", "ROUND" });
    portSide.setOptions ({ "FRONT", "REAR" });
    frontChoice.setOptions ({ "STRAIGHT", "SLANTED" });
    portShape.setPrefix ("PORT", 30);
    portShape.setStyle (false, 10.0f);
    portSide.setStyle (false, 10.0f);
    portShape.setSelected (0);
    portSide.setSelected (0);
    frontChoice.setSelected (0);

    for (auto* row : { &boxChoice, &portShape, &portSide, &frontChoice })
    {
        row->setLocked (true);
        row->setTooltip ("Building a port, and a slanted front, are not in the model yet");
        addAndMakeVisible (*row);
    }

    portTuning.setLocked (true);
    portTuning.setValue (70.0f);
    portTuning.setTooltip ("Port tuning: not in the model yet");
    portTuning.setAlpha (0.35f);
    addAndMakeVisible (portTuning);
}

//==============================================================================
void PhysicsPanel::resized()
{
    // A: the microphone row, three families at the design's shares.
    {
        auto row = juce::Rectangle<int> (left, 48, half, rowHeight);
        const auto usable = (float) (half - 16);
        const std::array<float, 3> shares { 2.0f / 9.0f, 1.0f / 9.0f, 6.0f / 9.0f };

        for (size_t f = 0; f < 3; ++f)
        {
            micGroups[f].setBounds (row.removeFromLeft (f == 2 ? row.getWidth() : juce::roundToInt (usable * shares[f])));
            row.removeFromLeft (8);
        }
    }

    room.setBounds (left, 92, RoomView::designWidth, RoomView::designHeight);

    {
        constexpr int gap = 2;
        const auto width = (half - gap * 7) / 8.0f;

        for (size_t i = 0; i < dials.size(); ++i)
        {
            const auto x = left + juce::roundToInt ((float) i * (width + (float) gap));
            dials[i]->setBounds (x, 522, juce::roundToInt (width), 72);
        }
    }

    // Cabinet and back.
    {
        auto row = juce::Rectangle<int> (right, 48, 476, rowHeight);
        presetButton.setBounds (row.removeFromLeft (74));
        row.removeFromLeft (2);
        customButton.setBounds (row.removeFromLeft (74));
        row.removeFromLeft (8);

        const auto field = (row.getWidth() - 16) / 3;
        widthField.setBounds (row.removeFromLeft (field));
        row.removeFromLeft (8);
        heightField.setBounds (row.removeFromLeft (field));
        row.removeFromLeft (8);
        depthField.setBounds (row);

        backChoice.setBounds (1243, 48, 224, rowHeight);
    }

    // Speaker model and panels.
    modelButton.setBounds (right, 110, 476, rowHeight);
    materialChoice.setBounds (1243, 110, 224, rowHeight);

    // Enclosure.
    {
        auto row = juce::Rectangle<int> (right, 172, half, rowHeight);
        boxChoice.setBounds (row.removeFromLeft (150));
        row.removeFromLeft (8);
        frontChoice.setBounds (row.removeFromRight (170));
        row.removeFromRight (8);

        portTuning.setBounds (row.removeFromRight (84));
        row.removeFromRight (6);
        const auto pair = (row.getWidth() - 30 - 6) / 2;
        portShape.setBounds (row.removeFromLeft (30 + pair));
        row.removeFromLeft (6);
        portSide.setBounds (row);
    }

    builder.setBounds (right, 216, CabBuilder::designWidth, CabBuilder::designHeight);
}

//==============================================================================
float PhysicsPanel::parameterValue (const char* parameterID) const
{
    return processorRef.getAPVTS().getRawParameterValue (parameterID)->load();
}

void PhysicsPanel::setParameter (const char* parameterID, float value)
{
    if (auto* parameter = processorRef.getAPVTS().getParameter (parameterID))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

void PhysicsPanel::applyLayout (Physics::CabinetLayout next)
{
    if (! settings.customLayout)
        processorRef.startCustomFromPreset();

    processorRef.setCustomLayout (next);
    refresh();
}

void PhysicsPanel::chooseCustom()
{
    if (settings.customLayout)
        return;

    // A builder nobody has built anything in starts from the preset on screen; one that
    // holds a cabinet of somebody's own brings it back.
    if (isPresetLayout (processorRef.getCustomLayout()))
        processorRef.startCustomFromPreset();
    else
        setParameter (ParamID::physCustom, 1.0f);

    refresh();
}

void PhysicsPanel::showPresetMenu()
{
    juce::PopupMenu menu;

    for (int c = 0; c < Physics::numCabinets; ++c)
    {
        juce::PopupMenu::Item item (juce::String (Physics::cabinetNames[(size_t) c]) + "   "
                                    + Physics::cabinets[(size_t) c].description);
        item.setTicked (! settings.customLayout && c == settings.cabinet);
        item.setAction ([this, c]
        {
            setParameter (ParamID::physCabinet, (float) c);
            setParameter (ParamID::physCustom, 0.0f);
            refresh();
        });
        menu.addItem (item);
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton));
}

void PhysicsPanel::showModelMenu()
{
    juce::PopupMenu menu;

    if (paletteSize == Physics::size12)
    {
        for (int s = 0; s < Physics::numSpeakers; ++s)
        {
            const auto& speaker = Physics::speakers[(size_t) s];
            juce::PopupMenu::Item item (juce::String (speaker.name) + "   inspired by " + speaker.inspiredBy);
            item.setTicked (s == settings.speaker);
            item.setAction ([this, s] { setParameter (ParamID::physSpeaker, (float) s); });
            menu.addItem (item);
        }
    }
    else
    {
        const auto& driver = Physics::driverForSize (paletteSize, settings.speaker);
        juce::PopupMenu::Item item (juce::String (driver.name) + "   the one " + Physics::sizeNames[(size_t) paletteSize]
                                    + " the model has");
        item.setTicked (true);
        item.setEnabled (false);
        menu.addItem (item);
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&modelButton));
}

int PhysicsPanel::mainSize (const Physics::CabinetLayout& layout)
{
    auto best = Physics::size12, most = 0;

    for (int s = 0; s < Physics::numSizes; ++s)
        if (const auto n = layout.conesOfSize (s); n > most || (n == most && s == Physics::size12))
        {
            most = n;
            best = s;
        }

    return best;
}

//==============================================================================
void PhysicsPanel::refresh()
{
    const auto next = processorRef.getPhysicsSettings();
    const auto nextLayout = next.effectiveLayout();
    const auto nextExcursion = processorRef.getPhysics().getExcursion();

    const auto changed = ! (next == settings) || nextLayout != layout || next.customLayout != settings.customLayout;
    const auto layoutChanged = nextLayout != layout;

    settings = next;
    layout = nextLayout;

    // A new cabinet puts the palette on the size it is made of, so the model picker talks
    // about the speakers that are actually in it.
    if (layoutChanged && layout.conesOfSize (paletteSize) == 0 && layout.count > 0)
    {
        paletteSize = mainSize (layout);
        builder.setPaletteSize (paletteSize);
    }

    for (size_t f = 0; f < micFamilies.size(); ++f)
    {
        const auto& family = micFamilies[f];
        const auto found = std::find (family.begin(), family.end(), settings.mic);
        micGroups[f].setSelected (found == family.end() ? -1 : (int) std::distance (family.begin(), found));
    }

    room.setState (settings, layout, { processorRef.getPhysics().getRoomReverbSeconds(),
                                       processorRef.getPhysics().getReflectionCount() });

    widthField.setValue (layout.widthM * 100.0f);
    heightField.setValue (layout.heightM * 100.0f);
    depthField.setValue (layout.depthM * 100.0f);

    backChoice.setSelected (settings.openBack ? 1 : 0);
    materialChoice.setSelected (settings.material);
    boxChoice.setSelected (layout.tuningHz > 0.0f ? 1 : 0);

    if (layout.tuningHz > 0.0f)
        portTuning.setValue (layout.tuningHz);

    const auto& material = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, settings.material)];
    builder.setLayout (layout, { materialLabel (material.name), layout.tuningHz <= 0.0f, settings.openBack });

    if (changed)
    {
        presetButton.repaint();
        customButton.repaint();
        modelButton.repaint();
        repaint();
    }
    else if (std::abs (nextExcursion - excursion) > 0.005f)
    {
        repaint (1203, 216, 264, 386);
    }

    excursion = nextExcursion;
}

//==============================================================================
void PhysicsPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (Theme::phPage());
    g.fillRoundedRectangle (bounds, 2.0f);
    g.setColour (Theme::phControl());
    g.drawRoundedRectangle (bounds.reduced (0.5f), 2.0f, 1.0f);

    const auto sectionTitle = spaced (heavy (11.0f), 2.0f);
    const auto sectionNote = spaced (bold (8.5f), 1.2f);
    const auto note = spaced (bold (9.0f), 1.2f);

    // A
    text (g, "MIC & ROOM", { (float) left, 8.0f, (float) half, 14.0f }, sectionTitle, Theme::phInk());
    text (g, "WHERE THE MICROPHONES ARE", { (float) left, 8.0f, (float) half, 14.0f }, sectionNote, Theme::phIndex(),
          juce::Justification::centredRight);

    const auto& mic = Physics::mics[(size_t) juce::jlimit (0, Physics::numMics - 1, settings.mic)];
    drawTitle (g, { (float) left, 30.0f, (float) half, 12.0f }, "MICROPHONE");
    text (g, (juce::String (mic.name) + " " + dot + " " + mic.inspiredBy).toUpperCase(),
          { (float) left, 30.0f, (float) half, 12.0f }, note, Theme::phDim(), juce::Justification::centredRight);

    g.setColour (Theme::phRule());
    g.fillRect (738.0f, 8.0f, 1.0f, 586.0f);

    // B
    text (g, "CABINET", { (float) right, 8.0f, (float) half, 14.0f }, sectionTitle, Theme::phInk());
    text (g, "WHAT THEY ARE POINTED AT", { (float) right, 8.0f, (float) half, 14.0f }, sectionNote, Theme::phIndex(),
          juce::Justification::centredRight);

    const auto presetName = juce::String (Physics::cabinetNames[(size_t) juce::jlimit (0, Physics::numCabinets - 1, settings.cabinet)]);
    const auto presetSpec = Physics::cabinets[(size_t) juce::jlimit (0, Physics::numCabinets - 1, settings.cabinet)];

    drawTitle (g, { (float) right, 30.0f, 476.0f, 12.0f }, "SIZE");
    text (g, settings.customLayout ? juce::String ("CUSTOM")
                                   : (presetName + " " + dot + " " + presetSpec.description).toUpperCase(),
          { (float) right, 30.0f, 476.0f, 12.0f }, note, Theme::phDim(), juce::Justification::centredRight);

    drawTitle (g, { 1243.0f, 30.0f, 224.0f, 12.0f }, "BACK");

    drawTitle (g, { (float) right, 92.0f, 476.0f, 12.0f }, "SPEAKER MODEL");
    text (g, "SIZE FROM THE PALETTE " + dot + " " + juce::String (layout.conesOfSize (paletteSize)) + " PLACED",
          { (float) right, 92.0f, 476.0f, 12.0f }, note, Theme::phDim(), juce::Justification::centredRight);

    drawTitle (g, { 1243.0f, 92.0f, 224.0f, 12.0f }, "PANELS");

    drawTitle (g, { (float) right, 154.0f, (float) half, 12.0f }, "ENCLOSURE");
    text (g, "PORT AND SLANT " + dot + " NOT MODELLED YET", { (float) right, 154.0f, (float) half, 12.0f }, note,
          Theme::phFaint(), juce::Justification::centredRight);

    drawFigures (g);
}

void PhysicsPanel::drawFigures (juce::Graphics& g)
{
    constexpr float x = 1203.0f, width = 264.0f;
    auto y = 216.0f;

    drawTitle (g, { x, y, width, 12.0f }, "DRIVERS");
    y += 18.0f;

    // The table: every placed driver.
    const std::array<float, 5> columns { 0.0f, 34.0f, 80.0f, 172.0f, 218.0f };
    const auto cell = [&] (int column, float rowY, const juce::String& s, juce::Font font, juce::Colour colour)
    {
        const auto x0 = x + columns[(size_t) column] + 6.0f;
        const auto x1 = column + 1 < (int) columns.size() ? x + columns[(size_t) column + 1] - 6.0f : x + width - 6.0f;
        text (g, s, { x0, rowY, x1 - x0, 24.0f }, font, colour,
              column >= 3 ? juce::Justification::centredRight : juce::Justification::centredLeft);
    };

    {
        const auto head = mono (8.0f);
        const auto headY = y - 6.0f;
        cell (0, headY, "#", head, Theme::phFaint());
        cell (1, headY, "SIZE", head, Theme::phFaint());
        cell (2, headY, "MODEL", head, Theme::phFaint());
        cell (3, headY, "X", head, Theme::phFaint());
        cell (4, headY, "Y", head, Theme::phFaint());
        y += 14.0f;
    }

    const auto highlighted = builder.getHighlightedCone();

    for (int i = 0; i < layout.count; ++i)
    {
        const auto& d = layout.drivers[(size_t) i];
        const auto row = juce::Rectangle<float> (x, y, width, 24.0f);
        const auto marked = i == highlighted;

        if (marked)
        {
            juce::Path outline, dashed;
            outline.addRectangle (row.reduced (0.5f));
            const float dashes[] = { 3.0f, 2.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
            g.setColour (Theme::accent());
            g.fillPath (dashed);
        }
        else
        {
            g.setColour (Theme::phTile());
            g.fillRect (row);
        }

        const auto& driver = Physics::driverForSize (d.size, settings.speaker);
        const auto ink = marked ? Theme::accent() : Theme::phInk();
        const auto font = mono (10.0f);

        cell (0, y, juce::String (i + 1).paddedLeft ('0', 2), font, marked ? ink : Theme::phLabel());
        cell (1, y, Physics::sizeNames[(size_t) d.size], font, ink);
        cell (2, y, juce::String (driver.name).toUpperCase(), font, ink);
        cell (3, y, juce::String (d.x * 100.0f, 1), font, ink);
        cell (4, y, juce::String (d.y * 100.0f, 1), font, ink);
        y += 26.0f;
    }

    if (layout.count == 0)
    {
        text (g, "DRAG A SPEAKER ONTO THE BAFFLE", { x + 6.0f, y, width, 24.0f }, mono (9.0f), Theme::phLabel());
        y += 26.0f;
    }

    // The box's figures, for the size most of it is made of.
    y += 6.0f;
    drawTitle (g, { x, y, width, 12.0f }, "THE BOX");
    y += 18.0f;

    {
        const auto size = mainSize (layout);
        const auto& driver = Physics::driverForSize (size, settings.speaker);
        const auto alignment = Physics::alignmentFor (layout, driver);
        const auto& material = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, settings.material)];
        const auto ported = layout.tuningHz > 0.0f;

        const auto block = juce::Rectangle<float> (x, y, width, 4.0f * 17.0f + 12.0f);
        g.setColour (Theme::phTile());
        g.fillRoundedRectangle (block, 2.0f);

        const auto inner = block.reduced (10.0f, 6.0f);
        const auto columnWidth = (inner.getWidth() - 14.0f) * 0.5f;
        const juce::String rows[][2] = {
            { "INT VOL", juce::String (juce::roundToInt (layout.boxLitres)) + " L" },
            { "PER CONE", juce::String (juce::roundToInt (layout.boxLitres / (float) juce::jmax (1, layout.count))) + " L" },
            { "FS", juce::String (driver.fs, 1) },
            { ported ? "FB" : "FC", juce::String (alignment.boxResonanceHz, 1) },
            { ported ? "F3" : "QTC", ported ? juce::String (alignment.f3Hz, 1) : juce::String (alignment.qtc, 2) },
            { "XMAX", juce::String (driver.xmax * 1000.0f, 1) + " MM" },
            { "PANEL", juce::String (juce::roundToInt (material.firstModeHz (layout.widthM, layout.heightM))) + " HZ" },
            { "DRIVER", juce::String (driver.name).toUpperCase() },
        };

        for (int i = 0; i < 8; ++i)
        {
            const auto column = i % 2, line = i / 2;
            drawReadout (g, { inner.getX() + (float) column * (columnWidth + 14.0f), inner.getY() + (float) line * 17.0f,
                              columnWidth, 17.0f },
                         rows[i][0], rows[i][1], Theme::phInk());
        }

        y = block.getBottom() + 6.0f;
    }

    // How hard the cones are working, against their linear excursion.
    {
        const auto block = juce::Rectangle<float> (x, y, width, 34.0f);
        g.setColour (Theme::phTile());
        g.fillRoundedRectangle (block, 2.0f);

        const auto inner = block.reduced (10.0f, 7.0f);
        text (g, "CONE EXCURSION", inner.withHeight (10.0f), spaced (bold (8.0f), 1.0f), Theme::phLabel());
        text (g, juce::String (excursion, 2) + " " + juce::String::fromUTF8 ("\xc3\x97") + " XMAX", inner.withHeight (10.0f),
              mono (9.5f), Theme::phInk(), juce::Justification::centredRight);

        const auto meter = juce::Rectangle<float> (inner.getX(), inner.getBottom() - 5.0f, inner.getWidth(), 5.0f);
        g.setColour (Theme::phControl());
        g.fillRect (meter);
        g.setColour (Theme::accent());
        g.fillRect (meter.withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, excursion * 0.5f)));
        g.setColour (Theme::phFaint());
        g.fillRect (juce::Rectangle<float> (2.0f, 11.0f).withCentre (meter.getCentre()));
    }
}

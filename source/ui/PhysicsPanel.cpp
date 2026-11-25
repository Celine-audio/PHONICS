#include "PhysicsPanel.h"

#include "MicCatalog.h"

using namespace Ui;

namespace
{
    const juce::String dot = juce::String::fromUTF8 ("\xc2\xb7");
    const juce::String times = juce::String::fromUTF8 ("\xc3\x97");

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

    /** The room microphone's two floor fractions: microphone A is the first, B the second. */
    struct RoomMicIDs
    {
        const char* x;
        const char* y;
    };

    RoomMicIDs roomMicIDs (int slot)
    {
        return slot == 0 ? RoomMicIDs { ParamID::physRoomMicX, ParamID::physRoomMicY }
                         : RoomMicIDs { ParamID::physRoomMic2X, ParamID::physRoomMic2Y };
    }

    // The page's grid, in the design's pixels, from the page's spacing (Ui::Space). Two halves with a
    // rule between them; the stage and the inspector stack down the left, the cabinet's controls and
    // builder down the right, and both stop on the same bottom edge.
    constexpr int margin = Space::outer;
    constexpr int gutter = Space::gutter;
    constexpr int row = Space::row;
    constexpr int heading = Space::sectionHeader;
    constexpr int labelHeight = 12;
    constexpr int labelGap = Space::cell;

    constexpr int titleTop = margin;
    constexpr int pageBottom = PhysicsPanel::designHeight - margin;

    constexpr int leftX = margin, leftWidth = 722;
    constexpr int dividerX = leftX + leftWidth + gutter;

    constexpr int rightX = dividerX + gutter, rightWidth = PhysicsPanel::designWidth - margin - rightX;
    constexpr int rightColumnWidth = 468;
    constexpr int rightColumnX = rightX + rightColumnWidth + gutter;
    constexpr int rightColumnRight = rightX + rightWidth;

    // The inspector is only as tall as the microphone sheet, which is the room list's height too: its
    // rows are what the two need. The stage has what is left of the left half, so the inspector is
    // taken from the bottom and the stage is measured down to it.
    constexpr int stageTop = titleTop + heading + gutter;
    constexpr int inspectorHeight = MicSheet::designHeight;
    constexpr int inspectorTop = pageBottom - inspectorHeight;
    constexpr int stageHeight = inspectorTop - gutter - stageTop;

    static_assert (RoomList::designHeight == MicSheet::designHeight,
                   "The two inspectors share one place on the page, so they are the same height");

    // The cabinet's rows: a label band, then the controls under it.
    constexpr int labelTop1 = stageTop;
    constexpr int controlTop1 = labelTop1 + labelHeight + labelGap;
    constexpr int labelTop2 = controlTop1 + row + gutter;
    constexpr int controlTop2 = labelTop2 + labelHeight + labelGap;
    constexpr int labelTop3 = controlTop2 + row + gutter;
    constexpr int controlTop3 = labelTop3 + labelHeight + labelGap;
    constexpr int builderTop = controlTop3 + row + gutter;
    constexpr int builderHeight = pageBottom - builderTop;

    // The drivers column beside the builder: as wide as what is left of the right half.
    constexpr int figuresX = rightX + CabBuilder::designWidth + gutter;
    constexpr int figuresWidth = rightX + rightWidth - figuresX;
    constexpr int excursionHeight = 34;

    // The preset and custom choices take the left of the first row of the cabinet's controls.
    constexpr int presetWidth = 74;
    constexpr int choiceGap = 2;
}

//==============================================================================
PhysicsPanel::PhysicsPanel (PluginProcessor& p)
    : processorRef (p)
{
    crumbs.setItems ({ "ROOM", "CABINET" });
    crumbs.setCurrent (stage.getMode() == Mode::room ? 0 : 1);
    crumbs.setTitle ("View");
    crumbs.onSelect = [this] (int index) { setMode (index == 0 ? Mode::room : Mode::close); };
    addAndMakeVisible (crumbs);

    // The stage reports each edit as the parameter it is, and the page writes it. A drag is
    // bracketed as a gesture so the host sees one change, not one per pixel.

    stage.onMicSelected = [this] (int slot) { selectMic (slot); };
    // Holding a microphone on the stage is one gesture over everything the hold can change: where it
    // is, how far out (the wheel) and where it points (the right button).
    stage.onMicGesture = [this] (int slot, bool begin)
    {
        const auto& ids = ParamID::mic[(size_t) slot];

        for (const auto* id : { ids.offsetX, ids.offsetY, ids.distance, ids.angle, ids.angleV })
            setGesture (id, begin);
    };
    stage.onMicDistance = [this] (int slot, float cm) { setParameter (ParamID::mic[(size_t) slot].distance, cm); };
    stage.onMicAimed = [this] (int slot, float angle, float elevation)
    {
        setParameter (ParamID::mic[(size_t) slot].angle, angle);
        setParameter (ParamID::mic[(size_t) slot].angleV, elevation);
    };
    stage.onMicMoved = [this] (int slot, float xCm, float yCm)
    {
        setParameter (ParamID::mic[(size_t) slot].offsetX, xCm);
        setParameter (ParamID::mic[(size_t) slot].offsetY, yCm);
    };

    stage.onRoomMicGesture = [this] (int slot, bool begin)
    {
        const auto ids = roomMicIDs (slot);
        setGesture (ids.x, begin);
        setGesture (ids.y, begin);
    };
    stage.onRoomMicMoved = [this] (int slot, float fractionX, float fractionY)
    {
        const auto ids = roomMicIDs (slot);
        setParameter (ids.x, fractionX);
        setParameter (ids.y, fractionY);
    };

    stage.onCabinetGesture = [this] (bool begin)
    {
        for (const auto* id : { ParamID::physCabX, ParamID::physCabY, ParamID::physCabAngle })
            setGesture (id, begin);
    };
    stage.onCabinetMoved = [this] (float x, float y)
    {
        setParameter (ParamID::physCabX, x);
        setParameter (ParamID::physCabY, y);
    };
    stage.onCabinetTurned = [this] (float degrees) { setParameter (ParamID::physCabAngle, degrees); };
    stage.onMove = [this] (float eased) { updateSidePanels (eased); };

    // Double-clicking the cabinet in ROOM goes to CLOSE, and double-clicking CLOSE away from the
    // microphones goes back to ROOM.
    stage.onModeRequested = [this] (Mode next) { setMode (next, true); };
    addAndMakeVisible (stage);

    sheet.onParameter = [this] (const char* id, float value) { setParameter (id, value); };
    sheet.onGesture = [this] (const char* id, bool begin) { setGesture (id, begin); };
    sheet.onSelected = [this] (int slot) { selectMic (slot); };
    addAndMakeVisible (sheet);

    roomList.onParameter = [this] (const char* id, float value) { setParameter (id, value); };
    roomList.onGesture = [this] (const char* id, bool begin) { setGesture (id, begin); };
    roomList.onPlacement = [this] (int index) { processorRef.applyPlacementPreset (index); };
    addAndMakeVisible (roomList);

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

    buildCabinetControls();

    updateSidePanels (stage.getEased());
    refresh();

    // Last: the bounds above are placed for this size.
    setSize (designWidth, designHeight);
}

PhysicsPanel::~PhysicsPanel() = default;

//==============================================================================
void PhysicsPanel::setParameter (const char* parameterID, float value)
{
    if (parameterID == nullptr)
        return;

    if (auto* parameter = processorRef.getAPVTS().getParameter (parameterID))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

void PhysicsPanel::setGesture (const char* parameterID, bool begin)
{
    if (parameterID == nullptr)
        return;

    if (auto* parameter = processorRef.getAPVTS().getParameter (parameterID))
    {
        if (begin)
            parameter->beginChangeGesture();
        else
            parameter->endChangeGesture();
    }
}

void PhysicsPanel::selectMic (int slot)
{
    selectedMic = juce::jlimit (0, CabinetSettings::maxMics - 1, slot);
    refresh();
}

void PhysicsPanel::setMode (Mode next, bool animate)
{
    crumbs.setCurrent (next == Mode::room ? 0 : 1);
    stage.setMode (next, animate);

    // A cut does not call the stage's move, so the inspector is brought to the place here as well.
    updateSidePanels (stage.getEased());
}

void PhysicsPanel::advance (double seconds)
{
    stage.advance (seconds);
}

void PhysicsPanel::updateSidePanels (float eased)
{
    // The inspector fades with the zoom: the one leaving fades out over the first half of the
    // move and the one arriving fades in over the second, so the two are never on the page at once.
    // Neither paints a ground of its own; the ground is the page's and does not move, so fading a
    // panel fades only its type and fields. (Fading a panel's own ground over a lighter one behind
    // it is what showed as a bright flash.)
    const auto roomShown = eased >= 0.5f;
    const auto resting = juce::exactlyEqual (eased, roomShown ? 1.0f : 0.0f);
    const auto sheetAlpha = juce::jlimit (0.0f, 1.0f, 1.0f - 2.0f * eased);
    const auto listAlpha = juce::jlimit (0.0f, 1.0f, 2.0f * eased - 1.0f);

    sheet.setAlpha (sheetAlpha);
    roomList.setAlpha (listAlpha);
    sheet.setVisible (sheetAlpha > 0.0f);
    roomList.setVisible (listAlpha > 0.0f);

    // Neither takes clicks while the move is going: a control that is about to leave is not one to press.
    sheet.setInterceptsMouseClicks (! roomShown && resting, ! roomShown && resting);
    roomList.setInterceptsMouseClicks (roomShown && resting, roomShown && resting);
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
void PhysicsPanel::buildCabinetControls()
{
    presetButton.painter = [this] (juce::Graphics& g, juce::Rectangle<float> area, bool hovered, bool down)
    {
        const auto chosen = ! settings.customLayout;
        g.setColour (choiceFill (chosen, hovered, down));
        g.fillRect (area);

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
        g.fillRect (area);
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
        g.fillRect (area);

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

    for (auto* choice : { &boxChoice, &portShape, &portSide, &frontChoice })
    {
        choice->setLocked (true);
        choice->setTooltip ("Building a port, and a slanted front, are not in the model yet");
        addAndMakeVisible (*choice);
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
    // The title row's right end is the breadcrumb: ROOM › CABINET.
    crumbs.setBounds (leftX + leftWidth - 200, titleTop, 200, heading);

    // One stage, and under it the inspector of the view that is showing: the same place, so the
    // two change over at the middle of a move.
    stage.setBounds (leftX, stageTop, leftWidth, stageHeight);

    const auto inspector = juce::Rectangle<int> (leftX, inspectorTop, leftWidth, inspectorHeight);
    sheet.setBounds (inspector);
    roomList.setBounds (inspector);

    // Cabinet and back: a row of the preset and custom choices, the three dimensions, and the back on the right.
    {
        presetButton.setBounds (rightX, controlTop1, presetWidth, row);
        customButton.setBounds (rightX + presetWidth + choiceGap, controlTop1, presetWidth, row);

        const auto fieldsLeft = rightX + 2 * presetWidth + choiceGap + gutter;
        const auto fieldsRight = rightX + rightColumnWidth;
        const auto fieldWidth = (fieldsRight - fieldsLeft - 2 * gutter) / 3;

        widthField.setBounds (fieldsLeft, controlTop1, fieldWidth, row);
        heightField.setBounds (fieldsLeft + fieldWidth + gutter, controlTop1, fieldWidth, row);
        depthField.setBounds (fieldsLeft + 2 * (fieldWidth + gutter), controlTop1, fieldsRight - (fieldsLeft + 2 * (fieldWidth + gutter)), row);

        backChoice.setBounds (rightColumnX, controlTop1, rightColumnRight - rightColumnX, row);
    }

    // Speaker model and panels.
    modelButton.setBounds (rightX, controlTop2, rightColumnWidth, row);
    materialChoice.setBounds (rightColumnX, controlTop2, rightColumnRight - rightColumnX, row);

    // Enclosure: the box, the port's choices and the front, across the whole of the right half.
    {
        auto line = juce::Rectangle<int> (rightX, controlTop3, rightWidth, row);
        boxChoice.setBounds (line.removeFromLeft (150));
        line.removeFromLeft (gutter);
        frontChoice.setBounds (line.removeFromRight (170));
        line.removeFromRight (gutter);

        portTuning.setBounds (line.removeFromRight (84));
        line.removeFromRight (6);
        const auto pair = (line.getWidth() - 30 - 6) / 2;
        portShape.setBounds (line.removeFromLeft (30 + pair));
        line.removeFromLeft (6);
        portSide.setBounds (line);
    }

    builder.setBounds (rightX, builderTop, CabBuilder::designWidth, builderHeight);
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

    const auto& physics = processorRef.getPhysics();
    const auto room = settings.placedRoom();

    stage.setState (settings, layout, selectedMic);
    sheet.setState (settings, selectedMic);
    roomList.setState (settings, { room, physics.getRoomReverbSeconds(),
                                   physics.getReflectionCount(), physics.getRoomMicDistance() });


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
        repaint (figuresX, pageBottom - excursionHeight, figuresWidth, excursionHeight);
    }

    excursion = nextExcursion;
}

//==============================================================================
void PhysicsPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (Theme::phPage());
    g.fillRect (bounds);

    // The inspector's ground, painted here rather than by either inspector, so it is the one thing
    // in that place that does not change while the two fade over it.
    g.setColour (Theme::phWell());
    g.fillRect (juce::Rectangle<int> (leftX, inspectorTop, leftWidth, inspectorHeight));

    const auto sectionTitle = spaced (heavy (11.0f), 2.0f);
    const auto sectionNote = spaced (bold (8.5f), 1.2f);
    const auto note = spaced (bold (9.0f), 1.2f);

    textOnCaps (g, "MIC & ROOM", { (float) leftX, (float) titleTop, 360.0f, (float) heading }, sectionTitle, Theme::phInk());

    // The rule between the halves runs the height of the page's content, and no further.
    g.setColour (Theme::phRule());
    g.fillRect ((float) dividerX, (float) titleTop, 1.0f, (float) (pageBottom - titleTop));

    textOnCaps (g, "CABINET", { (float) rightX, (float) titleTop, (float) rightWidth, (float) heading }, sectionTitle, Theme::phInk());
    textOnCaps (g, "WHAT THEY ARE POINTED AT", { (float) rightX, (float) titleTop, (float) rightWidth, (float) heading }, sectionNote,
          Theme::phIndex(), juce::Justification::centredRight);

    const auto presetName = juce::String (Physics::cabinetNames[(size_t) juce::jlimit (0, Physics::numCabinets - 1, settings.cabinet)]);
    const auto presetSpec = Physics::cabinets[(size_t) juce::jlimit (0, Physics::numCabinets - 1, settings.cabinet)];

    drawTitle (g, { (float) rightX, (float) labelTop1, (float) rightColumnWidth, (float) labelHeight }, "SIZE");
    text (g, settings.customLayout ? juce::String ("CUSTOM")
                                   : (presetName + " " + dot + " " + presetSpec.description).toUpperCase(),
          { (float) rightX, (float) labelTop1, (float) rightColumnWidth, (float) labelHeight }, note, Theme::phDim(),
          juce::Justification::centredRight);

    drawTitle (g, { (float) rightColumnX, (float) labelTop1, (float) (rightColumnRight - rightColumnX), (float) labelHeight }, "BACK");

    drawTitle (g, { (float) rightX, (float) labelTop2, (float) rightColumnWidth, (float) labelHeight }, "SPEAKER MODEL");
    text (g, "SIZE FROM THE PALETTE " + dot + " " + juce::String (layout.conesOfSize (paletteSize)) + " PLACED",
          { (float) rightX, (float) labelTop2, (float) rightColumnWidth, (float) labelHeight }, note, Theme::phDim(),
          juce::Justification::centredRight);

    drawTitle (g, { (float) rightColumnX, (float) labelTop2, (float) (rightColumnRight - rightColumnX), (float) labelHeight }, "PANELS");

    drawTitle (g, { (float) rightX, (float) labelTop3, (float) rightWidth, (float) labelHeight }, "ENCLOSURE");
    text (g, "PORT AND SLANT " + dot + " NOT MODELLED YET", { (float) rightX, (float) labelTop3, (float) rightWidth, (float) labelHeight },
          note, Theme::phFaint(), juce::Justification::centredRight);

    drawFigures (g);
}

void PhysicsPanel::drawFigures (juce::Graphics& g)
{
    const auto x = (float) figuresX;
    const auto width = (float) figuresWidth;
    auto y = (float) builderTop;

    // The driver table is information: it lists what is placed and cannot be edited here, so it is
    // text on the page with a rule under each row, and no box.
    drawTitle (g, { x, y, width, (float) labelHeight }, "DRIVERS");
    y += (float) heading;

    const std::array<float, 5> columns { 0.0f, 34.0f, 80.0f, 172.0f, 218.0f };
    const auto cell = [&] (int column, float rowY, float rowHeight, const juce::String& s, juce::Font font, juce::Colour colour)
    {
        const auto x0 = x + columns[(size_t) column] + 6.0f;
        const auto x1 = column + 1 < (int) columns.size() ? x + columns[(size_t) column + 1] - 6.0f : x + width - 6.0f;
        text (g, s, { x0, rowY, x1 - x0, rowHeight }, font, colour,
              column >= 3 ? juce::Justification::centredRight : juce::Justification::centredLeft);
    };

    {
        const auto head = mono (8.0f);
        cell (0, y, (float) heading, "#", head, Theme::phFaint());
        cell (1, y, (float) heading, "SIZE", head, Theme::phFaint());
        cell (2, y, (float) heading, "MODEL", head, Theme::phFaint());
        cell (3, y, (float) heading, "X", head, Theme::phFaint());
        cell (4, y, (float) heading, "Y", head, Theme::phFaint());

        g.setColour (Theme::phRule());
        g.fillRect (juce::Rectangle<float> (x, y + (float) heading - 1.0f, width, 1.0f));
        y += (float) heading;
    }

    const auto highlighted = builder.getHighlightedCone();

    for (int i = 0; i < layout.count; ++i)
    {
        const auto& d = layout.drivers[(size_t) i];
        const auto line = juce::Rectangle<float> (x, y, width, (float) row);
        const auto marked = i == highlighted;

        // The cone the builder is pointing at is the selection: the one place this table takes the accent.
        if (marked)
        {
            juce::Path outline, dashed;
            outline.addRectangle (line.reduced (0.5f));
            const float dashes[] = { 3.0f, 2.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dashes, 2);
            g.setColour (Theme::accent());
            g.fillPath (dashed);
        }

        const auto& driver = Physics::driverForSize (d.size, settings.speaker);
        const auto ink = marked ? Theme::accent() : Theme::phDim();
        const auto font = mono (9.5f);

        cell (0, y, (float) row, juce::String (i + 1).paddedLeft ('0', 2), font, marked ? ink : Theme::phLabel());
        cell (1, y, (float) row, Physics::sizeNames[(size_t) d.size], font, ink);
        cell (2, y, (float) row, juce::String (driver.name).toUpperCase(), font, ink);
        cell (3, y, (float) row, juce::String (d.x * 100.0f, 1), font, ink);
        cell (4, y, (float) row, juce::String (d.y * 100.0f, 1), font, ink);

        g.setColour (Theme::phRule());
        g.fillRect (juce::Rectangle<float> (x, y + (float) row - 1.0f, width, 1.0f));
        y += (float) row;
    }

    if (layout.count == 0)
    {
        text (g, "DRAG A SPEAKER ONTO THE BAFFLE", { x, y, width, (float) row }, mono (9.0f), Theme::phLabel());
        y += (float) row;
    }

    // The box sits midway between the drivers and the excursion, so the column's spare height is split
    // evenly above and below it instead of collecting in one band. A full column of eight drivers
    // leaves no spare height at all, and the box then follows the table straight on.
    const auto excursionTop = (float) (pageBottom - excursionHeight);
    const auto boxHeight = (float) (heading + 4 * row);
    y += juce::jmax ((float) gutter, (excursionTop - y - boxHeight) * 0.5f);

    // The box's figures, for the size most of it is made of: two readouts to a line, label and value
    // side by side, so the eight figures take four rows and read as a grid rather than a long list.
    drawTitle (g, { x, y, width, (float) labelHeight }, "THE BOX");
    y += (float) heading;

    {
        const auto size = mainSize (layout);
        const auto& driver = Physics::driverForSize (size, settings.speaker);
        const auto alignment = Physics::alignmentFor (layout, driver);
        const auto& material = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, settings.material)];
        const auto ported = layout.tuningHz > 0.0f;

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

        // Two columns of readouts, each half the column less the gutter between them.
        const auto half = (width - (float) gutter) * 0.5f;

        for (int i = 0; i < 8; ++i)
        {
            const auto column = (i % 2) * (half + (float) gutter);
            const auto line = (float) (i / 2) * (float) row;
            drawReadout (g, { x + column, y + line, half, (float) row }, rows[i][0], rows[i][1], Theme::phDim());
        }
    }

    // How hard the cones are working, against their linear excursion. Pinned to the bottom of the
    // column, where the page's bottom edge is, so it reads as the column's foot.
    {
        const auto block = juce::Rectangle<float> (x, excursionTop, width, (float) excursionHeight);

        text (g, "CONE EXCURSION", block.withHeight (12.0f), spaced (bold (8.0f), 1.0f), Theme::phLabel());
        text (g, juce::String (excursion, 2) + " " + times + " XMAX", block.withHeight (12.0f), mono (9.5f), Theme::phDim(),
              juce::Justification::centredRight);

        const auto meter = juce::Rectangle<float> (x, block.getBottom() - 6.0f, width, 6.0f);
        g.setColour (Theme::phControl());
        g.fillRect (meter);
        g.setColour (Theme::phDim());
        g.fillRect (meter.withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, excursion * 0.5f)));
        g.setColour (Theme::phFaint());
        g.fillRect (juce::Rectangle<float> (1.0f, 12.0f).withCentre ({ meter.getX() + meter.getWidth() * 0.5f, meter.getCentreY() }));
    }
}

#include "PhysicsPanel.h"

#include "MicCatalog.h"

using namespace Ui;

namespace
{
    const juce::String dot = juce::String::fromUTF8 ("\xc2\xb7");
    const juce::String times = juce::String::fromUTF8 ("\xc3\x97");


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

    constexpr int titleTop = margin;
    // The response and the impedance run along the page's foot, each under its half, a margin under
    // them; the halves stop on `pageBottom`, over it.
    static_assert (IrView::designHeight == ImpedancePanel::designHeight, "The foot's two views are one height");
    constexpr int irTop = PhysicsPanel::designHeight - margin - IrView::designHeight;
    constexpr int pageBottom = irTop - margin;

    // The left half is the stage over the inspector; the right, the builder beside the cabinet's
    // column. With the page's type at its size (`Ui::typeScale`) the inspectors need the width more
    // than the builder does -- the builder's two views are sized by its height -- so the left half
    // took 90 px of the builder's. Both were later narrowed to the slack they had: 60 px off the left
    // half (ROOM PARAMETERS' groups were the limit) and 30 off the builder.
    constexpr int leftX = margin, leftWidth = 752;
    constexpr int dividerX = leftX + leftWidth + gutter;

    constexpr int rightX = dividerX + gutter, rightWidth = PhysicsPanel::designWidth - margin - rightX;
    // The inspector is only as tall as the microphone sheet, which is the room list's height too: its
    // rows are what the two need. The stage has what is left of the left half, so the inspector is
    // taken from the bottom and the stage is measured down to it.
    constexpr int stageTop = titleTop + heading + gutter;
    constexpr int inspectorHeight = MicSheet::designHeight;
    constexpr int inspectorTop = pageBottom - inspectorHeight;
    constexpr int stageHeight = inspectorTop - gutter - stageTop;

    static_assert (RoomList::designHeight == MicSheet::designHeight,
                   "The two inspectors share one place on the page, so they are the same height");

    // The cabinet: the preset chooser at the right end of the title row, a field's height, so it sits
    // in the row the way the breadcrumb sits in the left half's. Under the title, the builder on the
    // left and beside it the column -- ENCLOSURE, DRIVERS, PORTS, TECHNICAL -- both from the stage's
    // top down to the page's bottom edge, the stage's and the inspector's lines.
    constexpr int presetWidth = 150;
    constexpr int fieldHeight = row - Space::cell;
    constexpr int builderTop = stageTop;
    constexpr int builderHeight = pageBottom - builderTop;
    constexpr int columnX = rightX + CabBuilder::designWidth + gutter;
    constexpr int columnWidth = rightX + rightWidth - columnX;

    // The column's sections from the top, TECHNICAL on the page's bottom edge, and the height left
    // over shared out evenly between them. The page's height is chosen so that is the page's own
    // margin: the column is as tall as its contents and no taller, with nothing left empty.
    constexpr int columnContent = EnclosurePanel::designHeight + DriverList::designHeight + PortList::designHeight
                                + TechnicalPanel::designHeight;
    constexpr int sectionGap = (builderHeight - columnContent) / 3;
    constexpr int enclosureTop = builderTop;
    constexpr int driversTop = enclosureTop + EnclosurePanel::designHeight + sectionGap;
    constexpr int portsTop = driversTop + DriverList::designHeight + sectionGap;
    constexpr int technicalTop = pageBottom - TechnicalPanel::designHeight;

    static_assert (columnWidth == CabinetColumn::width, "The cabinet's column fills the right half beside the builder");
    static_assert (builderHeight == CabBuilder::designHeight, "The builder runs the right half's height under its title");
    static_assert (sectionGap == CabinetColumn::sectionGap, "The page is as tall as the cabinet's column needs, with its sections a margin apart");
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

    // A cone touched on the builder is the row picked in the driver list, and the other way round.
    builder.onHighlightChanged = [this] { drivers.setState (layout, settings.speaker, settings.speaker10, builder.getHighlightedCone()); };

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

    processorRef.followCabinetChange();
    refresh();
}

void PhysicsPanel::showPresetMenu()
{
    juce::PopupMenu menu;

    // Guitar, then bass. Each row is the size and the family in two columns -- the size in the mono
    // the page sets numbers in, so the families line up whatever the size -- and, at the right,
    // the cabinet it was drawn from. Choosing one sets the box and what it comes with: its speakers,
    // its board and its back.
    for (int c = 0; c < Physics::numCabinets; ++c)
    {
        if (c == 0)
            menu.addSectionHeader ("GUITAR");
        else if (c == Physics::firstBassCabinet)
            menu.addSectionHeader ("BASS");

        const auto label = juce::String (Physics::cabinetNames[(size_t) c]);
        juce::PopupMenu::Item item (label.upToFirstOccurrenceOf (" ", false, false) + "\t"
                                    + label.fromFirstOccurrenceOf (" ", false, false));
        item.shortcutKeyDescription = "INSPIRED BY " + juce::String (Physics::cabinets[(size_t) c].inspiredBy).toUpperCase();
        item.setTicked (! settings.customLayout && c == settings.cabinet);
        item.setAction ([this, c]
        {
            processorRef.applyCabinetPreset (c);
            refresh();
        });
        menu.addItem (item);
    }

    // The cabinet built by hand, which a preset chosen here sets aside rather than forgets.
    menu.addSeparator();
    juce::PopupMenu::Item custom ("\tCUSTOM");
    custom.setTicked (settings.customLayout);
    custom.setAction ([this] { chooseCustom(); });
    menu.addItem (custom);

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&preset));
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
    preset.setTooltip ("A saved cabinet to start from, or the one you built");
    preset.onClick = [this] { showPresetMenu(); };
    addAndMakeVisible (preset);

    enclosure.onLayout = [this] (const Physics::CabinetLayout& next) { applyLayout (next); };
    enclosure.onParameter = [this] (const char* id, float value) { setParameter (id, value); };
    addAndMakeVisible (enclosure);

    drivers.onLayout = [this] (const Physics::CabinetLayout& next) { applyLayout (next); };
    drivers.onSpeaker = [this] (int size, int model)
    {
        setParameter (size == Physics::size10 ? ParamID::physSpeaker10 : ParamID::physSpeaker, (float) model);
    };
    drivers.onHighlight = [this] (int cone) { builder.setHighlightedCone (cone); };
    addAndMakeVisible (drivers);

    ports.onLayout = [this] (const Physics::CabinetLayout& next) { applyLayout (next); };
    addAndMakeVisible (ports);

    addAndMakeVisible (technical);
    addAndMakeVisible (irView);

    impedance.onParameter = [this] (const char* id, float value) { setParameter (id, value); };
    impedance.onGesture = [this] (const char* id, bool begin) { setGesture (id, begin); };
    impedance.onAmplifier = [this] (int index) { processorRef.applyAmplifierPreset (index); };
    impedance.onSpeakerCurve = [this] (int index) { processorRef.applySpeakerCurve (index); };
    addAndMakeVisible (impedance);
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

    // Cabinet: the preset chooser at the title row's right end, the builder under the title, and the
    // column beside it.
    preset.setBounds (rightX + rightWidth - presetWidth, titleTop + (heading - fieldHeight) / 2, presetWidth, fieldHeight);
    builder.setBounds (rightX, builderTop, CabBuilder::designWidth, builderHeight);
    enclosure.setBounds (columnX, enclosureTop, columnWidth, EnclosurePanel::designHeight);
    drivers.setBounds (columnX, driversTop, columnWidth, DriverList::designHeight);
    ports.setBounds (columnX, portsTop, columnWidth, PortList::designHeight);
    technical.setBounds (columnX, technicalTop, columnWidth, TechnicalPanel::designHeight);

    // Along the foot: the cab's response under the left half, the speaker's impedance under the right.
    irView.setBounds (leftX, irTop, leftWidth, IrView::designHeight);
    impedance.setBounds (rightX, irTop, rightWidth, ImpedancePanel::designHeight);
}

//==============================================================================
void PhysicsPanel::refresh()
{
    const auto next = processorRef.getPhysicsSettings();
    const auto nextLayout = next.effectiveLayout();
    const auto nextExcursion = processorRef.getPhysics().getExcursion();

    const auto changed = ! (next == settings) || nextLayout != layout || next.customLayout != settings.customLayout;

    settings = next;
    layout = nextLayout;

    const auto& physics = processorRef.getPhysics();
    const auto room = settings.placedRoom();

    stage.setState (settings, layout, selectedMic);
    sheet.setState (settings, selectedMic);
    roomList.setState (settings, { room, physics.getRoomReverbSeconds(),
                                   physics.getReflectionCount(), physics.getRoomMicDistance(),
                                   processorRef.isMonoOutput() });


    preset.setText (settings.customLayout ? juce::String ("CUSTOM")
                                          : juce::String (Physics::cabinetNames[(size_t) juce::jlimit (0, Physics::numCabinets - 1, settings.cabinet)]).toUpperCase());
    enclosure.setState (settings, layout);
    drivers.setState (layout, settings.speaker, settings.speaker10, builder.getHighlightedCone());
    ports.setState (layout, Physics::driverForSize (mainSize (layout), settings.speaker, settings.speaker10).fs, settings.openBack);
    technical.setState (settings, layout);
    technical.setExcursion (nextExcursion);
    irView.setState (settings);
    impedance.setState (settings, layout);

    const auto& material = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, settings.material)];
    builder.setLayout (layout, { juce::String (material.name).toUpperCase(), layout.tuningHz <= 0.0f || settings.openBack, settings.openBack,
                                 material.thicknessM });

    if (changed)
        repaint();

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
    const auto note = spaced (medium (9.0f), 1.2f);

    textOnCaps (g, "MIC & ROOM", { (float) leftX, (float) titleTop, 360.0f, (float) heading }, sectionTitle, Theme::phInk());

    // The rule between the halves runs the height of the page's content, and no further.
    g.setColour (Theme::phRule());
    g.fillRect ((float) dividerX, (float) titleTop, 1.0f, (float) (pageBottom - titleTop));

    textOnCaps (g, "CABINET", { (float) rightX, (float) titleTop, (float) rightWidth, (float) heading }, sectionTitle, Theme::phInk());

    // What the preset on the chooser is, just before it in the title row. A cabinet of your own is
    // what the builder shows, and needs no words here.
    if (! settings.customLayout)
    {
        const auto& presetSpec = Physics::cabinets[(size_t) juce::jlimit (0, Physics::numCabinets - 1, settings.cabinet)];
        textOnCaps (g, "INSPIRED BY " + juce::String (presetSpec.inspiredBy).toUpperCase(),
                    { (float) (rightX + 200), (float) titleTop, (float) (rightWidth - presetWidth - gutter - 200), (float) heading },
                    note, Theme::phDim(), juce::Justification::centredRight);
    }
}

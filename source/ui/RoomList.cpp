#include "RoomList.h"

#include "MicCatalog.h"
#include "Parameters.h"
#include "Lean.h"

#include "physics/Rooms.h"

#include <cmath>

using namespace Ui;

namespace
{
    const juce::String times = juce::String::fromUTF8 ("\xc3\x97");
    const juce::String degree = juce::String::fromUTF8 ("\xc2\xb0");

    // The inspector's grid, in the design's pixels, from the page's spacing: the groups are columns
    // with a gutter between them, each heading is a band over a rule, and each row is a label and
    // then its field or its figure. Four rows under the title, the same height as the microphone
    // sheet, so the two inspectors fit the one place on the page.
    constexpr float inner = (float) Space::inner;
    constexpr float gutter = (float) Space::gutter;
    constexpr float cellGap = (float) Space::cell;
    constexpr float labelWidth = RoomList::labelColumn;
    constexpr float rowHeight = (float) Space::row;
    constexpr float headingHeight = (float) Space::sectionHeader;
    constexpr float titleTop = inner;
    constexpr float titleBottom = titleTop + headingHeight + gutter;
    constexpr float groupsTop = titleBottom;

    constexpr float panelWidth = (float) RoomList::designWidth;

    // The groups' widths. Each is a label column, as wide as its longest label ("POSITION",
    // "DAMPING", "PATTERN"), and the field it holds, as wide as the widest text it has to show at the
    // page's type size: "100 %" in the percentages, "-18.0 DB" in the drive, "50 %" twice for a place
    // on the floor, and "6.2×7.1×3.0 M" for the room's size. Together they fill the inspector's width
    // less the page's padding and the gutters between the groups.
    constexpr float percentWidth = 116.0f;
    constexpr float driveWidth = 116.0f;
    constexpr float cabinetWidth = 156.0f;
    constexpr float roomMicWidth = 156.0f;
    constexpr float measuredWidth = 160.0f;

    /** SPEAKER's one label is short: its column is as wide as "DRIVE", so the group is no wider than
        its field needs. */
    constexpr float driveLabelWidth = 48.0f;

    static_assert ((int) (percentWidth + driveWidth + cabinetWidth + roomMicWidth + measuredWidth + 4.0f * gutter + 2.0f * inner)
                       == RoomList::designWidth,
                   "The five groups fill the inspector's width");

    /** A place on the floor is one row: its label, then the X field and the Y field side by side,
        each half of what is left of the group once the label is taken. */
    constexpr float halfOf (float groupWidth) { return (groupWidth - labelWidth) * 0.5f; }

    /** The chooser's index for the preset the cabinet is standing on, or -1 when it has been
        moved off all of them. */
    int presetIndexFor (const PhysicalCabinet::Settings& settings)
    {
        for (int i = 0; i < Physics::numPlacements; ++i)
        {
            const auto& preset = Physics::placementPresets[(size_t) i];

            if (std::abs (preset.x - settings.cabX) < 1.0e-3f
                && std::abs (preset.y - settings.cabY) < 1.0e-3f
                && std::abs (preset.angleDegrees - settings.cabAngleDegrees) < 1.0e-3f)
                return i;
        }

        return -1;
    }

    juce::String metres (float m) { return juce::String (m, 1); }

    /** A field's rectangle for a cell: the value's part of the cell, inset by half a cell. */
    juce::Rectangle<float> fieldOf (juce::Rectangle<float> cell, float cellLabelWidth)
    {
        return cell.withTrimmedLeft (cellLabelWidth).reduced (cellGap * 0.5f);
    }

    /** Where a cell sits: `left` and `width` in its group's columns, which start at `groupLeft`, and
        in the row it names. */
    juce::Rectangle<float> cellRect (float groupLeft, int row, float left, float width)
    {
        return { groupLeft + left, groupsTop + headingHeight + (float) row * rowHeight, width, rowHeight };
    }
}

//==============================================================================
RoomList::RoomList()
{
    // A parameter in this list is shown in the units the page reads it in: a fraction as a
    // percentage, which is how a room is talked about. `scale` takes the shown value back to
    // the parameter's own units.
    const auto bind = [this] (Ui::NumberBox& box, const char* id, float scale, float low, float high,
                              float fallback, int decimals, const juce::String& unit)
    {
        box.setRange (low, high, fallback, decimals, unit);
        box.setJustification (juce::Justification::centred);
        box.onChange = [this, id, scale] (float shown) { value (id, shown / scale); };
        box.onGesture = [this, id] (bool begin) { gesture (id, begin); };
        addAndMakeVisible (box);
    };

    bind (mix, ParamID::physRoomMix, 100.0f, 0.0f, 100.0f, 35.0f, 0, "%");
    bind (size, ParamID::physRoomSize, 100.0f, 0.0f, 100.0f, 45.0f, 0, "%");
    bind (damping, ParamID::physRoomDamping, 100.0f, 0.0f, 100.0f, 40.0f, 0, "%");
    bind (drive, ParamID::physDrive, 1.0f, -18.0f, 30.0f, 0.0f, 1, "DB");
    bind (cabinetX, ParamID::physCabX, 100.0f, 0.0f, 100.0f, 50.0f, 0, "%");
    bind (cabinetY, ParamID::physCabY, 100.0f, 0.0f, 100.0f, 0.0f, 0, "%");
    bind (cabinetAngle, ParamID::physCabAngle, 1.0f, -90.0f, 90.0f, 0.0f, 0, degree);
    bind (cabinetTilt, ParamID::physCabTilt, 1.0f, 0.0f, Physics::maxTiltDegrees, 0.0f, 0, degree);

    // The room microphones' places are fractions of the floor, shown as percentages of it.
    const std::array<const char*, 2> xIDs { ParamID::physRoomMicX, ParamID::physRoomMic2X };
    const std::array<const char*, 2> yIDs { ParamID::physRoomMicY, ParamID::physRoomMic2Y };

    for (size_t i = 0; i < micX.size(); ++i)
    {
        micX[i] = std::make_unique<Ui::NumberBox>();
        micY[i] = std::make_unique<Ui::NumberBox>();

        bind (*micX[i], xIDs[i], 100.0f, 0.0f, 100.0f, Physics::defaultRoomMics[i].x * 100.0f, 0, "%");
        bind (*micY[i], yIDs[i], 100.0f, 0.0f, 100.0f, Physics::defaultRoomMics[i].y * 100.0f, 0, "%");
    }

    drive.setTooltip ("Level-matched speaker drive (coil heating and cone breakup)");
    placement.setTooltip ("Cabinet placement preset (free when moved manually)");
    placement.onClick = [this] { showPlacementMenu(); };
    addAndMakeVisible (placement);

    mode.setOptions ({ "MONO", "PAIR" });
    mode.setStyle (false, 8.5f);
    mode.setTitle ("Room microphones");
    mode.setTooltip ("Single room mic or spaced stereo pair");
    mode.onSelect = [this] (int index) { value (ParamID::physRoomMicMode, (float) index); };
    addAndMakeVisible (mode);

    pattern.setTooltip ("Polar pattern for room microphones");
    pattern.onClick = [this] { showPatternMenu(); };
    addAndMakeVisible (pattern);

    setTitle ("Room parameters");
    setSize (designWidth, designHeight);
}

RoomList::~RoomList() = default;

void RoomList::value (const char* parameterID, float v)
{
    if (onParameter)
        onParameter (parameterID, v);
}

void RoomList::gesture (const char* parameterID, bool begin)
{
    if (onGesture)
        onGesture (parameterID, begin);
}

void RoomList::showPatternMenu()
{
    juce::PopupMenu menu;

    for (int p = 0; p < Physics::numRoomMicPatterns; ++p)
    {
        juce::PopupMenu::Item item (juce::String (Physics::roomMicPatternNames[(size_t) p]).toUpperCase());
        item.setTicked (p == settings.roomMicPattern);
        item.setAction ([this, p] { value (ParamID::physRoomMicPattern, (float) p); });
        menu.addItem (item);
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&pattern));
}

void RoomList::showPlacementMenu()
{
    juce::PopupMenu menu;
    const auto current = presetIndexFor (settings);

    for (int p = 0; p < Physics::numPlacements; ++p)
    {
        juce::PopupMenu::Item item (juce::String (Physics::placementNames[(size_t) p]).toUpperCase());
        item.setTicked (p == current);
        item.setAction ([this, p] { if (onPlacement) onPlacement (p); });
        menu.addItem (item);
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&placement));
}

void RoomList::setState (const PhysicalCabinet::Settings& next, const Figures& nextFigures)
{
    const auto changed = ! (next == settings)
                      || ! juce::exactlyEqual (nextFigures.rt60, figures.rt60)
                      || nextFigures.reflections != figures.reflections
                      || nextFigures.monoOutput != figures.monoOutput
                      || nextFigures.dualMono != figures.dualMono
                      || ! juce::exactlyEqual (nextFigures.roomMicDistance, figures.roomMicDistance)
                      || ! juce::exactlyEqual (nextFigures.room.width, figures.room.width)
                      || ! juce::exactlyEqual (nextFigures.room.depth, figures.room.depth)
                      || ! juce::exactlyEqual (nextFigures.room.height, figures.room.height);

    settings = next;
    figures = nextFigures;

    mix.setValue (settings.roomMix * 100.0f);
    size.setValue (settings.roomSize * 100.0f);
    damping.setValue (settings.roomDamping * 100.0f);
    drive.setValue (settings.driveDb);
    cabinetX.setValue (settings.cabX * 100.0f);
    cabinetY.setValue (settings.cabY * 100.0f);
    cabinetAngle.setValue (settings.cabAngleDegrees);
    cabinetTilt.setValue (settings.cabTiltDegrees);

    const auto preset = presetIndexFor (settings);
    // A cabinet moved by hand is on no preset: it stands free, which is what the chooser says, rather
    // than the name of the nearest preset.
    placement.setText (preset >= 0 ? juce::String (Physics::placementNames[(size_t) preset]).toUpperCase()
                                   : juce::String ("FREE"));
    mode.setSelected (settings.roomMicMode);

    // A mono output or Dual Mono routing has no stereo room pair: hold MODE at MONO and explain why.
    const auto locked = nextFigures.monoOutput || nextFigures.dualMono;
    mode.setLocked (locked);
    mode.setTooltip (nextFigures.dualMono ? "Locked to mono in Dual Mono mode"
                     : (nextFigures.monoOutput ? "Locked to mono while plugin output is mono"
                                               : "Single room mic or spaced stereo pair"));

    // Microphone B is in the room only as a pair, so its places are dimmed while it is not.
    const auto pair = settings.roomMicMode == 1;

    for (size_t i = 0; i < micX.size(); ++i)
    {
        micX[i]->setValue (settings.roomMics[i].x * 100.0f);
        micY[i]->setValue (settings.roomMics[i].y * 100.0f);
        micX[i]->setDimmed (i == 1 && ! pair);
        micY[i]->setDimmed (i == 1 && ! pair);
    }

    const auto p = juce::jlimit (0, Physics::numRoomMicPatterns - 1, settings.roomMicPattern);
    pattern.setText (juce::String (Physics::roomMicPatternNames[(size_t) p]).toUpperCase());

    if (changed)
        repaint();
}

std::vector<RoomList::Group> RoomList::groups()
{
    // Each cell names its row and its place across the group. Rows a group does not use are simply
    // absent, so a group is only as tall as its rows, and no group has more than rowsPerGroup.
    return {
        { "SPACE", percentWidth, {
            { 0, 0.0f, percentWidth, "MIX", &mix },
            { 1, 0.0f, percentWidth, "SIZE", &size },
            { 2, 0.0f, percentWidth, "DAMPING", &damping } } },

        { "SPEAKER", driveWidth, {
            { 0, 0.0f, driveWidth, "DRIVE", &drive, -1, driveLabelWidth } } },

        // Where it stands is one row, X then Y; then the way it faces and how far it leans back.
        { "CABINET", cabinetWidth, {
            { 0, 0.0f, labelWidth + halfOf (cabinetWidth), "POSITION", &cabinetX, -1, labelWidth, "X" },
            { 0, labelWidth + halfOf (cabinetWidth), halfOf (cabinetWidth), {}, &cabinetY, -1, 0.0f, "Y" },
            { 1, 0.0f, cabinetWidth, "ANGLE", &cabinetAngle },
            { 2, 0.0f, cabinetWidth, "TILT", &cabinetTilt },
            { 3, 0.0f, cabinetWidth, "PLACE", &placement } } },

        // Each microphone's place is one row, X then Y, A over B. MODE and PATTERN are both
        // microphones' own, and span the group.
        { "ROOM MICS", roomMicWidth, {
            { 0, 0.0f, labelWidth + halfOf (roomMicWidth), "MIC A", micX[0].get(), -1, labelWidth, "X" },
            { 0, labelWidth + halfOf (roomMicWidth), halfOf (roomMicWidth), {}, micY[0].get(), -1, 0.0f, "Y" },
            { 1, 0.0f, labelWidth + halfOf (roomMicWidth), "MIC B", micX[1].get() },
            { 1, labelWidth + halfOf (roomMicWidth), halfOf (roomMicWidth), {}, micY[1].get(), -1, 0.0f },
            { 2, 0.0f, roomMicWidth, "MODE", &mode },
            { 3, 0.0f, roomMicWidth, "PATTERN", &pattern } } },

        { "MEASURED", measuredWidth, {
            { 0, 0.0f, measuredWidth, "SIZE", nullptr, 0 },
            { 1, 0.0f, measuredWidth, "RT60", nullptr, 1 },
            { 2, 0.0f, measuredWidth, "REFL", nullptr, 2 },
            { 3, 0.0f, measuredWidth, "MIC DIST", nullptr, 3 } } },
    };
}

void RoomList::resized()
{
    float x = inner;

    for (const auto& group : groups())
    {
        for (const auto& cell : group.cells)
            if (cell.control != nullptr)
                cell.control->setBounds (fieldOf (cellRect (x, cell.row, cell.left, cell.width), cell.labelWidth).toNearestInt());

        x += group.width + gutter;
    }
}

void RoomList::paint (juce::Graphics& g)
{
    // No ground of its own: the page paints the inspector's ground, which stays put while the two
    // inspectors fade in and out over it (see PhysicsPanel::updateSidePanels).
    Sheet::drawHeading (g, { inner, titleTop, panelWidth - 2.0f * inner, headingHeight }, "ROOM PARAMETERS");

    float x = inner;

    for (const auto& group : groups())
    {
        Sheet::drawHeading (g, { x, groupsTop, group.width, headingHeight }, group.heading);

        for (const auto& cell : group.cells)
        {
            const auto rect = cellRect (x, cell.row, cell.left, cell.width);

            // A column's name sits in the heading band, over the field it names.
            if (cell.hint.isNotEmpty())
            {
                const auto field = fieldOf (rect, cell.labelWidth);
                Sheet::drawHint (g, { x, groupsTop, group.width, headingHeight }, field.getX(), field.getWidth(), cell.hint);
            }

            if (cell.label.isNotEmpty())
                Sheet::drawLabel (g, rect.withWidth (cell.labelWidth), cell.label);

            // A cell with no control is a figure the room measures: text, with no field round it.
            if (cell.readout >= 0)
            {
                juce::String shown;

                switch (cell.readout)
                {
                    // No spaces round the multiplication signs: the room's three sides are the widest
                    // text in the inspector, and they must fit the MEASURED column beside its label.
                    case 0:  shown = metres (figures.room.width) + times + metres (figures.room.depth) + times
                                     + metres (figures.room.height) + " M"; break;
                    case 1:  shown = juce::String (figures.rt60, 2) + " S"; break;
                    case 2:  shown = juce::String (figures.reflections); break;
                    default: shown = metres (figures.roomMicDistance) + " M"; break;
                }

                text (g, shown, rect.withTrimmedLeft (cell.labelWidth), mono (9.5f), Theme::phDim(), juce::Justification::centred);
            }
        }

        x += group.width + gutter;
    }
}

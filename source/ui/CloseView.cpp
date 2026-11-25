#include "CloseView.h"

#include "MicStrip.h"
#include "Style.h"

#include <cmath>

using namespace Ui;

namespace
{
    const juce::String dot = juce::String::fromUTF8 ("\xc2\xb7");
    const juce::String times = juce::String::fromUTF8 ("\xc3\x97");

    /** The microphone's offsets on the baffle are held to the parameters' own ranges. */
    constexpr float maxOffsetX = 0.40f, maxOffsetY = 0.60f;

    /** A marker that lands within a centimetre and a half of a cone's centre snaps to it:
        "dead centre of the cap" is a position people ask for by name. */
    constexpr float snapRadiusM = 0.015f;

    constexpr float markerRadius = 8.0f;

}

//==============================================================================
CloseView::CloseView()
{
    setTitle ("Close microphones");
    setSize (designWidth, designHeight);
}

void CloseView::setState (const PhysicalCabinet::Settings& newSettings, const Physics::CabinetLayout& newLayout,
                          int selectedSlot)
{
    const auto changed = ! (newSettings == settings) || newLayout != layout || selectedSlot != selected;

    settings = newSettings;
    layout = newLayout;
    selected = juce::jlimit (0, CabinetSettings::maxMics - 1, selectedSlot);

    if (changed)
        repaint();
}

//==============================================================================
float CloseView::frontScale() const
{
    const auto box = frontBox();
    return juce::jmin (box.getWidth() / juce::jmax (0.1f, layout.widthM),
                       box.getHeight() / juce::jmax (0.1f, layout.heightM));
}

juce::Point<float> CloseView::frontPoint (float xM, float yM) const
{
    const auto centre = frontBox().getCentre();
    const auto scale = frontScale();
    return { centre.x + xM * scale, centre.y - yM * scale };
}

juce::Point<float> CloseView::frontToMetres (juce::Point<float> p) const
{
    const auto centre = frontBox().getCentre();
    const auto scale = frontScale();
    return { (p.x - centre.x) / scale, (centre.y - p.y) / scale };
}

int CloseView::markerAt (juce::Point<float> p) const
{
    // The selected one first, so a pair of microphones on top of each other can be taken
    // apart from the one that is showing.
    int found = -1;

    for (int i = 0; i < CabinetSettings::maxMics; ++i)
    {
        if (i != 0 && ! settings.mics[(size_t) i].enabled)
            continue;

        const auto at = frontPoint (settings.mics[(size_t) i].offsetXCm * 0.01f, settings.mics[(size_t) i].offsetYCm * 0.01f);

        if (at.getDistanceFrom (p) <= markerRadius + 3.0f)
        {
            if (found < 0 || i == selected)
                found = i;
        }
    }

    return found;
}

//==============================================================================
void CloseView::setPresentation (float scale, float alpha)
{
    if (juce::exactlyEqual (scale, presentationScale) && juce::exactlyEqual (alpha, presentationAlpha))
        return;

    presentationScale = scale;
    presentationAlpha = alpha;
    repaint();
}

void CloseView::paint (juce::Graphics& g)
{
    const Ui::PresentationScope presented (g, getLocalBounds().toFloat(), presentationScale, presentationAlpha);

    g.setColour (Theme::phWell());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 2.0f);

    text (g, "FRONT " + dot + " DRAG A MIC", { 14.0f, 13.0f, 300.0f, 12.0f }, spaced (bold (9.0f), 1.2f), Theme::phLabel());

    drawFront (g);
    drawProfile (g);
    drawReadouts (g);
}

void CloseView::drawFront (juce::Graphics& g)
{
    const auto box = frontBox();
    const auto scale = frontScale();
    const auto baffleWidth = layout.widthM * scale, baffleHeight = layout.heightM * scale;
    const auto baffle = juce::Rectangle<float> (baffleWidth, baffleHeight).withCentre (box.getCentre());

    g.setColour (Theme::phTile());
    g.fillRoundedRectangle (baffle, 2.0f);

    // The grille's edge: the cloth sits a few millimetres in from the frame, so a cone is
    // never drawn to the very edge of the baffle.
    g.setColour (Theme::phRule());
    g.drawRoundedRectangle (baffle.reduced (4.0f), 2.0f, 1.0f);

    g.setColour (Theme::phInk().withAlpha (0.85f));
    g.drawRoundedRectangle (baffle, 2.0f, 1.5f);

    // The cones, each at its own size and place. Drawn as the cone's rim and a dust cap, so
    // a cone reads as a cone rather than a hole.
    for (int i = 0; i < layout.count; ++i)
    {
        const auto& d = layout.drivers[(size_t) i];
        const auto r = Physics::sizeDiametersM[(size_t) d.size] * 0.5f * scale;
        const auto c = frontPoint (d.x, d.y);

        const auto cone = juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (c);
        g.setColour (Theme::phWell());
        g.fillEllipse (cone);
        g.setColour (Theme::phTrack());
        g.drawEllipse (cone, 1.0f);

        g.setColour (Theme::phTrack().withAlpha (0.6f));
        g.fillEllipse (juce::Rectangle<float> (r * 0.36f, r * 0.36f).withCentre (c));
    }

    // The baffle's dimensions, under it, as the cabinet builder states them.
    {
        const auto label = juce::String (juce::roundToInt (layout.widthM * 100.0f)) + " " + times + " "
                         + juce::String (juce::roundToInt (layout.heightM * 100.0f)) + " CM";
        text (g, label, { baffle.getX(), baffle.getBottom() + 8.0f, baffle.getWidth(), 12.0f },
              mono (9.0f), Theme::phDim(), juce::Justification::centred);
    }

    // The microphones. Only the ones on are drawn; the selected one in the accent, the
    // others in the secondary grey, each numbered where it stands.
    for (int i = 0; i < CabinetSettings::maxMics; ++i)
    {
        if (i != 0 && ! settings.mics[(size_t) i].enabled)
            continue;

        const auto& mic = settings.mics[(size_t) i];
        const auto at = frontPoint (mic.offsetXCm * 0.01f, mic.offsetYCm * 0.01f);
        const auto isSelected = i == selected;

        const auto head = juce::Rectangle<float> (2.0f * markerRadius, 2.0f * markerRadius).withCentre (at);
        g.setColour (isSelected ? Theme::accent() : Theme::phDim());
        g.fillEllipse (head);
        g.setColour (Theme::phWell());
        g.drawEllipse (head, 1.5f);

        text (g, juce::String (i + 1), head, mono (8.5f), Theme::phWell(), juce::Justification::centred);
    }
}

void CloseView::drawProfile (juce::Graphics& g)
{
    const auto box = profileBox();
    const auto baffleX = box.getX() + 18.0f;
    const auto centreY = box.getY() + 96.0f + 14.0f;

    drawTitle (g, { box.getX(), 13.0f, box.getWidth(), 12.0f }, "SIDE", 9.0f);

    // The baffle as a line, its grille as the band in front of it.
    const auto halfHeight = layout.heightM * 0.5f * 100.0f * profileHeightPx;
    const auto grilleDepthPx = layout.grilleDepthM * 100.0f * profileDistancePx;

    g.setColour (Theme::phTrack().withAlpha (0.8f));
    g.fillRect (juce::Rectangle<float> (grilleDepthPx, 2.0f * halfHeight).withPosition (baffleX - grilleDepthPx, centreY - halfHeight));

    g.setColour (Theme::phInk());
    g.drawLine (baffleX, centreY - halfHeight, baffleX, centreY + halfHeight, 1.5f);

    // Distance, to scale, as ticks off the baffle at 0, 10, 20 and 30 centimetres.
    {
        const auto baseline = centreY + halfHeight + 10.0f;
        g.setColour (Theme::phRule());
        g.drawLine (baffleX, baseline - 4.0f, baffleX + 30.0f * profileDistancePx, baseline - 4.0f, 1.0f);

        for (int cm : { 0, 10, 20, 30 })
        {
            const auto x = baffleX + (float) cm * profileDistancePx;
            g.setColour (Theme::phRule());
            g.drawLine (x, baseline - 8.0f, x, baseline - 4.0f, 1.0f);
            text (g, juce::String (cm), juce::Rectangle<float> (20.0f, 10.0f).withCentre ({ x, baseline + 4.0f }),
                  mono (7.5f), Theme::phFaint(), juce::Justification::centred);
        }

        text (g, "CM", { baffleX + 34.0f * profileDistancePx, baseline - 2.0f, 20.0f, 10.0f }, mono (7.5f), Theme::phFaint());
    }

    // Each microphone on: out from the baffle at its distance and up or down by its height,
    // its capsule turned by its angle, and a dotted line back to the baffle so the distance
    // is the thing you read.
    for (int i = 0; i < CabinetSettings::maxMics; ++i)
    {
        if (i != 0 && ! settings.mics[(size_t) i].enabled)
            continue;

        const auto& mic = settings.mics[(size_t) i];
        const auto isSelected = i == selected;
        const auto x = baffleX + mic.distanceCm * profileDistancePx;
        const auto y = centreY - mic.offsetYCm * profileHeightPx;
        const auto head = juce::Point<float> (x, y);
        const auto colour = isSelected ? Theme::accent() : Theme::phDim();

        juce::Path stand, dashed;
        stand.startNewSubPath (baffleX, y);
        stand.lineTo (x, y);
        const float dashes[] = { 2.0f, 2.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, stand, dashes, 2);
        g.setColour (colour.withAlpha (0.5f));
        g.fillPath (dashed);

        // The capsule's axis points at the baffle at zero, and turns with the angle.
        const auto radians = juce::degreesToRadians (mic.angleDegrees);
        const auto axis = juce::Point<float> (-std::cos (radians), std::sin (radians)) * 13.0f;
        g.setColour (colour);
        g.drawLine ({ head, head + axis }, 2.0f);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (head));
        text (g, juce::String (i + 1), juce::Rectangle<float> (12.0f, 10.0f).withCentre (head + juce::Point<float> (0.0f, -10.0f)),
              mono (7.5f), colour, juce::Justification::centred);
    }
}

void CloseView::drawReadouts (juce::Graphics& g)
{
    const auto& mic = settings.mics[(size_t) selected];
    const auto& spec = Physics::mics[(size_t) juce::jlimit (0, Physics::numMics - 1, mic.model)];
    const auto distance = mic.distanceCm * 0.01f;

    // The selected microphone's own figures, under its profile, in the same rows the page
    // uses for every readout.
    auto row = juce::Rectangle<float> (556.0f, 288.0f, 148.0f, 17.0f);
    const auto next = [&row] { auto r = row; row.translate (0.0f, 17.0f); return r; };

    drawTitle (g, { 556.0f, 272.0f, 148.0f, 10.0f }, "MIC " + juce::String (selected + 1) + " " + dot + " "
               + juce::String (spec.name).toUpperCase(), 8.0f);

    drawReadout (g, next(), "PATTERN", Ui::Mics::patternName (spec.polar), Theme::phInk());
    drawReadout (g, next(), "PROX", "+" + juce::String (Ui::Mics::proximityDb (spec, distance), 1) + " DB", Theme::phInk());
    drawReadout (g, next(), "X / Y", juce::String (mic.offsetXCm, 1) + " / " + juce::String (mic.offsetYCm, 1), Theme::phInk());
    drawReadout (g, next(), "DIST", juce::String (mic.distanceCm, 1) + " CM", Theme::accent());
    drawReadout (g, next(), "ANGLE", juce::String (juce::roundToInt (mic.angleDegrees)) + juce::String::fromUTF8 ("\xc2\xb0"),
                 Theme::phInk());
}

//==============================================================================
void CloseView::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (markerAt (e.position) >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void CloseView::mouseDown (const juce::MouseEvent& e)
{
    const auto marker = markerAt (e.position);

    if (marker < 0)
        return;

    dragging = marker;

    if (onSelected)
        onSelected (marker);

    if (onMoveGesture)
        onMoveGesture (marker, true);

    mouseDrag (e);
}

void CloseView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0)
        return;

    auto at = frontToMetres (e.position);
    at.x = juce::jlimit (-maxOffsetX, maxOffsetX, at.x);
    at.y = juce::jlimit (-maxOffsetY, maxOffsetY, at.y);

    for (int i = 0; i < layout.count; ++i)
    {
        const auto& d = layout.drivers[(size_t) i];

        if (std::hypot (at.x - d.x, at.y - d.y) < snapRadiusM)
            at = { d.x, d.y };
    }

    if (onMoved)
        onMoved (dragging, at.x * 100.0f, at.y * 100.0f);
}

void CloseView::mouseUp (const juce::MouseEvent&)
{
    if (dragging < 0)
        return;

    const auto slot = dragging;
    dragging = -1;

    if (onMoveGesture)
        onMoveGesture (slot, false);
}

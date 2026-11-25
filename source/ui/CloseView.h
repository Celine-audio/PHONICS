#pragma once

#include "Controls.h"
#include "dsp/PhysicalCabinet.h"

#include <functional>

/**
    The close view: the cabinet's front, large, with every enabled microphone drawn over it
    where it stands, and the side of the cabinet beside it with each microphone at its own
    distance and angle.

    **The baffle is drawn from the layout the model runs.** Cones are where the layout puts
    them and at their size, and a marker is at the offset the microphone's parameters hold,
    so the picture and the sound are the same numbers. Drag a marker to move its microphone;
    the one being dragged becomes the selected one.

    Paint and drag only. The page hands it the settings and the selection, and reports each
    edit through a callback, so this view never writes a parameter itself.
*/
class CloseView : public juce::Component
{
public:
    CloseView();

    /** Shows `settings` with `selectedSlot` as the microphone being edited. */
    void setState (const PhysicalCabinet::Settings&, const Physics::CabinetLayout&, int selectedSlot);

    std::function<void (int slot)> onSelected;
    std::function<void (int slot, bool begin)> onMoveGesture;
    std::function<void (int slot, float xCm, float yCm)> onMoved;

    /** How the view is drawn while the page moves it between the two views: a scale about its
        centre and an opacity. Both are 1 when it is at rest. */
    void setPresentation (float scale, float alpha);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    /** The pane's size in the design, which the page lays it out at. */
    static constexpr int designWidth = 716, designHeight = 422;

private:
    /** The baffle's box, and the scale that fits the layout into it. */
    juce::Rectangle<float> frontBox() const { return { 30.0f, 44.0f, 470.0f, 340.0f }; }
    float frontScale() const;
    juce::Point<float> frontPoint (float xM, float yM) const;
    juce::Point<float> frontToMetres (juce::Point<float>) const;

    /** The side profile: the baffle's plane, and the scales the distance and height are
        drawn at. Distance is horizontal so a microphone's distance reads off the same scale
        for every microphone. */
    juce::Rectangle<float> profileBox() const { return { 556.0f, 40.0f, 148.0f, 210.0f }; }
    static constexpr float profileDistancePx = 3.2f;   // per centimetre
    static constexpr float profileHeightPx = 1.6f;     // per centimetre

    int markerAt (juce::Point<float>) const;

    void drawFront (juce::Graphics&);
    void drawProfile (juce::Graphics&);
    void drawReadouts (juce::Graphics&);

    PhysicalCabinet::Settings settings;
    Physics::CabinetLayout layout;
    int selected = 0;

    int dragging = -1;

    float presentationScale = 1.0f, presentationAlpha = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CloseView)
};

#pragma once

#include "Controls.h"
#include "dsp/PhysicalCabinet.h"

/**
    The room: the cabinet standing in it, the close microphone in front of a cone,
    and the room microphone out on the floor -- all at the room's real dimensions, from
    `Physics::roomFor`, which is what the tail is built from.

    **The inset is the control.** Top left, the cabinet's front at the scale of its own
    metres, with every cone at its position; the capsule is dragged there. The isometric
    room beside it is the same capsule seen from across the room, so "over this cone"
    and "between the two" are two pictures in both.

    Paint-only apart from that drag and the placement buttons. The page hands it the
    settings it draws, so it never reads a parameter itself.
*/
class RoomView : public juce::Component
{
public:
    RoomView();

    struct Figures
    {
        float rt60 = 0.0f;
        int reflections = 0;
    };

    void setState (const PhysicalCabinet::Settings&, const Physics::CabinetLayout&, Figures);

    std::function<void (float xCm, float yCm)> onMicrophoneMoved;
    std::function<void()> onDragStarted, onDragEnded;
    std::function<void (int)> onPlacementChosen;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    /** The pane's size in the design, which is the size the page lays it out at. */
    static constexpr int designWidth = 716, designHeight = 422;

private:
    struct Iso
    {
        juce::Point<float> origin;
        float scale = 1.0f;

        juce::Point<float> operator() (float x, float y, float z) const noexcept
        {
            return { origin.x + (x - y) * 0.866f * scale, origin.y + ((x + y) * 0.5f - z) * scale };
        }
    };

    Iso projection (const Physics::RoomSpec&) const;

    /** The front inset: the baffle fitted to its square, and the conversions. */
    juce::Rectangle<float> insetBox() const { return { 14.0f, 58.0f, 122.0f, 122.0f }; }
    juce::Rectangle<float> baffleInInset() const;
    juce::Point<float> insetPoint (float xM, float yM) const;
    juce::Point<float> insetToMetres (juce::Point<float>) const;
    int aimedCone() const;

    void drawRoom (juce::Graphics&);
    void drawInset (juce::Graphics&);
    void drawStrips (juce::Graphics&);

    PhysicalCabinet::Settings settings;
    Physics::CabinetLayout layout;
    Figures figures;

    Ui::Segments placement;
    bool dragging = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RoomView)
};

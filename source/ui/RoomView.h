#pragma once

#include "Controls.h"
#include "dsp/PhysicalCabinet.h"

#include <functional>
#include <memory>

/**
    The room view: the room in isometric, with the cabinet standing in it turned as the
    placement says, the room microphone where the model puts it, and the first reflections
    travelling from the cabinet's front to the walls and on to the room microphone.

    **Every position in the picture comes from the model's own functions.** The room is
    `Physics::roomFor`, the cabinet is `Physics::placeCabinet`, the room microphone is
    `Room::roomMicrophonePosition`, and the reflections are the six first-order images of
    the cabinet's source in those walls. So "the mic is in front of the cabinet" is the
    same statement the reflections are built from.

    **Two ways to move the cabinet.** Drag its body across the floor, or drag the round
    handle in front of it to turn it. Both report a fraction of the floor and an angle, and
    the page writes them as parameters; this view never does.

    **The animation** is the sound's shape, not decoration: concentric wavefronts leave the
    cabinet's front, stronger in front than behind, and pulses run along the first
    reflections in order of their length. It runs only while the view is on screen, from a
    vertical-blank attachment that is created when the view shows and destroyed when it
    does not.
*/
class RoomView : public juce::Component
{
public:
    RoomView();
    ~RoomView() override;

    struct Figures
    {
        float rt60 = 0.0f;
        int reflections = 0;
    };

    void setState (const PhysicalCabinet::Settings&, const Physics::CabinetLayout&, Figures);

    /** Where the cabinet's centre is dragged to, as fractions of the free floor. */
    std::function<void (float cabX, float cabY)> onCabinetMoved;

    /** The cabinet's angle, degrees, while the handle is dragged. */
    std::function<void (float degrees)> onCabinetTurned;

    /** Brackets a drag of the cabinet or its handle, so the host sees one gesture. */
    std::function<void (bool begin)> onDragGesture;

    std::function<void (int)> onPlacementChosen;

    /** Moves the animation to `seconds` on the monotonic clock. The vertical-blank
        attachment calls this while the view shows; a test calls it to draw a given frame. */
    void advance (double seconds);

    /** How the view is drawn while the page moves it between the two views: a scale about its
        centre and an opacity. Both are 1 when it is at rest. */
    void setPresentation (float scale, float alpha);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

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

        /** The floor point under a screen point: the inverse of the projection at z = 0. */
        juce::Point<float> floorAt (juce::Point<float> p) const noexcept
        {
            const auto u = (p.x - origin.x) / (0.866f * scale);
            const auto v = (p.y - origin.y) / (0.5f * scale);
            return { (u + v) * 0.5f, (v - u) * 0.5f };
        }
    };

    Iso projection (const Physics::RoomSpec&) const;

    /** The room as the cabinet stands in it. */
    Physics::RoomSpec placed() const;

    void drawRoom (juce::Graphics&, const Physics::RoomSpec&, const Iso&);
    void drawWavefronts (juce::Graphics&, const Physics::RoomSpec&, const Iso&);
    void drawCabinet (juce::Graphics&, const Physics::RoomSpec&, const Iso&);
    void drawReflections (juce::Graphics&, const Physics::RoomSpec&, const Iso&);
    void drawMicrophones (juce::Graphics&, const Physics::RoomSpec&, const Iso&);
    void drawHandle (juce::Graphics&, const Physics::RoomSpec&, const Iso&);
    void drawStrips (juce::Graphics&, const Physics::RoomSpec&);

    void updateAnimation();

    PhysicalCabinet::Settings settings;
    Physics::CabinetLayout layout;
    Figures figures;

    Ui::Segments placement;

    float presentationScale = 1.0f, presentationAlpha = 1.0f;

    enum class Drag { none, move, turn };
    Drag drag = Drag::none;
    juce::Point<float> grabOffset;

    double time = 0.0;
    std::unique_ptr<juce::VBlankAttachment> vblank;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RoomView)
};

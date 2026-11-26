#pragma once

#include "Controls.h"
#include "physics/Physics.h"

/**
    The builder: the cabinet drawn as a maker draws one, a front and a side elevation side by side
    at one scale -- the baffle with the speakers and ports on it, and beside it the box in profile,
    with its slant, the speakers' depth behind the baffle and each port's tube at its length.
    Speakers and ports are added in the lists beside it (`DriverList`, `PortList`); here they are
    moved.

    - **Drag a speaker** to move it; drag it off the baffle and let go to take it out.
      Right-click one for its size, or to remove it.
    - **Drag a front port** to move it. A port in the back is drawn dashed, as though seen
      through the box, and is moved in the port list.
    - **A slanted front** is drawn as a fold across the middle of the baffle, with its angle:
      above it the baffle leans back.
    - **Drag a handle** to resize the box. The baffle stays centred, so a handle moves its
      edge and the opposite one together, and the drawing holds its scale and its place until
      the drag ends rather than moving under the pointer. The side view's handle, on the back,
      sets the depth.
    - **Hold shift** to snap: to another speaker's row or column, and to the centre lines.

    Cones cannot overlap and cannot hang off the edge; a move that would do either stops
    where it last was legal. Every edit is a whole layout handed to `onLayoutChanged`,
    which the page sends to the processor -- this keeps no state the processor does not.
*/
class CabBuilder : public juce::Component
{
public:
    CabBuilder();

    struct Description
    {
        juce::String material;
        bool sealed = true;
        bool openBack = false;

        /** The board's thickness, metres: drawn as the panels' inner edge in both views. */
        float panelM = 0.018f;
    };

    void setLayout (const Physics::CabinetLayout&, const Description&);

    /** The speaker the table should mark: the one being dragged, or the last one touched. */
    int getHighlightedCone() const noexcept { return highlighted; }

    /** Marks a speaker from outside the builder: the driver list's selection, so a row picked in the
        list is the cone lit on the baffle. */
    void setHighlightedCone (int cone) { setHighlight (cone); }

    std::function<void (const Physics::CabinetLayout&)> onLayoutChanged;
    std::function<void()> onHighlightChanged;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    /** The builder's size in the design: the page gives it the height the right half has under its
        title, down to the page's bottom edge. */
    static constexpr int designWidth = 300, designHeight = 626;

    /** Whether a speaker of this size can sit at this point of this layout, ignoring
        cone `except`: on the baffle, clear of every other cone and of the front ports. Public
        so the tests can hold the builder to it. */
    static bool fits (const Physics::CabinetLayout&, int size, float x, float y, int except);

private:
    enum class Drag { none, cone, port, handle, depth };

    /** The caption at the builder's foot: two mono lines, bottom-aligned on the page's margin. The
        baffle keeps a gutter clear of it, so a speaker on the bottom edge is never drawn over the words. */
    static constexpr int captionLineHeight = 14;
    static constexpr int captionLines = 3;
    static constexpr int captionBand = captionLines * captionLineHeight + (captionLines - 1) * Ui::Space::cell;

    /** The column the baffle and the caption are centred in: its left edge and width. The left
        edge leaves room for the height's dimension line; the right, the same less the line itself,
        so the baffle sits in the middle of the builder. */
    static constexpr float baffleColumnLeft = 40.0f, baffleColumnWidth = (float) designWidth - baffleColumnLeft - 24.0f;

    /** Where the views may start: room above them for a view's name and its dimension line. */
    static constexpr float baffleTop = 48.0f;

    /** The baffle's box: the column's width, and the height the builder leaves under its title,
        above the caption and the gutter that separates them. */
    juce::Rectangle<float> baffleArea() const
    {
        const auto bottom = (float) (getHeight() - Ui::Space::outer - captionBand - Ui::Space::gutter);
        return { baffleColumnLeft, baffleTop, baffleColumnWidth, juce::jmax (100.0f, bottom - baffleTop) };
    }

    /** The space between the front view and the side view, pixels: beside it, or under it, where
        the side view's name and its depth's dimension line go. */
    static constexpr float sideGap = 36.0f, stackGap = 60.0f;

    /** Whether the side view goes under the front view rather than beside it: whichever draws the
        cabinet bigger. A wide box sits its two views one over the other; a tall one, side by side. */
    bool stackedViews() const;

    float pixelsPerMetre() const;

    /** The front view's centre: the pair of views centred in the column, or where it was when a
        resize began. */
    juce::Point<float> frontCentre() const;

    juce::Rectangle<float> baffleOnScreen() const;

    /** The side view: the box's depth across, its height up, the front on its left edge, beside
        the front view and level with it. */
    juce::Rectangle<float> sideOnScreen() const;

    /** The side view's handle, in the middle of its back edge: the depth. */
    juce::Rectangle<float> depthHandle() const;

    void paintSide (juce::Graphics&);
    juce::Point<float> toScreen (float xM, float yM) const;
    juce::Point<float> toMetres (juce::Point<float>) const;

    /** Eight handles: corners and mid-edges, clockwise from the top left. */
    juce::Rectangle<float> handle (int index) const;
    int handleAt (juce::Point<float>) const;
    int coneAt (juce::Point<float>) const;
    int portAt (juce::Point<float>) const;

    /** A port's outline on the baffle, in the builder's pixels. */
    juce::Rectangle<float> portOnScreen (const Physics::LayoutPort&) const;

    /** Snaps a position to the other cones' rows and columns and to the centre lines,
        recording the guides to draw. */
    juce::Point<float> snapped (juce::Point<float> metres, int except);

    void emit (const Physics::CabinetLayout&);
    void setHighlight (int);
    void showConeMenu (int cone);
    void showPortMenu (int port);

    Physics::CabinetLayout layout;
    Description description;
    int highlighted = -1;

    Drag drag = Drag::none;
    int dragCone = -1, dragPort = -1, dragSize = Physics::size12, dragHandle = -1;
    juce::Point<float> dragAt;          // the cone's centre during a drag, metres
    juce::Point<float> grabOffset;      // pointer to cone centre, metres
    bool dragLegal = false, dragOff = false;
    float frozenScale = 0.0f;           // held during a resize so the box does not slide
    juce::Point<float> frozenCentre;    // and the front view's centre, held with it
    bool frozenStacked = false;         // and the views' arrangement
    bool guideX = false, guideY = false;
    float guideXAt = 0.0f, guideYAt = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CabBuilder)
};

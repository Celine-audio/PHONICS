#pragma once

#include "Controls.h"
#include "physics/Physics.h"

/**
    The builder: the baffle at the scale of its own centimetres, and the speakers on
    it, placed by hand.

    - **Drag a size from the palette** onto the baffle to add a speaker there; a click on
      the palette only chooses which size the model picker above is talking about.
    - **Drag a speaker** to move it; drag it off the baffle and let go to take it out.
      Right-click one for its size, or to remove it.
    - **Drag a handle** to resize the box. The baffle stays centred, so a handle moves its
      edge and the opposite one together, and the drawing holds its scale until the drag
      ends rather than rescaling under the pointer.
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
    };

    void setLayout (const Physics::CabinetLayout&, const Description&);
    void setPaletteSize (int size);

    /** The speaker the table should mark: the one being dragged, or the last one touched. */
    int getHighlightedCone() const noexcept { return highlighted; }

    std::function<void (const Physics::CabinetLayout&)> onLayoutChanged;
    std::function<void (int size)> onPaletteChosen;
    std::function<void()> onHighlightChanged;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    /** The builder's size in the design: the page gives it the height the right half has below the
        cabinet's controls, down to the page's bottom edge. */
    static constexpr int designWidth = 440, designHeight = 607;

    /** Whether a speaker of this size can sit at this point of this layout, ignoring
        cone `except`: on the baffle and clear of every other cone. Public so the tests
        can hold the builder to it. */
    static bool fits (const Physics::CabinetLayout&, int size, float x, float y, int except);

private:
    enum class Drag { none, palette, cone, handle };

    juce::Rectangle<float> paletteTile (int size) const;
    /** The caption at the builder's foot: two mono lines, bottom-aligned on the page's margin. The
        baffle keeps a gutter clear of it, so a speaker on the bottom edge is never drawn over the words. */
    static constexpr int captionLineHeight = 12;
    static constexpr int captionBand = 2 * captionLineHeight + Ui::Space::cell;

    /** The column the baffle and the caption are centred in: its left edge and width. */
    static constexpr float baffleColumnLeft = 135.0f, baffleColumnWidth = 290.0f;

    /** The baffle's box: its left edge and width are the builder's, and its height is what the
        builder's height leaves under the palette's title, above the caption and the gutter that
        separates them, so a taller builder gives the baffle more room rather than leaving it at the old size. */
    juce::Rectangle<float> baffleArea() const
    {
        const auto bottom = (float) (getHeight() - Ui::Space::outer - captionBand - Ui::Space::gutter);
        return { baffleColumnLeft, 50.0f, baffleColumnWidth, juce::jmax (100.0f, bottom - 50.0f) };
    }

    float pixelsPerMetre() const;
    juce::Rectangle<float> baffleOnScreen() const;
    juce::Point<float> toScreen (float xM, float yM) const;
    juce::Point<float> toMetres (juce::Point<float>) const;

    /** Eight handles: corners and mid-edges, clockwise from the top left. */
    juce::Rectangle<float> handle (int index) const;
    int handleAt (juce::Point<float>) const;
    int coneAt (juce::Point<float>) const;

    /** Snaps a position to the other cones' rows and columns and to the centre lines,
        recording the guides to draw. */
    juce::Point<float> snapped (juce::Point<float> metres, int except);

    void emit (const Physics::CabinetLayout&);
    void setHighlight (int);
    void showConeMenu (int cone);

    Physics::CabinetLayout layout;
    Description description;
    int paletteSize = Physics::size12;
    int highlighted = -1;

    Drag drag = Drag::none;
    int dragCone = -1, dragSize = Physics::size12, dragHandle = -1;
    juce::Point<float> dragAt;          // the cone's centre during a drag, metres
    juce::Point<float> grabOffset;      // pointer to cone centre, metres
    bool dragLegal = false, dragOff = false;
    bool dragShown = false;             // a palette drag that has reached the baffle
    float frozenScale = 0.0f;           // held during a resize so the box does not slide
    bool guideX = false, guideY = false;
    float guideXAt = 0.0f, guideYAt = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CabBuilder)
};

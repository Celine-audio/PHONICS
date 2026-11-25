#pragma once

#include "CabinetColumn.h"
#include "Controls.h"
#include "dsp/CabinetSettings.h"

#include <functional>

/**
    ENCLOSURE: the box the speakers are in. Its outside size (W, H and D, their names over the
    fields in the heading's band), its front -- straight, or slanted and by how much -- whether the
    back is on and, when it is off, how much of it is open (an AC30's is about half), and what the
    panels are made of. Each is a field like the rest of the page's
    inspectors.

    A size or a slant is a whole layout handed to `onLayout`, like every edit to the cabinet, and
    the box is never made smaller than what is on its baffle; the back and the panels are
    parameters.
*/
class EnclosurePanel : public juce::Component
{
public:
    EnclosurePanel();

    void setState (const CabinetSettings&, const Physics::CabinetLayout&);

    std::function<void (const Physics::CabinetLayout&)> onLayout;
    std::function<void (const char* parameterID, float value)> onParameter;

    void paint (juce::Graphics&) override;
    void resized() override;

    enum Row { sizeRow, frontRow, backRow, panelsRow, rowCount };

    static constexpr int designWidth = CabinetColumn::width;
    static constexpr int designHeight = Ui::Space::sectionHeader + rowCount * Ui::Space::row;

    /** The slant a front is given when it is first made slanted, degrees. */
    static constexpr float defaultSlantDegrees = 10.0f;

private:
    void edit (Physics::CabinetLayout);
    void resizeBox (float Physics::CabinetLayout::* member, float centimetres);

    CabinetSettings settings;
    Physics::CabinetLayout layout;

    void showPanelsMenu();

    Ui::NumberBox width, height, depth, slant, openness;
    Ui::Segments front, back;

    /** The board the box is made of: a menu, because there are more boards than a row of segments
        can name -- the wood and its thickness, as the cabinets in the table are built. */
    Ui::Chooser panels { "Cabinet panels" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EnclosurePanel)
};

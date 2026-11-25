#pragma once

#include "CabinetColumn.h"
#include "Controls.h"
#include "dsp/CabinetSettings.h"

/**
    TECHNICAL: what the cabinet comes out to, which nothing here changes -- the air in the box and
    each cone's share of it, the speaker's resonance and the box's, the bottom it reaches, the
    speaker's linear excursion and the panels' ring -- as plain figures, two to a line, because
    they are measured rather than set. At its foot, how hard the cones are working, against their
    linear excursion.
*/
class TechnicalPanel : public juce::Component
{
public:
    TechnicalPanel();

    void setState (const CabinetSettings&, const Physics::CabinetLayout&);

    /** How hard the cones are working, against their linear excursion: 1 is the edge of it. */
    void setExcursion (float);

    void paint (juce::Graphics&) override;

    static constexpr int figureRows = 4;
    static constexpr int excursionHeight = 34;

    static constexpr int designWidth = CabinetColumn::width;
    static constexpr int designHeight = Ui::Space::sectionHeader + figureRows * Ui::Space::row + Ui::Space::gutter + excursionHeight;

private:
    /** Where the meter is: the foot of the panel. */
    juce::Rectangle<float> excursionArea() const;

    CabinetSettings settings;
    Physics::CabinetLayout layout;
    float excursion = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TechnicalPanel)
};

#pragma once

#include "physics/Physics.h"

#include <juce_core/juce_core.h>

#include <array>
#include <vector>

namespace Ui
{
    /** The microphones as the page names them: by family, and what each one reads as in a
        list. Shared by the microphone sheet, its model chooser and the tests, so they group
        and word a capsule the same way. */
    namespace Mics
    {
        /** The indices into `Physics::mics` of each family, in DYNAMIC, RIBBON, CONDENSER
            order, and the heading each family is given in a menu. */
        const std::array<std::vector<int>, 3>& families();
        const std::array<const char*, 3>& familyHeadings();

        /** "DYNAMIC 1": the family name for the microphone popup menu. */
        juce::String menuLabel (int micIndex);

        /** "INSPIRED BY SM57": the right-hand note in the popup menu, matching the speaker
            and cabinet lists. */
        juce::String inspiredByLabel (int micIndex);

        /** "DYN 1", "RBN 1" or "CND 1": the family's three letters and the capsule's number,
            short enough for a chooser in a sheet's column. */
        juce::String shortName (int micIndex);

        /** The capsule's pattern as the readouts name it: OMNI, CARD, HYPER or FIG 8. */
        juce::String patternName (float polar);

        /** The proximity lift of a capsule at `distanceM`, in decibels, as the readout shows it. */
        float proximityDb (const Physics::MicSpec& mic, float distanceM) noexcept;
    }
}

#include "MicCatalog.h"

#include <cmath>

namespace Ui::Mics
{
    const std::array<std::vector<int>, 3>& families()
    {
        // Grouped by the kind each capsule is, in the order the menu lists them. Built once:
        // the table is a constant, so the grouping never changes.
        static const auto grouped = [] ()
        {
            const std::array<const char*, 3> kinds { "Dynamic", "Ribbon", "Condenser" };
            std::array<std::vector<int>, 3> result;

            for (size_t f = 0; f < kinds.size(); ++f)
                for (int i = 0; i < Physics::numMics; ++i)
                    if (juce::String (Physics::mics[(size_t) i].kind) == kinds[f])
                        result[f].push_back (i);

            return result;
        }();

        return grouped;
    }

    const std::array<const char*, 3>& familyHeadings()
    {
        static constexpr std::array<const char*, 3> headings { "DYNAMIC", "RIBBON", "CONDENSER" };
        return headings;
    }

    juce::String menuLabel (int micIndex)
    {
        const auto& mic = Physics::mics[(size_t) juce::jlimit (0, Physics::numMics - 1, micIndex)];
        return juce::String (mic.name).toUpperCase();
    }

    juce::String inspiredByLabel (int micIndex)
    {
        const auto& mic = Physics::mics[(size_t) juce::jlimit (0, Physics::numMics - 1, micIndex)];
        return "INSPIRED BY " + juce::String (mic.inspiredBy).toUpperCase();
    }

    juce::String shortName (int micIndex)
    {
        const auto& mic = Physics::mics[(size_t) juce::jlimit (0, Physics::numMics - 1, micIndex)];
        const juce::String kind (mic.kind);

        const auto family = kind == "Dynamic" ? "DYN" : (kind == "Ribbon" ? "RBN" : "CND");
        return juce::String (family) + " " + juce::String (mic.name).fromLastOccurrenceOf (" ", false, false);
    }

    juce::String patternName (float polar)
    {
        if (polar < 0.3f)  return "OMNI";
        if (polar < 0.58f) return "CARD";
        if (polar < 0.72f) return "HYPER";
        return "FIG 8";
    }

    float proximityDb (const Physics::MicSpec& mic, float distanceM) noexcept
    {
        // The model's proximity effect is the gradient part's near field, taken over the cone's
        // surface. On a cone's axis that integral comes out exactly as a single point would at
        // sqrt(h^2 + a^2) -- the capsule's distance and the cone's radius -- so the lift at 100 Hz
        // is |1 - j g c / (w S)| for a gradient share g. Read on a twelve's axis.
        constexpr auto twelveRadius = 0.12f;
        const auto distance = juce::jmax (0.005f, distanceM);
        const auto reach = std::sqrt (distance * distance + twelveRadius * twelveRadius);
        const auto near = juce::jlimit (0.0f, 1.0f, mic.polar) * Physics::speedOfSound
                        / (juce::MathConstants<float>::twoPi * 100.0f * reach);
        return 10.0f * std::log10 (1.0f + near * near);
    }
}

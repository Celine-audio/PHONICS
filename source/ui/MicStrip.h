#pragma once

#include "Controls.h"
#include "dsp/PhysicalCabinet.h"

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace Ui
{
    /** The microphones as the page names them: by family, and what each one reads as in a
        list. Shared by the strip, the model chooser and the side profile, so they group
        and word a capsule the same way. */
    namespace Mics
    {
        /** The indices into `Physics::mics` of each family, in DYNAMIC, RIBBON, CONDENSER
            order, and the heading each family is given in a menu. */
        const std::array<std::vector<int>, 3>& families();
        const std::array<const char*, 3>& familyHeadings();

        /** "Dynamic 1 · SM57": the family name and the microphone it was drawn from. */
        juce::String menuLabel (int micIndex);

        /** The capsule's pattern as the readouts name it: OMNI, CARD, HYPER or FIG 8. */
        juce::String patternName (float polar);

        /** The proximity lift of a capsule at `distanceM`, in decibels, as the readout shows it. */
        float proximityDb (const Physics::MicSpec& mic, float distanceM) noexcept;
    }

    /** The row of close microphones: one slot per microphone, the four side by side. Each
        slot is an on/off square with its number, a model chooser, a level box and a
        polarity switch. A disabled slot is dimmed, but its chooser and level still answer,
        because a microphone is set up before it is switched on.

        Holds no parameters: it draws what `setState` gives it and reports every edit
        through a callback, so the page is the one place that writes to the processor. */
    class MicStrip : public juce::Component
    {
    public:
        MicStrip();
        ~MicStrip() override;

        /** Shows `settings`, with `selectedSlot` drawn as the one being edited. */
        void setState (const PhysicalCabinet::Settings&, int selectedSlot);

        std::function<void (int slot)> onSelected;
        std::function<void (int slot, bool on)> onEnabled;
        std::function<void (int slot, int model)> onModel;
        std::function<void (int slot, bool invert)> onInvert;
        std::function<void (int slot, bool begin)> onLevelGesture;
        std::function<void (int slot, float db)> onLevel;

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;

        static constexpr int slotCount = CabinetSettings::maxMics;

    private:
        struct Slot;

        int slotAt (juce::Point<float>) const;
        juce::Rectangle<float> slotBounds (int slot) const;

        std::array<std::unique_ptr<Slot>, slotCount> slots;
        int selected = 0;
        PhysicalCabinet::Settings settings;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MicStrip)
    };
}

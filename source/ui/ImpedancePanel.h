#pragma once

#include "Controls.h"
#include "dsp/CabinetSettings.h"

#include <functional>
#include <vector>

/**
    SPEAKER IMPEDANCE, at the page's foot under the cabinet: what the speaker looks like to the amp,
    and the amp driving it.

    **On the left, the curves.** One speaker's impedance, in ohms, as the model has it in this box
    (`Physics::speakerImpedance`): its resonance in the box is the peak, the midrange's floor is about
    its coil's resistance, and the top rises with the coil. Over it, the amplifier's output impedance
    (`Physics::amplifierImpedance`), dimmer. Where the amp's is small against the speaker's, the
    speaker is held to the amp's voltage and its curve does nothing; where they are alike, the current
    follows the speaker's curve and the sound with it. Plain, being information.

    **The speaker's curve is not a setting.** It is the speaker as its table publishes it
    (`CabinetSettings::speakerShape`), so the plot and the sound stay faithful to the speakers chosen.

    **On the right, the amp's controls.** AMP is the amp driving it:
    MODEL chooses one of the amps a cabinet is most often heard on (`Physics::amplifiers`, OFF being
    solid state), which sets Z OUT, the midband's output impedance; RESONANCE, what is added at the
    bottom; PRESENCE, what is added at the top -- each a share of the speaker's nominal impedance.
    MODEL reads CUSTOM once its controls are moved by hand.

    The panel writes no parameter itself: each edit goes out through the callbacks, as the other
    panels' do.
*/
class ImpedancePanel : public juce::Component
{
public:
    ImpedancePanel();

    void setState (const CabinetSettings&, const Physics::CabinetLayout&);

    std::function<void (const char* parameterID, float value)> onParameter;
    std::function<void (const char* parameterID, bool begin)> onGesture;
    std::function<void (int amplifier)> onAmplifier;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** The panel's height in the design: the page's foot, as the response beside it. */
    static constexpr int plotHeight = 96;
    static constexpr int designHeight = Ui::Space::sectionHeader + Ui::Space::gutter + plotHeight;

    /** The amp's column of controls, at the right: a label then a field. */
    static constexpr int labelWidth = 72;
    static constexpr int fieldWidth = 108;
    static constexpr int columnWidth = labelWidth + fieldWidth;
    static constexpr int controlsWidth = columnWidth;

    /** The ohms the plot spans, on a log axis, as shares of the speaker's nominal impedance. */
    static constexpr float lowestShare = 0.125f, highestShare = 16.0f;

    /** What is drawn, for the tests: the speaker's and the amp's impedance in ohms, at
        `frequencies()`; where the speaker's peaks, and the nominal impedance. */
    const std::vector<float>& getSpeakerOhms() const noexcept { return speakerOhms; }
    const std::vector<float>& getAmplifierOhms() const noexcept { return amplifierOhms; }
    float getPeakHz() const noexcept { return peakHz; }
    float getNominalOhms() const noexcept { return nominal; }
    static const std::vector<float>& frequencies();

private:
    void showAmplifierMenu();
    void update();

    juce::Rectangle<float> plotArea() const;
    int columnLeft() const noexcept;

    CabinetSettings settings;
    Physics::CabinetLayout layout;
    bool hasState = false;

    std::vector<float> speakerOhms, amplifierOhms;
    float peakHz = 0.0f, peakOhms = 0.0f, nominal = 8.0f;

    Ui::Chooser amplifier { "Amplifier" };
    Ui::NumberBox impedance, resonance, presence;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ImpedancePanel)
};

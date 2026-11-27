#include "ImpedancePanel.h"

#include "FrequencyPlot.h"
#include "Parameters.h"
#include "physics/Materials.h"

#include <array>
#include <cmath>

using namespace Ui;

namespace
{
    constexpr int points = 240;
    constexpr float rowHeight = (float) Space::row;

    /** The size class with the most cones, the twelve on a tie: the speaker the curve is of. */
    int mainSize (const Physics::CabinetLayout& layout)
    {
        auto best = Physics::size12, most = 0;

        for (int s = 0; s < Physics::numSizes; ++s)
            if (const auto n = layout.conesOfSize (s); n > most || (n == most && s == Physics::size12))
            {
                most = n;
                best = s;
            }

        return best;
    }
}

//==============================================================================
ImpedancePanel::ImpedancePanel()
{
    const auto bind = [this] (Ui::NumberBox& box, const char* id, float low, float high, float initial, const juce::String& tooltip)
    {
        box.setRange (low, high, initial, 0, "%");
        box.setJustification (juce::Justification::centred);
        box.setTooltip (tooltip);
        box.onChange = [this, id] (float shown) { if (onParameter) onParameter (id, shown / 100.0f); };
        box.onGesture = [this, id] (bool begin) { if (onGesture) onGesture (id, begin); };
        addAndMakeVisible (box);
    };

    bind (speakerResonance, ParamID::physSpeakerResonance, 50.0f, 200.0f, 100.0f,
          "Where the speaker's resonance sits, against its table's: the suspension's stiffness. A new speaker's is "
          "high, one played in for years lower.");
    bind (speakerPeak, ParamID::physSpeakerPeak, 25.0f, 400.0f, 100.0f,
          "How tall the resonance stands, against its table's: the suspension's losses taken away. Heard most through "
          "an amp with some output impedance.");
    bind (speakerCoil, ParamID::physSpeakerCoil, 25.0f, 400.0f, 100.0f,
          "The voice coil's inductance, against its table's: how early and how far the top rises. More is also a "
          "darker speaker, as less current reaches the top.");

    curve.setTooltip ("The speaker's impedance as it is in a well-known cabinet: sets the three below.");
    curve.onClick = [this] { showSpeakerCurveMenu(); };
    addAndMakeVisible (curve);

    bind (impedance, ParamID::physAmpImpedance, 0.0f, 300.0f, 0.0f,
          "The amp's output impedance in the midband, against the speaker's: 0 % is solid state, about 100 % a valve amp "
          "with a little feedback, 200 % or more one with none.");
    bind (resonance, ParamID::physAmpResonance, 0.0f, 200.0f, 0.0f,
          "Output impedance added at the bottom, as an amp's resonance control does: the speaker's resonance comes up.");
    bind (presence, ParamID::physAmpPresence, 0.0f, 200.0f, 0.0f,
          "Output impedance added at the top, as an amp's presence control does: the speaker's rising top comes up.");

    amplifier.setTooltip ("The amp the cabinet is driven by: its output impedance, as it sets the three below.");
    amplifier.onClick = [this] { showAmplifierMenu(); };
    addAndMakeVisible (amplifier);

    setTitle ("Speaker impedance");
    setSize (720, designHeight);
}

const std::vector<float>& ImpedancePanel::frequencies()
{
    static const auto table = []
    {
        std::vector<float> f ((size_t) points);

        for (int i = 0; i < points; ++i)
            f[(size_t) i] = FrequencyPlot::lowestHz * std::pow (FrequencyPlot::highestHz / FrequencyPlot::lowestHz, (float) i / (float) (points - 1));

        return f;
    }();

    return table;
}

void ImpedancePanel::setState (const CabinetSettings& next, const Physics::CabinetLayout& nextLayout)
{
    const auto changed = ! hasState || ! (next == settings) || nextLayout != layout;

    settings = next;
    layout = nextLayout;
    hasState = true;

    impedance.setValue (settings.ampImpedance * 100.0f);
    resonance.setValue (settings.ampResonance * 100.0f);
    presence.setValue (settings.ampPresence * 100.0f);
    speakerResonance.setValue (settings.speakerResonance * 100.0f);
    speakerPeak.setValue (settings.speakerPeak * 100.0f);
    speakerCoil.setValue (settings.speakerCoil * 100.0f);

    const auto curveIndex = Physics::speakerCurveIndexOf (settings.speakerShape());
    curve.setText (curveIndex >= 0 ? juce::String (Physics::speakerCurves[(size_t) curveIndex].name).toUpperCase() : juce::String ("CUSTOM"));

    const auto index = Physics::amplifierIndexOf (settings.amplifierShape());
    amplifier.setText (index >= 0 ? juce::String (Physics::amplifiers[(size_t) index].name).toUpperCase() : juce::String ("CUSTOM"));

    if (changed)
    {
        update();
        repaint();
    }
}

void ImpedancePanel::update()
{
    const auto& spec = Physics::driverForSize (mainSize (layout), settings.speaker, settings.speaker10);
    nominal = Physics::nominalOhms (spec.re);

    speakerOhms.resize ((size_t) points);
    amplifierOhms.resize ((size_t) points);
    peakOhms = 0.0f;
    peakHz = 0.0f;

    const auto& f = frequencies();
    const auto board = Physics::materials[(size_t) juce::jlimit (0, Physics::numMaterials - 1, settings.material)].thicknessM;

    for (size_t i = 0; i < (size_t) points; ++i)
    {
        speakerOhms[i] = std::abs (Physics::speakerImpedance (spec, layout, settings.openBack, board, f[i], settings.speakerShape()));
        amplifierOhms[i] = std::abs (Physics::amplifierImpedance (settings.amplifierShape(), nominal, f[i]));

        // The resonance is the peak below a kilohertz; the coil's rise above it is not one.
        if (f[i] < 1000.0f && speakerOhms[i] > peakOhms)
        {
            peakOhms = speakerOhms[i];
            peakHz = f[i];
        }
    }
}

void ImpedancePanel::showAmplifierMenu()
{
    juce::PopupMenu menu;
    const auto current = Physics::amplifierIndexOf (settings.amplifierShape());

    for (int i = 0; i < Physics::numAmplifiers; ++i)
    {
        const auto& spec = Physics::amplifiers[(size_t) i];
        juce::PopupMenu::Item item (juce::String (spec.name).toUpperCase() + "  -  " + juce::String (spec.inspiredBy));
        item.setTicked (i == current);
        item.setAction ([this, i] { if (onAmplifier) onAmplifier (i); });
        menu.addItem (item);
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&amplifier));
}

void ImpedancePanel::showSpeakerCurveMenu()
{
    juce::PopupMenu menu;
    const auto current = Physics::speakerCurveIndexOf (settings.speakerShape());

    for (int i = 0; i < Physics::numSpeakerCurves; ++i)
    {
        const auto& spec = Physics::speakerCurves[(size_t) i];
        juce::PopupMenu::Item item (juce::String (spec.name).toUpperCase() + "  -  " + juce::String (spec.inspiredBy));
        item.setTicked (i == current);
        item.setAction ([this, i] { if (onSpeakerCurve) onSpeakerCurve (i); });
        menu.addItem (item);
    }

    menu.setLookAndFeel (&getLookAndFeel());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&curve));
}

//==============================================================================
int ImpedancePanel::columnLeft (int column) const noexcept
{
    return getWidth() - controlsWidth + column * (columnWidth + Space::gutter);
}

juce::Rectangle<float> ImpedancePanel::plotArea() const
{
    return getLocalBounds().toFloat()
        .withTrimmedTop ((float) (Space::sectionHeader + Space::gutter))
        .withTrimmedRight ((float) (controlsWidth + Space::gutter));
}

void ImpedancePanel::resized()
{
    // The controls' two columns: a row each, the field after its label, from the plot's top.
    const auto top = (float) (Space::sectionHeader + Space::gutter);

    const auto field = [&] (int column, int row)
    {
        const auto left = (float) (columnLeft (column) + labelWidth);
        return juce::Rectangle<float> (left, top + (float) row * rowHeight, (float) fieldWidth, rowHeight).reduced (0.0f, (float) Space::cell * 0.5f).toNearestInt();
    };

    curve.setBounds (field (0, 0));
    speakerResonance.setBounds (field (0, 1));
    speakerPeak.setBounds (field (0, 2));
    speakerCoil.setBounds (field (0, 3));

    amplifier.setBounds (field (1, 0));
    impedance.setBounds (field (1, 1));
    resonance.setBounds (field (1, 2));
    presence.setBounds (field (1, 3));
}

void ImpedancePanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto heading = bounds.withHeight ((float) Space::sectionHeader);

    Sheet::drawHeading (g, heading, "SPEAKER IMPEDANCE");

    // The two columns' names in the heading's band, and their rows' labels.
    const auto top = (float) (Space::sectionHeader + Space::gutter);

    Sheet::drawHint (g, heading, (float) columnLeft (0), (float) columnWidth, "SPEAKER");
    Sheet::drawHint (g, heading, (float) columnLeft (1), (float) columnWidth, "AMP");

    const std::array<std::array<const char*, 4>, 2> labels {{ { "CURVE", "FREQ", "PEAK", "COIL" },
                                                              { "MODEL", "Z OUT", "RESONANCE", "PRESENCE" } }};

    for (int column = 0; column < 2; ++column)
        for (int row = 0; row < 4; ++row)
            Sheet::drawLabel (g, { (float) columnLeft (column), top + (float) row * rowHeight, (float) labelWidth, rowHeight },
                              labels[(size_t) column][(size_t) row]);

    // The plot: ohms on a log axis, a line an octave apart, the nominal one named for what it is.
    const auto area = plotArea();
    FrequencyPlot::drawGround (g, area);
    const auto plot = FrequencyPlot::plotIn (area);

    // The axis follows the speaker's nominal impedance, an eighth of it to sixteen times: a 32 ohm
    // ten's resonance stands at several hundred ohms, and an 8 ohm twelve's under a hundred.
    const auto lowest = nominal * lowestShare, highest = nominal * highestShare;

    const auto toY = [plot, lowest, highest] (float ohms)
    {
        const auto shown = juce::jlimit (lowest, highest, ohms);
        return plot.getBottom() - plot.getHeight() * std::log (shown / lowest) / std::log (highest / lowest);
    };

    // A line every octave, named every other one: an octave is only a dozen pixels tall here.
    for (const auto share : { 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f })
    {
        const auto ohms = nominal * share;
        const auto named = juce::exactlyEqual (share, 0.25f) || juce::exactlyEqual (share, 1.0f) || juce::exactlyEqual (share, 4.0f);
        FrequencyPlot::drawLevel (g, plot, toY (ohms), named ? juce::String ((int) ohms) + juce::String::fromUTF8 (" \xce\xa9") : juce::String());
    }

    if (speakerOhms.empty())
        return;

    const auto pathOf = [&] (const std::vector<float>& ohms)
    {
        juce::Path path;
        const auto& f = frequencies();

        for (size_t i = 0; i < ohms.size(); ++i)
        {
            const auto x = FrequencyPlot::xFor (plot, f[i]);
            const auto y = toY (ohms[i]);

            if (i == 0)
                path.startNewSubPath (x, y);
            else
                path.lineTo (x, y);
        }

        return path;
    };

    const auto speakerCurve = pathOf (speakerOhms);
    auto fill = speakerCurve;
    fill.lineTo (plot.getRight(), plot.getBottom());
    fill.lineTo (plot.getX(), plot.getBottom());
    fill.closeSubPath();

    g.saveState();
    g.reduceClipRegion (plot.toNearestInt());
    g.setColour (Theme::phInk().withAlpha (0.06f));
    g.fillPath (fill);
    g.setColour (Theme::phInk());
    g.strokePath (speakerCurve, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));

    // The amp's, dashed and dimmer: a solid-state amp's is under the plot's floor, and not drawn.
    if (settings.amplifierShape().impedance + settings.amplifierShape().resonance + settings.amplifierShape().presence > 0.0f)
    {
        juce::Path dashed;
        const float dashes[] { 4.0f, 3.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, pathOf (amplifierOhms), dashes, 2);
        g.setColour (Theme::phDim());
        g.fillPath (dashed);
    }

    g.restoreState();

    // What the curve comes to: the speaker's nominal impedance, and its resonance in the box.
    const auto dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
    const auto ohm = juce::String::fromUTF8 (" \xce\xa9");
    const auto readout = juce::String ((int) nominal) + ohm + " SPEAKER" + dot
                       + "PEAK " + juce::String (juce::roundToInt (peakOhms)) + ohm + " AT " + juce::String (juce::roundToInt (peakHz)) + " HZ"
                       + dot + "- - AMP";
    text (g, readout, plot.reduced ((float) Space::inner, (float) Space::cell).withHeight (FrequencyPlot::scaleHeight),
          FrequencyPlot::scaleFont(), Theme::phDim(), juce::Justification::centredLeft);
}

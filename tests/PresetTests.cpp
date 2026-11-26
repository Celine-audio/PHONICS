#include "helpers/test_helpers.h"

#include <Parameters.h>
#include <PluginProcessor.h>
#include <ui/CabBuilder.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

/*
    The presets are real cabinets, and a real cabinet comes with its speakers, its board and its
    back. These hold the table to being buildable, choosing one to setting all of what it comes
    with, and a session from before the table to landing on the cabinet nearest the one it had.
*/

namespace
{
    float valueOf (PluginProcessor& plugin, const char* id)
    {
        return plugin.getAPVTS().getRawParameterValue (id)->load();
    }
}

TEST_CASE ("Presets: every cabinet can be built as it is", "[presets]")
{
    for (int c = 0; c < Physics::numCabinets; ++c)
    {
        const auto layout = Physics::layoutFor (c);
        INFO (Physics::cabinetNames[(size_t) c]);

        // Every cone on the baffle and clear of the others and of the front ports, every port kept.
        for (int i = 0; i < layout.count; ++i)
            CHECK (CabBuilder::fits (layout, layout.drivers[(size_t) i].size, layout.drivers[(size_t) i].x,
                                     layout.drivers[(size_t) i].y, i));

        CHECK (Physics::constrain (layout).portCount == layout.portCount);
        CHECK (juce::String (Physics::cabinets[(size_t) c].inspiredBy).isNotEmpty());
    }
}

TEST_CASE ("Presets: choosing one sets its speakers, its board and its back", "[presets]")
{
    PluginProcessor plugin;

    // The AC30: its Alnico Blues, 12 mm birch, the back off.
    plugin.applyCabinetPreset (Physics::Preset::ukCombo);
    CHECK_THAT (valueOf (plugin, ParamID::physCabinet), Catch::Matchers::WithinAbs (Physics::Preset::ukCombo, 1.0e-4));
    CHECK_THAT (valueOf (plugin, ParamID::physSpeaker), Catch::Matchers::WithinAbs (Physics::modelIndexOf (Physics::alnicoBlue), 1.0e-4));
    CHECK_THAT (valueOf (plugin, ParamID::physMaterial), Catch::Matchers::WithinAbs (Physics::birch12, 1.0e-4));
    CHECK (valueOf (plugin, ParamID::physBack) > 0.5f);
    CHECK (valueOf (plugin, ParamID::physCustom) < 0.5f);

    // The 8x10: its tens, poplar, closed -- and the twelve-inch model left where it was.
    plugin.applyCabinetPreset (Physics::Preset::usSv810);
    CHECK_THAT (valueOf (plugin, ParamID::physSpeaker10), Catch::Matchers::WithinAbs (Physics::modelIndexOf (Physics::legendBP102), 1.0e-4));
    CHECK_THAT (valueOf (plugin, ParamID::physSpeaker), Catch::Matchers::WithinAbs (Physics::modelIndexOf (Physics::alnicoBlue), 1.0e-4));
    CHECK_THAT (valueOf (plugin, ParamID::physMaterial), Catch::Matchers::WithinAbs (Physics::poplar15, 1.0e-4));
    CHECK (valueOf (plugin, ParamID::physBack) < 0.5f);

    // And the model runs what was chosen.
    const auto settings = plugin.getPhysicsSettings();
    CHECK (settings.effectiveLayout().count == 8);
    CHECK (&Physics::driverForSize (Physics::size10, settings.speaker, settings.speaker10) == &Physics::legendBP102);
}

TEST_CASE ("Presets: a session from before the table lands on the nearest cabinet", "[presets][state]")
{
    // The old table's 4x12 was index 3, and its sixth twelve ("Smooth", taken out since) index 5;
    // a session saved then has no ten-inch model. The old index is written straight into the state,
    // as 1.0.0 wrote it: today's parameter has no sixth twelve to set.
    PluginProcessor source;
    source.getAPVTS().getParameter (ParamID::physCabinet)->setValueNotifyingHost (
        source.getAPVTS().getParameter (ParamID::physCabinet)->convertTo0to1 (3.0f));

    auto tree = source.getAPVTS().copyState();

    if (const auto child = tree.getChildWithProperty ("id", ParamID::physSpeaker10); child.isValid())
        tree.removeChild (child, nullptr);

    tree.getChildWithProperty ("id", ParamID::physSpeaker).setProperty ("value", 5.0f, nullptr);

    juce::MemoryBlock state;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), state);

    PluginProcessor destination;
    destination.setStateInformation (state.getData(), (int) state.getSize());

    CHECK_THAT (valueOf (destination, ParamID::physCabinet), Catch::Matchers::WithinAbs (Physics::Preset::usTrad, 1.0e-4));
    CHECK_THAT (valueOf (destination, ParamID::physSpeaker), Catch::Matchers::WithinAbs (2.0f, 1.0e-4));   // the Creamback

    // A session saved now keeps its cabinet as it is.
    PluginProcessor now;
    now.applyCabinetPreset (Physics::Preset::usTwin);
    juce::MemoryBlock saved;
    now.getStateInformation (saved);

    PluginProcessor reopened;
    reopened.setStateInformation (saved.getData(), (int) saved.getSize());
    CHECK_THAT (valueOf (reopened, ParamID::physCabinet), Catch::Matchers::WithinAbs (Physics::Preset::usTwin, 1.0e-4));
}

TEST_CASE ("Presets: choosing one does not jump in level", "[presets][level]")
{
    // The page moves the microphones onto the new cabinet's cones with the cabinet, so the move lands
    // inside the fade the cabinet change makes. Left to the timer, the new cabinet played for a moment
    // with the microphones where the old cones were -- the makeup raised for a cone that was not
    // there -- and came up to five decibels loud as they walked onto it. Held against a plugin that
    // was on the new cabinet all along, the same noise through both: once the fade is over, the two
    // are the same level, block by block.
    for (auto [from, to] : { std::pair { Physics::Preset::usTrad, Physics::Preset::lemon },
                             std::pair { Physics::Preset::lemon, Physics::Preset::usTrad },
                             std::pair { Physics::Preset::usTrad, Physics::Preset::ukCombo } })
    {
        PluginProcessor plugin, steady;

        for (auto* each : { &plugin, &steady })
        {
            each->setRateAndBufferSizeDetails (48000.0, 512);
            each->prepareToPlay (48000.0, 512);
            each->followCabinetChange();   // the first look only records the cabinet
        }

        plugin.applyCabinetPreset (from);
        steady.applyCabinetPreset (to);

        juce::AudioBuffer<float> buffer (2, 512), other (2, 512);
        juce::MidiBuffer midi;
        juce::Random random (7);
        auto noise = 0.0f;

        for (int block = 0; block < 40; ++block)
        {
            if (block == 20)
                plugin.applyCabinetPreset (to);

            for (int i = 0; i < 512; ++i)
            {
                noise += 0.2f * (random.nextFloat() * 2.0f - 1.0f - noise);
                buffer.setSample (0, i, 0.4f * noise);
                buffer.setSample (1, i, 0.4f * noise);
            }

            other.makeCopyOf (buffer);
            plugin.processBlock (buffer, midi);
            steady.processBlock (other, midi);

            // The fade out and back in is a block or two; after it, nothing is still on its way.
            if (block >= 23)
            {
                INFO (Physics::cabinetNames[(size_t) from] << " to " << Physics::cabinetNames[(size_t) to] << ", block " << block);
                CHECK_THAT (juce::Decibels::gainToDecibels (buffer.getRMSLevel (0, 0, 512))
                                - juce::Decibels::gainToDecibels (other.getRMSLevel (0, 0, 512)),
                            Catch::Matchers::WithinAbs (0.0, 0.5));
            }
        }
    }
}

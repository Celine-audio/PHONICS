#include <PluginProcessor.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

/*
    Where the cabinet stands: a session keeps the place it was saved with, and a placement preset
    moves the cabinet to the place it names.
*/

namespace
{
    constexpr double testRate = 48000.0;
    constexpr int testBlock = 512;

    float valueOf (PluginProcessor& plugin, const char* id)
    {
        return plugin.getAPVTS().getRawParameterValue (id)->load();
    }
}

TEST_CASE ("A session with a cabinet place keeps it", "[state][placement]")
{
    PluginProcessor source;
    source.prepareToPlay (testRate, testBlock);

    // A place that is none of the presets.
    source.getAPVTS().getParameter (ParamID::physCabX)->setValueNotifyingHost (
        source.getAPVTS().getParameter (ParamID::physCabX)->convertTo0to1 (0.8f));
    source.getAPVTS().getParameter (ParamID::physCabAngle)->setValueNotifyingHost (
        source.getAPVTS().getParameter (ParamID::physCabAngle)->convertTo0to1 (-20.0f));

    juce::MemoryBlock block;
    source.getStateInformation (block);

    PluginProcessor restored;
    restored.prepareToPlay (testRate, testBlock);
    restored.setStateInformation (block.getData(), (int) block.getSize());

    CHECK_THAT (valueOf (restored, ParamID::physCabX), Catch::Matchers::WithinAbs (0.8f, 1.0e-4f));
    CHECK_THAT (valueOf (restored, ParamID::physCabAngle), Catch::Matchers::WithinAbs (-20.0f, 1.0e-4f));
}

TEST_CASE ("A placement preset moves the cabinet to that place", "[placement]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (testRate, testBlock);

    for (int index = 0; index < Physics::numPlacements; ++index)
    {
        plugin.applyPlacementPreset (index);

        const auto& preset = Physics::placementPresets[(size_t) index];

        INFO ("preset " << index);
        CHECK_THAT (valueOf (plugin, ParamID::physCabX), Catch::Matchers::WithinAbs (preset.x, 1.0e-4f));
        CHECK_THAT (valueOf (plugin, ParamID::physCabY), Catch::Matchers::WithinAbs (preset.y, 1.0e-4f));
        CHECK_THAT (valueOf (plugin, ParamID::physCabAngle), Catch::Matchers::WithinAbs (preset.angleDegrees, 1.0e-4f));
    }
}

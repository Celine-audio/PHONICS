#include <PluginProcessor.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

/*
    Where the cabinet stands, and the sessions that predate it.

    A session saved before the cabinet had a place of its own carries only the placement
    chooser. Opening one must put the cabinet where that chooser said it was, so the
    session sounds as it did; and a session that has the place saved must keep it.
*/

namespace
{
    constexpr double testRate = 48000.0;
    constexpr int testBlock = 512;

    float valueOf (PluginProcessor& plugin, const char* id)
    {
        return plugin.getAPVTS().getRawParameterValue (id)->load();
    }

    /** Removes the parameters with these IDs from a saved session, as an older version
        would have written it. */
    void forgetParameters (juce::XmlElement& state, std::initializer_list<const char*> ids)
    {
        juce::Array<juce::XmlElement*> doomed;

        for (auto* child = state.getFirstChildElement(); child != nullptr; child = child->getNextElement())
            for (const auto* id : ids)
                if (child->getStringAttribute ("id") == id)
                    doomed.add (child);

        for (auto* child : doomed)
            state.removeChildElement (child, true);
    }
}

TEST_CASE ("A session without a cabinet place takes the place its chooser named", "[state][placement]")
{
    struct Case
    {
        int placement;
        Physics::CabPlacement expected;
    };

    const std::array<Case, 3> cases { {
        { 0, { 0.0f, 0.0f, 45.0f } },   // Corner
        { 1, { 0.5f, 0.0f, 0.0f } },    // Wall
        { 2, { 0.5f, 0.5f, 0.0f } }     // Center
    } };

    for (const auto& test : cases)
    {
        PluginProcessor source;
        source.prepareToPlay (testRate, testBlock);

        // What an older version wrote: the same session, with no cabinet place in it.
        source.getAPVTS().getParameter (ParamID::physRoomPlacement)->setValueNotifyingHost (
            source.getAPVTS().getParameter (ParamID::physRoomPlacement)->convertTo0to1 ((float) test.placement));

        juce::MemoryBlock block;
        source.getStateInformation (block);

        auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), (int) block.getSize());
        REQUIRE (xml != nullptr);
        forgetParameters (*xml, { ParamID::physCabX, ParamID::physCabY, ParamID::physCabAngle });

        juce::MemoryBlock old;
        source.copyXmlToBinary (*xml, old);

        PluginProcessor restored;
        restored.prepareToPlay (testRate, testBlock);
        restored.setStateInformation (old.getData(), (int) old.getSize());

        INFO ("placement " << test.placement);
        CHECK_THAT (valueOf (restored, ParamID::physCabX), Catch::Matchers::WithinAbs (test.expected.x, 1.0e-4f));
        CHECK_THAT (valueOf (restored, ParamID::physCabY), Catch::Matchers::WithinAbs (test.expected.y, 1.0e-4f));
        CHECK_THAT (valueOf (restored, ParamID::physCabAngle), Catch::Matchers::WithinAbs (test.expected.angleDegrees, 1.0e-4f));
    }
}

TEST_CASE ("A session with a cabinet place keeps it", "[state][placement]")
{
    PluginProcessor source;
    source.prepareToPlay (testRate, testBlock);

    // A place that is none of the presets, against a chooser that names one of them.
    source.getAPVTS().getParameter (ParamID::physCabX)->setValueNotifyingHost (
        source.getAPVTS().getParameter (ParamID::physCabX)->convertTo0to1 (0.8f));
    source.getAPVTS().getParameter (ParamID::physCabAngle)->setValueNotifyingHost (
        source.getAPVTS().getParameter (ParamID::physCabAngle)->convertTo0to1 (-20.0f));
    source.getAPVTS().getParameter (ParamID::physRoomPlacement)->setValueNotifyingHost (
        source.getAPVTS().getParameter (ParamID::physRoomPlacement)->convertTo0to1 (0.0f));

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
        CHECK_THAT (valueOf (plugin, ParamID::physRoomPlacement), Catch::Matchers::WithinAbs ((float) index, 1.0e-4f));
        CHECK_THAT (valueOf (plugin, ParamID::physCabX), Catch::Matchers::WithinAbs (preset.x, 1.0e-4f));
        CHECK_THAT (valueOf (plugin, ParamID::physCabY), Catch::Matchers::WithinAbs (preset.y, 1.0e-4f));
        CHECK_THAT (valueOf (plugin, ParamID::physCabAngle), Catch::Matchers::WithinAbs (preset.angleDegrees, 1.0e-4f));
    }
}

#include "helpers/test_helpers.h"

#include <Parameters.h>
#include <PluginEditor.h>
#include <PluginProcessor.h>
#include <CelineUI/AboutPanel.h>
#include <ui/PluginLookAndFeel.h>
#include <CelineUI/Theme.h>

#include <catch2/catch_test_macros.hpp>

#include <vector>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

/*
    The tests a plugin gets for free. None of them know anything about what your
    plugin does -- they check the scaffolding underneath it, which is exactly the
    part that breaks silently: a bypass that does not bypass, state that does not
    round-trip, an editor that throws on open.

    Keep them. Add yours beside them.
*/

namespace
{
    constexpr double testRate = 48000.0;
    constexpr int blockSize = 512;

    void fillWithNoise (juce::AudioBuffer<float>& buffer, int seed = 1)
    {
        juce::Random random { seed };

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample (ch, i, random.nextFloat() * 2.0f - 1.0f);
    }

    void setParameter (PluginProcessor& plugin, const char* id, float value)
    {
        auto* parameter = plugin.getAPVTS().getParameter (id);
        REQUIRE (parameter != nullptr);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    }
}

//==============================================================================
TEST_CASE ("The plugin reports itself sensibly", "[instance]")
{
    PluginProcessor plugin;

    CHECK (plugin.getName().isNotEmpty());
    CHECK (plugin.hasEditor());
    CHECK_FALSE (plugin.isMidiEffect());
}

TEST_CASE ("Every declared parameter exists in the tree", "[parameters]")
{
    PluginProcessor plugin;

    // A parameter can be named in ParamID and forgotten in createLayout, and nothing
    // complains until getRawParameterValue returns null and the plugin crashes in a
    // host. The two lists live next to each other precisely so this stays true.
    std::vector<const char*> ids { ParamID::bypass, ParamID::outputGain,
                                   ParamID::physCabinet, ParamID::physSpeaker,
                                   ParamID::physBack, ParamID::physMaterial,
                                   ParamID::physDrive, ParamID::physRoomMix, ParamID::physRoomSize,
                                   ParamID::physRoomDamping, ParamID::physCabX, ParamID::physCabY,
                                   ParamID::physCabAngle, ParamID::physCabTilt, ParamID::physRoomPlacement,
                                   ParamID::physRoomMicMode, ParamID::physRoomMicPattern,
                                   ParamID::physRoomMicX, ParamID::physRoomMicY,
                                   ParamID::physRoomMic2X, ParamID::physRoomMic2Y,
                                   ParamID::physLevel1, ParamID::physInvert1 };

    for (const auto& mic : ParamID::mic)
        for (const auto* id : { mic.enabled, mic.model, mic.distance, mic.offsetX, mic.offsetY,
                                mic.angle, mic.angleV, mic.level, mic.invert })
            if (id != nullptr)
                ids.push_back (id);

    for (const auto* id : ids)
    {
        INFO ("parameter: " << id);
        CHECK (plugin.getAPVTS().getParameter (id) != nullptr);
        CHECK (plugin.getAPVTS().getRawParameterValue (id) != nullptr);
    }
}

TEST_CASE ("No parameter ID is used twice", "[parameters]")
{
    // Two controls pointing at one parameter, so moving one knob moves another as well.
    // APVTS does not complain -- it simply hands both attachments the same parameter.
    PluginProcessor plugin;

    juce::StringArray seen;

    for (const auto* parameter : plugin.getParameters())
        if (const auto* withID = dynamic_cast<const juce::AudioProcessorParameterWithID*> (parameter))
        {
            INFO ("duplicate: " << withID->paramID);
            REQUIRE_FALSE (seen.contains (withID->paramID));
            seen.add (withID->paramID);
        }

    // Bypass and the output trim; and the model's fifteen -- the cabinet, whether it is
    // the preset or the built one, the capsule, the box, and the numbers that place the
    // capsule on the baffle and the cabinet in a room. Then the cabinet's place in the room
    // and its lean (four), the first microphone's level, polarity, switch and vertical aim (four), and
    // the three microphones that follow it, each with nine controls. Then the room microphones: one
    // or a pair, the pattern, and the two places (six). And the ten-inch speaker's model (one).
    CHECK (seen.size() == 2 + 15 + 4 + 4 + 3 * 9 + 6 + 1);
}

TEST_CASE ("Processing a block leaves the signal finite", "[audio]")
{
    PluginProcessor plugin;
    plugin.prepareToPlay (testRate, blockSize);

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    fillWithNoise (buffer);

    plugin.processBlock (buffer, midi);

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < blockSize; ++i)
            REQUIRE (std::isfinite (buffer.getSample (ch, i)));
}

TEST_CASE ("Silence in, silence out", "[audio]")
{
    // Anything that rings, feeds back or reads uninitialised memory shows up here
    // before it shows up as a burst of noise in somebody's session.
    PluginProcessor plugin;
    plugin.prepareToPlay (testRate, blockSize);

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    buffer.clear();

    for (int block = 0; block < 8; ++block)
        plugin.processBlock (buffer, midi);

    CHECK (buffer.getMagnitude (0, blockSize) == 0.0f);
}

TEST_CASE ("Output gain scales the signal, and bypass takes it out again", "[audio]")
{
    juce::MidiBuffer midi;

    juce::AudioBuffer<float> input (2, blockSize);
    fillWithNoise (input, 7);

    // A fresh plugin per setting, so the model's room and state are the same in both and
    // the only difference between the two outputs is the trim.
    const auto outputWith = [&] (float gainDb, bool bypassed)
    {
        PluginProcessor plugin;
        setParameter (plugin, ParamID::outputGain, gainDb);
        setParameter (plugin, ParamID::bypass, bypassed ? 1.0f : 0.0f);
        plugin.prepareToPlay (testRate, blockSize);

        juce::AudioBuffer<float> buffer;

        for (int block = 0; block < 8; ++block)
        {
            buffer.makeCopyOf (input);
            plugin.processBlock (buffer, midi);
        }

        return buffer;
    };

    const auto unity = outputWith (0.0f, false);
    const auto boosted = outputWith (6.0f, false);

    REQUIRE (unity.getMagnitude (0, blockSize) > 0.0f);
    CHECK_THAT (boosted.getMagnitude (0, blockSize) / unity.getMagnitude (0, blockSize),
                Catch::Matchers::WithinRel (2.0f, 0.05f));

    // Bypassed, the trim goes with it: A/B-ing has to compare like with like rather
    // than comparing the effect against a dry signal that has been quietly boosted.
    const auto bypassed = outputWith (6.0f, true);

    for (int i = 0; i < blockSize; ++i)
        REQUIRE_THAT (bypassed.getSample (0, i), Catch::Matchers::WithinAbs (input.getSample (0, i), 1.0e-6f));
}

TEST_CASE ("State survives a round trip", "[state]")
{
    PluginProcessor source;
    source.prepareToPlay (testRate, blockSize);
    setParameter (source, ParamID::outputGain, -7.5f);

    juce::MemoryBlock state;
    source.getStateInformation (state);

    PluginProcessor restored;
    restored.prepareToPlay (testRate, blockSize);
    restored.setStateInformation (state.getData(), (int) state.getSize());

    CHECK_THAT (restored.getAPVTS().getRawParameterValue (ParamID::outputGain)->load(),
                Catch::Matchers::WithinAbs (-7.5f, 1.0e-4f));
}

TEST_CASE ("A session saved before microphone 1 had a switch loads with it on", "[state]")
{
    PluginProcessor source;
    source.prepareToPlay (testRate, blockSize);

    juce::MemoryBlock block;
    source.getStateInformation (block);

    // Strip the switch, so the session is one from before it existed.
    auto xml = PluginProcessor::getXmlFromBinary (block.getData(), (int) block.getSize());
    REQUIRE (xml != nullptr);

    auto tree = juce::ValueTree::fromXml (*xml);
    const auto child = tree.getChildWithProperty ("id", ParamID::physMicOn1);
    REQUIRE (child.isValid());
    tree.removeChild (child, nullptr);

    juce::MemoryBlock old;
    PluginProcessor::copyXmlToBinary (*tree.createXml(), old);

    // The instance it is loaded into has mic 1 switched off, as a live one might; the session
    // does not carry the switch, so it must come back on rather than stay where it was.
    PluginProcessor restored;
    restored.prepareToPlay (testRate, blockSize);
    setParameter (restored, ParamID::physMicOn1, 0.0f);
    restored.setStateInformation (old.getData(), (int) old.getSize());

    CHECK_THAT (restored.getAPVTS().getRawParameterValue (ParamID::physMicOn1)->load(),
                Catch::Matchers::WithinAbs (1.0f, 1.0e-4f));
}

TEST_CASE ("Every control of the model survives a round trip", "[state]")
{
    PluginProcessor source;
    source.prepareToPlay (testRate, blockSize);

    setParameter (source, ParamID::physCabinet, 5.0f);
    setParameter (source, ParamID::physMic, 4.0f);
    setParameter (source, ParamID::physDistance, 12.5f);
    setParameter (source, ParamID::physOffsetX, 9.5f);
    setParameter (source, ParamID::physOffsetY, -7.5f);
    setParameter (source, ParamID::physAngle, 22.0f);
    setParameter (source, ParamID::physDrive, 6.5f);
    setParameter (source, ParamID::physRoomMix, 0.8f);
    setParameter (source, ParamID::physRoomSize, 0.75f);
    setParameter (source, ParamID::physRoomDamping, 0.15f);
    setParameter (source, ParamID::physRoomPlacement, 2.0f);

    // The second to fourth microphones and the cabinet's place, which are new in this
    // version: a session that saved them must bring them back.
    setParameter (source, ParamID::mic[1].enabled, 1.0f);
    setParameter (source, ParamID::mic[1].model, 5.0f);
    setParameter (source, ParamID::mic[1].distance, 9.0f);
    setParameter (source, ParamID::mic[1].offsetX, -22.0f);
    setParameter (source, ParamID::mic[1].offsetY, 31.5f);
    setParameter (source, ParamID::mic[1].angle, -12.5f);
    setParameter (source, ParamID::mic[1].level, -4.5f);
    setParameter (source, ParamID::mic[1].invert, 1.0f);
    setParameter (source, ParamID::mic[3].enabled, 1.0f);
    setParameter (source, ParamID::physLevel1, 2.5f);
    setParameter (source, ParamID::physInvert1, 1.0f);

    // Microphone 1 switched off: its switch is a control like the others, and must come back off.
    setParameter (source, ParamID::physMicOn1, 0.0f);
    setParameter (source, ParamID::physCabX, 0.8f);
    setParameter (source, ParamID::physCabY, 0.35f);
    setParameter (source, ParamID::physCabAngle, -33.5f);

    // The room microphones: a pair, in a figure-of-eight, with both of them moved.
    setParameter (source, ParamID::physRoomMicMode, 1.0f);
    setParameter (source, ParamID::physRoomMicPattern, 2.0f);
    setParameter (source, ParamID::physRoomMicX, 0.21f);
    setParameter (source, ParamID::physRoomMicY, 0.77f);
    setParameter (source, ParamID::physRoomMic2X, 0.93f);
    setParameter (source, ParamID::physRoomMic2Y, 0.05f);

    juce::MemoryBlock state;
    source.getStateInformation (state);

    PluginProcessor restored;
    restored.prepareToPlay (testRate, blockSize);
    restored.setStateInformation (state.getData(), (int) state.getSize());

    const auto value = [&restored] (const char* id)
    {
        return restored.getAPVTS().getRawParameterValue (id)->load();
    };

    CHECK_THAT (value (ParamID::physCabinet), Catch::Matchers::WithinAbs (5.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physMic), Catch::Matchers::WithinAbs (4.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physDistance), Catch::Matchers::WithinAbs (12.5f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physOffsetX), Catch::Matchers::WithinAbs (9.5f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physOffsetY), Catch::Matchers::WithinAbs (-7.5f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physAngle), Catch::Matchers::WithinAbs (22.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physDrive), Catch::Matchers::WithinAbs (6.5f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physRoomMix), Catch::Matchers::WithinAbs (0.8f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physRoomSize), Catch::Matchers::WithinAbs (0.75f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physRoomDamping), Catch::Matchers::WithinAbs (0.15f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physRoomPlacement), Catch::Matchers::WithinAbs (2.0f, 1.0e-4f));

    CHECK_THAT (value (ParamID::mic[1].enabled), Catch::Matchers::WithinAbs (1.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::mic[1].model), Catch::Matchers::WithinAbs (5.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::mic[1].distance), Catch::Matchers::WithinAbs (9.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::mic[1].offsetX), Catch::Matchers::WithinAbs (-22.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::mic[1].offsetY), Catch::Matchers::WithinAbs (31.5f, 1.0e-4f));
    CHECK_THAT (value (ParamID::mic[1].angle), Catch::Matchers::WithinAbs (-12.5f, 1.0e-4f));
    CHECK_THAT (value (ParamID::mic[1].level), Catch::Matchers::WithinAbs (-4.5f, 1.0e-4f));
    CHECK_THAT (value (ParamID::mic[1].invert), Catch::Matchers::WithinAbs (1.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::mic[3].enabled), Catch::Matchers::WithinAbs (1.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physLevel1), Catch::Matchers::WithinAbs (2.5f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physInvert1), Catch::Matchers::WithinAbs (1.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physMicOn1), Catch::Matchers::WithinAbs (0.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physCabX), Catch::Matchers::WithinAbs (0.8f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physCabY), Catch::Matchers::WithinAbs (0.35f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physCabAngle), Catch::Matchers::WithinAbs (-33.5f, 1.0e-4f));

    CHECK_THAT (value (ParamID::physRoomMicMode), Catch::Matchers::WithinAbs (1.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physRoomMicPattern), Catch::Matchers::WithinAbs (2.0f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physRoomMicX), Catch::Matchers::WithinAbs (0.21f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physRoomMicY), Catch::Matchers::WithinAbs (0.77f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physRoomMic2X), Catch::Matchers::WithinAbs (0.93f, 1.0e-4f));
    CHECK_THAT (value (ParamID::physRoomMic2Y), Catch::Matchers::WithinAbs (0.05f, 1.0e-4f));
}

TEST_CASE ("Foreign state is ignored rather than applied", "[state]")
{
    // Hosts have been known to hand a plugin somebody else's state. Applying it
    // would replace the whole parameter tree with an empty one.
    PluginProcessor plugin;
    setParameter (plugin, ParamID::outputGain, 3.0f);

    juce::XmlElement foreign ("SomeOtherPlugin");
    juce::MemoryBlock block;
    plugin.copyXmlToBinary (foreign, block);

    plugin.setStateInformation (block.getData(), (int) block.getSize());

    CHECK_THAT (plugin.getAPVTS().getRawParameterValue (ParamID::outputGain)->load(),
                Catch::Matchers::WithinAbs (3.0f, 1.0e-4f));
}

//==============================================================================
TEST_CASE ("The editor opens, sizes itself and closes", "[ui]")
{
    runWithinPluginEditor ([] (PluginProcessor& plugin)
    {
        auto* editor = plugin.getActiveEditor();
        REQUIRE (editor != nullptr);

        CHECK (editor->getWidth() > 0);
        CHECK (editor->getHeight() > 0);

        // The stored size is written on resize and read back on open. It used to be
        // read after setResizeLimits, which had already overwritten it with the
        // minimum, so every fresh instance opened at the smallest size allowed.
        CHECK (editor->getWidth() >= 600);
    });
}

TEST_CASE ("The palette is the palette, not a default-constructed Colour", "[ui]")
{
    // Theme's colours are function-local statics in another translation unit. Held
    // as static Colour objects instead, nothing orders their initialisation against
    // this one, and whichever link order put them first got an opaque black.
    using namespace Celine;

    for (const auto colour : { Theme::accent(), Theme::handle(), Theme::text(),
                               Theme::background(), Theme::chrome() })
        CHECK (colour != juce::Colour());

    CHECK (Theme::accent() != Theme::handle());
    CHECK (Theme::text() != Theme::background());
}

TEST_CASE ("A dropdown's background colour is transparent", "[ui]")
{
    // Not a style choice -- a structural one, and invisible until somebody opens a
    // menu. PopupMenu makes its window opaque when this colour is opaque, and an
    // opaque component must paint every pixel it owns; the look and feel paints a
    // *rounded* panel, so the four corners went unpainted and came out as dark
    // squares. Anyone tidying this colour back to surface() brings that straight back,
    // and will not see it until they click a slope dropdown.
    juce::ScopedJuceInitialiser_GUI gui;

    PluginLookAndFeel lookAndFeel;

    CHECK_FALSE (lookAndFeel.findColour (juce::PopupMenu::backgroundColourId).isOpaque());
}

TEST_CASE ("The About window builds and names the product", "[ui]")
{
    juce::ScopedJuceInitialiser_GUI gui;

    AboutPanel panel;
    panel.setSize (760, 640);

    // The notice is the one thing a host user can reach, and the AGPL leans on it,
    // so an empty or unnamed one is a real failure rather than a cosmetic one.
    juce::TextEditor* body = nullptr;

    for (auto* child : panel.getChildren())
        if (auto* editor = dynamic_cast<juce::TextEditor*> (child))
            body = editor;

    REQUIRE (body != nullptr);
    CHECK (body->getText().contains (JucePlugin_Name));
    CHECK (body->getText().contains ("AGPL"));
}

TEST_CASE ("The About window draws its format marks at its own size", "[ui]")
{
    // A component's constructor that calls setSize before loading its artwork runs
    // resized() with nothing to measure, so every mark is placed at zero size and
    // stays there until something resizes the window again. A dialog that happens to
    // open at a different size hides that completely -- which is why this asks for
    // the panel at exactly the size it gives itself.
    juce::ScopedJuceInitialiser_GUI gui;

    AboutPanel panel;
    REQUIRE (panel.getWidth() > 0);

    const auto image = panel.createComponentSnapshot (panel.getLocalBounds(), true, 1.0f);
    const auto ground = Celine::Theme::chrome();

    // The footer's left half is where the marks go; the Close button is on the right.
    int inkPixels = 0;

    for (int y = panel.getHeight() - 90; y < panel.getHeight() - 14; ++y)
        for (int x = 18; x < panel.getWidth() / 2; ++x)
            if (image.getPixelAt (x, y) != ground)
                ++inkPixels;

    CHECK (inkPixels > 500);
}

TEST_CASE ("The plugin does not fade in when the host prepares it", "[audio]")
{
    // juce::dsp::Gain::reset() snaps its smoother to the *current target*, and Gain's
    // target starts at zero -- so resetting before the gain has been set leaves the
    // plugin ramping up from silence over the ramp duration on every prepareToPlay.
    // A 50 ms fade-in at the top of every take, quiet enough to be blamed on
    // something else.
    //
    // Two plugins on the same input, one trimmed six decibels up: from the very first
    // samples, which is exactly where a fade-in hides, one is twice the other.
    const auto firstBlock = [] (float gainDb)
    {
        PluginProcessor plugin;
        setParameter (plugin, ParamID::outputGain, gainDb);
        plugin.prepareToPlay (testRate, blockSize);

        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer midi;
        fillWithNoise (buffer, 11);
        plugin.processBlock (buffer, midi);
        return buffer;
    };

    const auto unity = firstBlock (0.0f);
    const auto boosted = firstBlock (6.0f);

    for (int i = 0; i < 64; ++i)
        REQUIRE_THAT (boosted.getSample (0, i),
                      Catch::Matchers::WithinAbs (unity.getSample (0, i) * juce::Decibels::decibelsToGain (6.0f), 1.0e-5f));
}

TEST_CASE ("A zero window size is never stored", "[ui]")
{
    // resized() runs during construction, before setSize, and storing what it sees
    // then is how the stored size becomes the reason the window will not open. The
    // guard makes that impossible rather than merely unlikely, whatever order a
    // plugin's own constructor ends up in.
    runWithinPluginEditor ([] (PluginProcessor& plugin)
    {
        const auto& state = plugin.getAPVTS().state;

        CHECK ((int) state.getProperty ("uiWidth", 0) > 0);
        CHECK ((int) state.getProperty ("uiHeight", 0) > 0);
    });
}

#include <PluginProcessor.h>

#include <dsp/PhysicalCabinet.h>
#include <dsp/Room.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <vector>

/*
    The room microphones: where they stand, what they hear, and how they are switched.

    The room is measured the way the rest of the model is, by its own contribution: the output
    with the room at its mix, less the output with the room at none. The close sound is the same
    in both, so what is left is the room, and the cases below compare rooms with each other.
    Where a question is about the early reflections alone, which a tail would blur, the room is
    asked directly (`Room`) with an impulse, and the early output is read apart from the tail.
*/

namespace
{
    constexpr double rate = 48000.0;

    PhysicalCabinet::Settings defaults()
    {
        PhysicalCabinet::Settings settings;
        settings.cabinet = Physics::Preset::usTrad;
        settings.mics[0].distanceCm = 7.0f;
        settings.mics[0].offsetXCm = -18.5f;
        settings.mics[0].offsetYCm = 18.5f;
        settings.roomMix = 0.35f;
        settings.roomSize = 0.45f;
        settings.roomDamping = 0.4f;
        settings.cabX = 0.5f;
        settings.cabY = 0.0f;
        settings.cabAngleDegrees = 0.0f;
        return settings;
    }

    std::vector<float> pinkNoise (int length, unsigned seed)
    {
        juce::Random random { (int64_t) seed };
        std::vector<float> noise ((size_t) length);
        auto pink = 0.0f;

        for (auto& sample : noise)
        {
            pink += 0.02f * (random.nextFloat() * 2.0f - 1.0f - pink);
            sample = pink * 0.4f;
        }

        return noise;
    }

    struct Channels
    {
        std::vector<float> left, right;
    };

    Channels render (const PhysicalCabinet::Settings& settings, const std::vector<float>& in)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        Channels out;
        out.left.assign (in.size(), 0.0f);
        out.right.assign (in.size(), 0.0f);
        engine.process (in.data(), out.left.data(), out.right.data(), (int) in.size());
        return out;
    }

    /** The room's own output, both channels: with the room at the settings' mix, less the
        output with it at none. */
    Channels roomOf (PhysicalCabinet::Settings settings, const std::vector<float>& in)
    {
        settings.roomMix = 0.0f;
        const auto dry = render (settings, in);

        settings.roomMix = 0.35f;
        const auto wet = render (settings, in);

        Channels room;
        room.left.resize (in.size());
        room.right.resize (in.size());

        for (size_t i = 0; i < in.size(); ++i)
        {
            room.left[i] = wet.left[i] - dry.left[i];
            room.right[i] = wet.right[i] - dry.right[i];
        }

        return room;
    }

    double energyOf (const std::vector<float>& x, size_t from, size_t to)
    {
        auto energy = 0.0;

        for (size_t i = from; i < to; ++i)
            energy += (double) x[i] * (double) x[i];

        return energy;
    }

    double rmsOf (const std::vector<float>& x, size_t from, size_t to)
    {
        return std::sqrt (energyOf (x, from, to) / (double) (to - from));
    }

    /** The room as `Room` alone builds it: a 4x12 against the back wall, facing into the room,
        room size 0.45, with the room microphone A at `fractions` and the given pattern. */
    Room::Shape roomShape (Physics::RoomPoint fractions, float polar)
    {
        Room::Shape shape;
        shape.size = 0.45f;
        shape.damping = 0.4f;
        shape.cabX = 0.5f;
        shape.cabY = 0.0f;
        shape.cabAngleDegrees = 0.0f;
        shape.cabWidthM = 0.78f;
        shape.cabDepthM = 0.36f;
        shape.pair = false;
        shape.micPolar = polar;
        shape.micFractions = { fractions, Physics::defaultRoomMics[1] };
        return shape;
    }
}

TEST_CASE ("Room microphones: moving room microphone A changes what the room hears", "[room][microphones]")
{
    const auto in = pinkNoise (48000 * 3, 0x51);

    auto near = defaults();
    auto moved = defaults();
    moved.roomMics[0] = { 0.2f, 0.8f };

    const auto a = roomOf (near, in);
    const auto b = roomOf (moved, in);

    const auto from = in.size() / 2;
    const auto level = rmsOf (a.left, from, in.size());
    auto difference = 0.0;

    for (size_t i = from; i < in.size(); ++i)
        difference += (double) (a.left[i] - b.left[i]) * (double) (a.left[i] - b.left[i]);

    const auto differenceRms = std::sqrt (difference / (double) (in.size() - from));

    INFO ("room " << level << " moved by " << differenceRms);
    REQUIRE (level > 0.0);
    REQUIRE (differenceRms > 0.1 * level);
}

TEST_CASE ("Room microphones: a pair hears two places, and one is the first in both channels", "[room][microphones]")
{
    const auto in = pinkNoise (48000 * 2, 0x52);

    auto mono = defaults();
    auto pair = defaults();
    pair.roomMicMode = 1;

    const auto one = render (mono, in);
    const auto two = render (pair, in);

    // The first microphone is the first in both channels, so the left is the same whichever
    // the mode: the room and the close sound are the same up to the last bit. The right is the
    // second microphone's, and differs.
    auto leftDifference = 0.0f;

    for (size_t i = 0; i < in.size(); ++i)
        leftDifference = juce::jmax (leftDifference, std::abs (one.left[i] - two.left[i]));

    INFO ("left, largest difference between one and a pair " << leftDifference);
    REQUIRE (leftDifference < 1.0e-6f);

    const auto from = in.size() / 2;
    auto rightDifference = 0.0;

    for (size_t i = from; i < in.size(); ++i)
        rightDifference += std::pow ((double) (one.right[i] - two.right[i]), 2.0);

    const auto rightRms = std::sqrt (rightDifference / (double) (in.size() - from));
    const auto rightLevel = rmsOf (one.right, from, in.size());

    INFO ("right, the second microphone against the first: " << rightRms << " of " << rightLevel);
    REQUIRE (rightRms > 0.02 * rightLevel);
}

TEST_CASE ("Room microphones: a pair's first reflections are not the same in the two channels", "[room][microphones]")
{
    // The early part, read apart from the tail: an impulse, and the first 120 ms of each channel.
    // The left is microphone A and the right is microphone B, so they hear different reflections.
    Room room;
    room.prepare (rate);

    auto shape = roomShape (Physics::defaultRoomMics[0], 0.5f);
    shape.pair = true;
    shape.micFractions[1] = { 0.15f, 0.3f };
    room.build (shape);
    room.snap();

    const auto ramps = Dsp::Ramps::forRate (rate);
    std::vector<float> left, right;

    for (int i = 0; i < 6000; ++i)
    {
        const auto out = room.process (i == 0 ? 1.0f : 0.0f, ramps);
        left.push_back (out.earlyLeft);
        right.push_back (out.earlyRight);
    }

    // The second microphone's share walks in over a few milliseconds, so the window starts after it.
    auto difference = 0.0;

    for (size_t i = 480; i < 5760; ++i)
        difference += std::pow ((double) (left[i] - right[i]), 2.0);

    const auto leftEnergy = energyOf (left, 480, 5760);
    const auto rightEnergy = energyOf (right, 480, 5760);

    INFO ("early energy: left " << leftEnergy << ", right " << rightEnergy << ", difference " << difference);
    REQUIRE (leftEnergy > 0.0);
    REQUIRE (rightEnergy > 0.0);
    REQUIRE (difference > 0.1 * juce::jmax (leftEnergy, rightEnergy));
}

TEST_CASE ("Room microphones: switching between one and a pair is a fade, not a step", "[room][microphones]")
{
    // A steady tone, through two engines that differ only in the room: one at its mix, one at none.
    // Both are switched at the same moment, so the close sound and the model's own restart after the
    // structural fade are the same in both and cancel in the difference. What is left is the room,
    // and its steps are what the switch could have made. The bound is the room's own steady step:
    // a switch that is a fade keeps the room no less smooth across the switch than it was before.
    constexpr int length = 48000 * 2;
    constexpr int switchAt = 48000;
    std::vector<float> in ((size_t) length);

    for (int i = 0; i < length; ++i)
        in[(size_t) i] = 0.05f * std::sin (2.0f * juce::MathConstants<float>::pi * 440.0f * (float) i / (float) rate);

    auto wetSettings = defaults();
    auto drySettings = defaults();
    drySettings.roomMix = 0.0f;

    PhysicalCabinet wet, dry;
    wet.prepare (rate);
    dry.prepare (rate);
    wet.setSettings (wetSettings);
    dry.setSettings (drySettings);

    std::vector<float> wetLeft ((size_t) length), wetRight ((size_t) length);
    std::vector<float> dryLeft ((size_t) length), dryRight ((size_t) length);

    wet.process (in.data(), wetLeft.data(), wetRight.data(), switchAt);
    dry.process (in.data(), dryLeft.data(), dryRight.data(), switchAt);

    wetSettings.roomMicMode = 1;
    drySettings.roomMicMode = 1;
    wet.setSettings (wetSettings);
    dry.setSettings (drySettings);

    wet.process (in.data() + switchAt, wetLeft.data() + switchAt, wetRight.data() + switchAt, length - switchAt);
    dry.process (in.data() + switchAt, dryLeft.data() + switchAt, dryRight.data() + switchAt, length - switchAt);

    std::vector<float> room ((size_t) length);

    for (size_t i = 0; i < room.size(); ++i)
        room[i] = wetLeft[i] - dryLeft[i];

    const auto stepOf = [&room] (int from, int to)
    {
        auto largest = 0.0f;

        for (int i = from + 1; i < to; ++i)
            largest = juce::jmax (largest, std::abs (room[(size_t) i] - room[(size_t) (i - 1)]));

        return largest;
    };

    const auto steady = stepOf (switchAt / 2, switchAt);
    const auto across = stepOf (switchAt, switchAt + 4800);

    INFO ("room's steady step " << steady << ", across the switch " << across);
    REQUIRE (steady > 0.0f);
    REQUIRE (across <= 1.5f * steady);
}

TEST_CASE ("Room microphones: an omnidirectional room microphone hears the wall behind it, a cardioid does not", "[room][microphones]")
{
    // The cabinet is against the back wall, facing into the room, and the microphone stands near
    // the front wall, aimed back at the cabinet. The front wall is behind the microphone, so its
    // reflection arrives from behind: an omnidirectional microphone hears it, and a cardioid,
    // which is aimed the other way, does not. The early reflections are read apart from the tail.
    const auto earlyOf = [] (float polar)
    {
        Room room;
        room.prepare (rate);
        room.build (roomShape ({ 0.5f, 0.95f }, polar));
        room.snap();

        const auto ramps = Dsp::Ramps::forRate (rate);
        std::vector<float> early;
        early.reserve (12000);

        for (int i = 0; i < 12000; ++i)
            early.push_back (room.process (i == 0 ? 1.0f : 0.0f, ramps).earlyLeft);

        return energyOf (early, 0, early.size());
    };

    const auto omni = earlyOf (0.0f);
    const auto cardioid = earlyOf (0.5f);

    INFO ("early energy: omni " << omni << ", cardioid " << cardioid);
    REQUIRE (omni > 0.0);
    REQUIRE (omni > 1.2 * cardioid);
}

TEST_CASE ("Room microphones: the room does not move when the close microphone does", "[room][microphones]")
{
    // The room is fed the cabinet, not the close microphone, and its level is taken out of the
    // close microphone's level compensation: so the room's own output is the same whatever the
    // close microphone's distance is, to the last bit or very nearly.
    const auto in = pinkNoise (48000 * 3, 0x53);

    auto near = defaults();
    auto far = defaults();
    far.mics[0].distanceCm = 20.0f;

    const auto a = roomOf (near, in);
    const auto b = roomOf (far, in);

    const auto from = in.size() / 2;
    const auto levelA = rmsOf (a.left, from, in.size());
    const auto levelB = rmsOf (b.left, from, in.size());

    INFO ("room at 7 cm " << levelA << ", at 20 cm " << levelB);
    REQUIRE (levelA > 0.0);
    REQUIRE_THAT (20.0 * std::log10 (levelB / levelA), Catch::Matchers::WithinAbs (0.0, 0.1));
}

TEST_CASE ("Room microphones: the room's level at the defaults is the level it had", "[room][level]")
{
    // The room's RMS at the defaults, before the room microphones existed: the output with the
    // room at its mix less the output with it at none, pink noise, both channels, the second
    // half of six seconds. It was measured on the code before the change, and the room's level
    // is held to it within half a decibel.
    constexpr double beforeTheChange = 0.00797698937;

    const auto in = pinkNoise ((int) (rate * 6.0), 0x400f);
    const auto room = roomOf (defaults(), in);

    const auto from = in.size() / 2;
    const auto energy = energyOf (room.left, from, in.size()) + energyOf (room.right, from, in.size());
    const auto level = std::sqrt (energy / (double) (2 * (in.size() - from)));

    INFO ("room RMS at the defaults " << level << ", before the change " << beforeTheChange);
    REQUIRE_THAT (20.0 * std::log10 (level / beforeTheChange), Catch::Matchers::WithinAbs (0.0, 0.5));
}

TEST_CASE ("Room microphones: a session saved before them opens where the old room microphone stood", "[state][room][microphones]")
{
    // A session with a cabinet that is not the default, moved in its room, with the room at a
    // different size and the close microphone moved across the baffle. It has no room microphone
    // place, so it is brought to the place the old on-axis room microphone had: a Mono cardioid,
    // at that place, with the second microphone at its default.
    PluginProcessor source;
    source.prepareToPlay (rate, 512);

    const auto set = [&source] (const char* id, float value)
    {
        if (auto* parameter = source.getAPVTS().getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };

    set (ParamID::physRoomSize, 0.75f);
    set (ParamID::physCabX, 0.3f);
    set (ParamID::physCabY, 0.2f);
    set (ParamID::physCabAngle, -25.0f);
    set (ParamID::physOffsetX, 12.0f);

    juce::MemoryBlock block;
    source.getStateInformation (block);

    // Strip the room microphone places, so the session is one from before they existed.
    auto xml = PluginProcessor::getXmlFromBinary (block.getData(), (int) block.getSize());
    REQUIRE (xml != nullptr);

    auto tree = juce::ValueTree::fromXml (*xml);

    for (const auto* id : { ParamID::physRoomMicMode, ParamID::physRoomMicPattern, ParamID::physRoomMicX,
                            ParamID::physRoomMicY, ParamID::physRoomMic2X, ParamID::physRoomMic2Y })
    {
        const auto child = tree.getChildWithProperty ("id", id);

        if (child.isValid())
            tree.removeChild (child, nullptr);
    }

    juce::MemoryBlock old;
    PluginProcessor::copyXmlToBinary (*tree.createXml(), old);

    PluginProcessor restored;
    restored.prepareToPlay (rate, 512);
    restored.setStateInformation (old.getData(), (int) old.getSize());

    const auto value = [&restored] (const char* id)
    {
        return restored.getAPVTS().getRawParameterValue (id)->load();
    };

    // The place the old code would have put it: out along the cabinet's front at 1.2 + 1.3 x size
    // metres, across by the close microphone's offset, held inside the walls.
    const auto& cabinet = Physics::cabinets[(size_t) ParamID::defaultCabinet];
    const auto room = Physics::placeCabinet (Physics::roomFor (0.75f), { 0.3f, 0.2f, -25.0f }, cabinet.baffleWidthM, cabinet.depthM);
    const auto distance = 1.2f + 1.3f * 0.75f;
    const auto yaw = juce::degreesToRadians (-25.0f);
    const auto across = 0.12f;
    const auto oldX = juce::jlimit (0.3f, room.width - 0.3f, room.positionX + across * std::cos (yaw) + distance * std::sin (yaw));
    const auto oldY = juce::jlimit (0.3f, room.depth - 0.3f, room.positionY - across * std::sin (yaw) + distance * std::cos (yaw));
    const auto expected = Physics::roomMicFractions (room, oldX, oldY);

    CHECK_THAT (value (ParamID::physRoomMicMode), Catch::Matchers::WithinAbs (0.0f, 1.0e-6f));
    CHECK_THAT (value (ParamID::physRoomMicPattern), Catch::Matchers::WithinAbs ((float) Physics::defaultRoomMicPattern, 1.0e-6f));
    CHECK_THAT (value (ParamID::physRoomMicX), Catch::Matchers::WithinAbs (expected.x, 0.002));
    CHECK_THAT (value (ParamID::physRoomMicY), Catch::Matchers::WithinAbs (expected.y, 0.002));
    CHECK_THAT (value (ParamID::physRoomMic2X), Catch::Matchers::WithinAbs (Physics::defaultRoomMics[1].x, 1.0e-4));
    CHECK_THAT (value (ParamID::physRoomMic2Y), Catch::Matchers::WithinAbs (Physics::defaultRoomMics[1].y, 1.0e-4));

    // And the place is where the old code stood it, in metres.
    const auto mic = Room::roomMicrophone (room, { value (ParamID::physRoomMicX), value (ParamID::physRoomMicY) });
    CHECK_THAT (mic.position.x, Catch::Matchers::WithinAbs (oldX, 0.002));
    CHECK_THAT (mic.position.y, Catch::Matchers::WithinAbs (oldY, 0.002));
}

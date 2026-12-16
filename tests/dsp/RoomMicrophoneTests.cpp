#include <PluginProcessor.h>

#include <dsp/PhysicalCabinet.h>
#include <dsp/Room.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <initializer_list>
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
        const auto out = room.process (i == 0 ? 1.0f : 0.0f, 0.0f, ramps);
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
            early.push_back (room.process (i == 0 ? 1.0f : 0.0f, 0.0f, ramps).earlyLeft);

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

TEST_CASE ("Room microphones: the direct sound falls as one over the distance, and the tail does not", "[room][microphones]")
{
    // A room microphone moved away from the cabinet hears less of it: its direct sound falls by the
    // ratio of the distances, six decibels each time the distance doubles. The diffuse tail fills
    // the room and is the same wherever the microphone stands.
    const auto ramps = Dsp::Ramps::forRate (rate);

    struct Heard { float distance; double direct; double tail; };

    const auto listen = [&] (Physics::RoomPoint fractions)
    {
        Room room;
        room.prepare (rate);
        room.build (roomShape (fractions, 0.0f));
        room.snap();

        std::vector<float> early, late;

        for (int i = 0; i < (int) rate; ++i)
        {
            const auto out = room.process (i == 0 ? 1.0f : 0.0f, 0.0f, ramps);
            early.push_back (out.earlyLeft);
            late.push_back (out.lateLeft);
        }

        // The direct sound is the first arrival, a one-pole at the corner the cabinet's beam leaves it
        // (under a kilohertz well off the axis, nearly the whole band on it): its sum is its gain,
        // gathered up to where the floor's reflection, the next to arrive, comes in.
        const auto distance = room.roomMicrophoneDistance();
        const auto arrival = (int) std::round (distance / Physics::speedOfSound * rate);
        const auto source = 0.38f, height = Room::roomMicHeightM;
        const auto across = std::sqrt (juce::jmax (0.0f, distance * distance - (height - source) * (height - source)));
        const auto floor = std::sqrt (across * across + (height + source) * (height + source));
        const auto floorArrival = (int) std::floor (floor / Physics::speedOfSound * rate);
        auto direct = 0.0;

        for (int i = arrival - 4; i < juce::jmin (arrival + 96, floorArrival - 2); ++i)
            direct += early[(size_t) i];

        return Heard { distance, direct, rmsOf (late, (size_t) (0.2 * rate), late.size()) };
    };

    const auto near = listen ({ 0.5f, 0.12f });
    const auto far = listen ({ 0.5f, 0.85f });

    const auto expected = 20.0 * std::log10 ((double) far.distance / near.distance);
    const auto directDrop = 20.0 * std::log10 (near.direct / far.direct);
    const auto tailDrop = 20.0 * std::log10 (near.tail / far.tail);

    INFO ("near " << near.distance << " m, far " << far.distance << " m: the direct sound falls " << directDrop
          << " dB against " << expected << " dB for the distance, the tail " << tailDrop << " dB");
    REQUIRE (far.distance > 2.0f * near.distance);
    // Within a decibel and a half: the near microphone, standing higher above the cabinet's axis
    // than the far one, is also further off its beam, and hears a little less of it for that.
    CHECK_THAT (directDrop, Catch::Matchers::WithinAbs (expected, 1.5));
    CHECK_THAT (tailDrop, Catch::Matchers::WithinAbs (0.0, 1.5));
}

namespace
{
    /** The room's whole answer, early and late, to an impulse into the cabinet's front (`front`) and
        its back (`back`), heard by room microphone A at `fractions`, omnidirectional, in a damped room
        with the cabinet in its middle: its energy in each band of `edges`, decibels. */
    std::vector<double> roomBands (Physics::RoomPoint fractions, float front, float back, std::initializer_list<float> edges)
    {
        Room room;
        room.prepare (rate);
        auto shape = roomShape (fractions, 0.0f);
        shape.cabY = 0.5f;
        shape.damping = 1.0f;
        shape.rearOpen = back != 0.0f;
        shape.rearRadiusM = 0.22f;
        shape.rearHeightM = 0.38f;
        room.build (shape);
        room.snap();

        const auto ramps = Dsp::Ramps::forRate (rate);
        constexpr int order = 15, size = 1 << order;
        std::vector<float> spectrum ((size_t) (2 * size), 0.0f);

        for (int i = 0; i < size; ++i)
        {
            const auto out = room.process (i == 0 ? front : 0.0f, i == 0 ? back : 0.0f, ramps);
            spectrum[(size_t) i] = out.earlyLeft + out.lateLeft;
        }

        juce::dsp::FFT (order).performFrequencyOnlyForwardTransform (spectrum.data());

        std::vector<double> result;
        const std::vector<float> bounds (edges);

        for (size_t b = 0; b + 1 < bounds.size(); ++b)
        {
            auto energy = 0.0;

            for (auto k = (int) (bounds[b] / rate * size); k < (int) (bounds[b + 1] / rate * size); ++k)
                energy += (double) spectrum[(size_t) k] * spectrum[(size_t) k];

            result.push_back (10.0 * std::log10 (energy + 1.0e-30));
        }

        return result;
    }

    const Physics::RoomPoint inFront { 0.5f, 0.95f }, atTheSide { 0.98f, 0.5f }, behind { 0.5f, 0.05f };
}

TEST_CASE ("Room microphones: behind the cabinet, it is heard dark", "[room][microphones]")
{
    // A cabinet's front beams, and behind it the box is in the way: the sound comes round it late, and
    // only what is long against the way round bends round at all. The room behind is fed by the
    // cabinet's power, which is darker than its front. So a microphone behind hears the bottom and
    // little of the top, as one behind a real cabinet does.
    const auto front = roomBands (inFront, 1.0f, 0.0f, { 125.0f, 500.0f, 3000.0f, 8000.0f });
    const auto back = roomBands (behind, 1.0f, 0.0f, { 125.0f, 500.0f, 3000.0f, 8000.0f });

    const auto tilt = [] (const std::vector<double>& b) { return b[2] - b[0]; };

    INFO ("top against bottom: " << tilt (front) << " dB in front, " << tilt (back) << " behind");
    REQUIRE (tilt (back) < tilt (front) - 6.0);
}

TEST_CASE ("Room microphones: an open back is a dipole, and it is nulled at the side", "[room][microphones]")
{
    // The back of a cone is its front inverted. Heard straight in front, the back is late by the way
    // round the box, half a metre, and in a room whose reflections fill the rest it takes little of
    // the front above the bottom octave; at the side the two ways are about as long, and the bottom
    // cancels nearly whole -- the figure-8 an open combo has in a room.
    const auto bass = [] (Physics::RoomPoint at, float back)
    {
        return roomBands (at, 1.0f, back, { 40.0f, 160.0f })[0];
    };

    const auto frontLoss = bass (inFront, 0.0f) - bass (inFront, -1.0f);
    const auto sideLoss = bass (atTheSide, 0.0f) - bass (atTheSide, -1.0f);

    INFO ("the back against the front, 40 to 160 Hz: " << frontLoss << " dB less in front, " << sideLoss << " at the side");
    REQUIRE (sideLoss > 6.0);
    REQUIRE (sideLoss > frontLoss + 4.0);
}

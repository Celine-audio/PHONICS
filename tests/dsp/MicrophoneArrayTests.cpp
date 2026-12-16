#include <dsp/PhysicalCabinet.h>
#include <physics/Physics.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

/*
    Up to four close microphones on one cabinet, and the cabinet placed and turned in its
    room.

    The microphones are checked against each other, which is the property a second
    microphone has to keep: two at one place are one microphone twice, a polarity flipped
    one cancels the first, and one switched on and off in the middle of a tone is a fade,
    not a click, and leaves nothing behind once it is off.

    The room is checked the way the room is heard: what it adds, whether turning the cabinet
    toward a wall gives that wall a louder first word, and that it does not move when the
    primary microphone is switched off.
*/

namespace
{
    constexpr double rate = 48000.0;

    PhysicalCabinet::Settings settingsFor (int cabinet)
    {
        PhysicalCabinet::Settings settings;
        settings.cabinet = cabinet;
        settings.roomMix = 0.0f;
        settings.mics[0].distanceCm = 7.0f;
        settings.mics[0].offsetXCm = -18.5f;
        settings.mics[0].offsetYCm = 18.5f;
        return settings;
    }

    std::vector<float> tone (int length, double hz, float amplitude)
    {
        std::vector<float> in ((size_t) length);
        const auto step = 2.0 * juce::MathConstants<double>::pi * hz / rate;

        for (int i = 0; i < length; ++i)
            in[(size_t) i] = amplitude * (float) std::sin (step * (double) i);

        return in;
    }

    struct Rendered
    {
        std::vector<float> left, right;
    };

    /** Runs `in` through `engine` in `blockSize` pieces, as a host would, from `from` for
        `count` samples into the same buffers. */
    void render (PhysicalCabinet& engine, const std::vector<float>& in, Rendered& out,
                 int from, int count, int blockSize = 512)
    {
        for (int start = from; start < from + count; start += blockSize)
        {
            const auto n = juce::jmin (blockSize, from + count - start);
            engine.process (in.data() + start, out.left.data() + start, out.right.data() + start, n);
        }
    }

    Rendered renderAll (const PhysicalCabinet::Settings& settings, const std::vector<float>& in)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        Rendered out { std::vector<float> (in.size(), 0.0f), std::vector<float> (in.size(), 0.0f) };
        render (engine, in, out, 0, (int) in.size());
        return out;
    }

    float peakOf (const std::vector<float>& values, size_t from, size_t to)
    {
        auto peak = 0.0f;

        for (auto i = from; i < to; ++i)
            peak = juce::jmax (peak, std::abs (values[i]));

        return peak;
    }

    float rmsOf (const std::vector<float>& values, size_t from, size_t to)
    {
        auto energy = 0.0;

        for (auto i = from; i < to; ++i)
            energy += (double) values[i] * (double) values[i];

        return (float) std::sqrt (energy / (double) juce::jmax<size_t> (1, to - from));
    }
}

//==============================================================================
TEST_CASE ("Microphones: two at one place are one microphone twice", "[microphones]")
{
    const auto one = settingsFor (Physics::Preset::usTrad);

    auto two = one;
    two.mics[1] = one.mics[0];   // same model, place, angle and level, and switched on

    const auto in = tone (48000, 300.0, 0.05f);
    const auto a = renderAll (one, in);
    const auto b = renderAll (two, in);

    // The last quarter second, once the second microphone's own state has settled in. The
    // two chains are the same arithmetic on the same ring, so only rounding can differ.
    const auto from = in.size() * 3 / 4;
    const auto scale = peakOf (a.left, from, in.size());

    auto worst = 0.0f;

    for (auto i = from; i < in.size(); ++i)
        worst = juce::jmax (worst, std::abs (b.left[i] - 2.0f * a.left[i]));

    INFO ("worst difference " << worst << " against a peak of " << scale);
    REQUIRE (scale > 0.01f);
    REQUIRE (worst < 2.0e-4f * scale);
}

TEST_CASE ("Microphones: tipping one up or down changes what it hears, and level is the old aim", "[microphones]")
{
    // Off the centre of a cone, aimed at it: tipping the capsule up turns it towards one part of
    // the baffle and away from another, so what it hears changes -- and tipping it down by the
    // same amount is not the same picture, because the cones are not placed symmetrically about it.
    const auto level = settingsFor (Physics::Preset::usTrad);

    auto up = level;
    up.mics[0].elevationDegrees = 30.0f;

    auto down = level;
    down.mics[0].elevationDegrees = -30.0f;

    const auto in = tone (24000, 2000.0, 0.05f);
    const auto a = renderAll (level, in);
    const auto b = renderAll (up, in);
    const auto c = renderAll (down, in);

    const auto from = in.size() / 2;
    const auto levelRms = rmsOf (a.left, from, in.size());
    const auto upRms = rmsOf (b.left, from, in.size());
    const auto downRms = rmsOf (c.left, from, in.size());

    INFO ("level " << levelRms << " up " << upRms << " down " << downRms);
    REQUIRE (std::abs (upRms - levelRms) > 0.01f * levelRms);
    REQUIRE (std::abs (downRms - levelRms) > 0.01f * levelRms);

    // Aimed level, the vertical aim adds an exact zero: the output is the output it always was,
    // sample for sample, with the elevation set to zero on purpose.
    auto explicitZero = level;
    explicitZero.mics[0].elevationDegrees = 0.0f;
    const auto d = renderAll (explicitZero, in);

    for (size_t i = 0; i < in.size(); ++i)
        REQUIRE (juce::exactlyEqual (a.left[i], d.left[i]));
}

TEST_CASE ("Microphones: one flipped beside another cancels it", "[microphones]")
{
    const auto one = settingsFor (Physics::Preset::usTrad);

    auto flipped = one;
    flipped.mics[1] = one.mics[0];
    flipped.mics[1].invert = true;

    const auto in = tone (48000, 300.0, 0.05f);
    const auto a = renderAll (one, in);
    const auto b = renderAll (flipped, in);

    const auto from = in.size() * 3 / 4;
    const auto scale = peakOf (a.left, from, in.size());

    INFO ("the sum peaks at " << peakOf (b.left, from, in.size()) << " against " << scale << " alone");
    REQUIRE (scale > 0.01f);
    REQUIRE (peakOf (b.left, from, in.size()) < 2.0e-4f * scale);
}

TEST_CASE ("Microphones: switching one on and off is a fade, and it leaves nothing behind", "[microphones]")
{
    const auto one = settingsFor (Physics::Preset::usTrad);

    auto two = one;
    two.mics[1] = one.mics[0];
    two.mics[1].offsetXCm = 9.0f;   // not on the first microphone's cone, so it is heard differently
    two.mics[1].distanceCm = 14.0f;

    constexpr int total = 96000;
    constexpr int on = 24000;
    constexpr int off = 60000;

    const auto in = tone (total, 300.0, 0.05f);
    const auto reference = renderAll (one, in);

    // The same model, with the second microphone on only between `on` and `off`.
    PhysicalCabinet engine;
    engine.prepare (rate);
    engine.setSettings (one);

    Rendered switched { std::vector<float> (in.size(), 0.0f), std::vector<float> (in.size(), 0.0f) };
    render (engine, in, switched, 0, on);

    engine.setSettings (two);
    render (engine, in, switched, on, off - on);

    engine.setSettings (one);
    render (engine, in, switched, off, total - off);

    // What the second microphone adds, sample by sample, and how far it moves between one
    // sample and the next. A switch made in a single sample would be a step as big as the
    // microphone's whole level; a ramp moves by a few per cent of it, which is the tone's
    // own slope plus the ramp.
    std::vector<float> added (in.size());

    for (size_t i = 0; i < in.size(); ++i)
        added[i] = switched.left[i] - reference.left[i];

    const auto peak = peakOf (added, 0, in.size());
    auto steepest = 0.0f;

    for (auto edge : { (size_t) on, (size_t) off })
        for (auto i = edge - 256; i < edge + 1024; ++i)
            steepest = juce::jmax (steepest, std::abs (added[i] - added[i - 1]));

    INFO ("steepest step " << steepest << " against a peak of " << peak);
    REQUIRE (peak > 0.005f);
    REQUIRE (steepest < 0.25f * peak);

    // Once it is off and has faded, the second microphone is gone: the output is the first
    // microphone alone, to the bit, as if it had never been turned on.
    auto identical = true;

    for (auto i = (size_t) off + 6000; i < in.size(); ++i)
        identical = identical && juce::exactlyEqual (switched.left[i], reference.left[i]);

    REQUIRE (identical);
}

TEST_CASE ("Microphones: a switched-off microphone costs nothing", "[microphones]")
{
    // A model with four microphones, three of them off, must be the one-microphone model
    // to the bit: an off microphone is not run at all.
    const auto one = settingsFor (Physics::Preset::usTrad);

    auto allOff = one;
    for (auto& mic : allOff.mics)
        mic.enabled = false;
    allOff.mics[0].enabled = true;
    allOff.mics[2].model = 4;   // a different model in an off microphone is not a change

    const auto in = tone (24000, 300.0, 0.05f);
    const auto a = renderAll (one, in);
    const auto b = renderAll (allOff, in);

    auto identical = true;

    for (size_t i = 0; i < in.size(); ++i)
        identical = identical && juce::exactlyEqual (a.left[i], b.left[i]);

    REQUIRE (identical);
}

//==============================================================================
TEST_CASE ("Microphones: microphone 1 switched off is silent up close and leaves the room where it was", "[microphones][room]")
{
    // The primary is switched like the others, but the room is fed by the cabinet and its share is
    // scaled by the primary's level, which is still followed while the primary is off. So the room
    // heard with microphone 1 off must be the room heard with it on, and the close sound must go.
    auto on = settingsFor (Physics::Preset::usTrad);
    on.roomMix = 0.35f;

    auto off = on;
    off.mics[0].enabled = false;

    auto onDry = on;
    onDry.roomMix = 0.0f;
    auto offDry = off;
    offDry.roomMix = 0.0f;

    const auto in = tone (96000, 110.0, 0.2f);

    // The room alone, as the difference between a mix of 0.35 and a mix of nothing.
    const auto roomOn = renderAll (on, in);
    const auto roomOnDry = renderAll (onDry, in);
    const auto roomOff = renderAll (off, in);
    const auto roomOffDry = renderAll (offDry, in);

    std::vector<float> heardOn (in.size()), heardOff (in.size());

    for (size_t i = 0; i < in.size(); ++i)
    {
        heardOn[i] = roomOn.left[i] - roomOnDry.left[i];
        heardOff[i] = roomOff.left[i] - roomOffDry.left[i];
    }

    const auto peakRoom = peakOf (heardOn, 0, heardOn.size());
    REQUIRE (peakRoom > 1.0e-3f);
    REQUIRE (peakOf (heardOff, 0, heardOff.size()) > 1.0e-3f);

    auto worst = 0.0f;

    for (size_t i = 0; i < in.size(); ++i)
        worst = juce::jmax (worst, std::abs (heardOn[i] - heardOff[i]));

    INFO ("room difference " << worst << " against a peak of " << peakRoom);
    REQUIRE (worst <= 1.0e-4f * peakRoom);

    // With microphone 1 off the close sound is gone: what is left is the room, and at no mix at all
    // there is nothing to hear once the switch has landed.
    const auto silent = renderAll (offDry, in);
    REQUIRE (peakOf (silent.left, in.size() / 2, in.size()) == 0.0f);
    REQUIRE (peakOf (silent.right, in.size() / 2, in.size()) == 0.0f);
}

TEST_CASE ("Microphones: with microphone 1 off the room does not depend on the primary's distance", "[microphones][room]")
{
    // The room's share is divided by the primary's level and multiplied back in, so the primary's
    // distance (which sets that level) must not reach the room while the primary is off.
    auto near = settingsFor (Physics::Preset::usTrad);
    near.roomMix = 0.35f;
    near.mics[0].enabled = false;

    auto far = near;
    far.mics[0].distanceCm = 20.0f;

    const auto in = tone (96000, 110.0, 0.2f);
    const auto a = renderAll (near, in);
    const auto b = renderAll (far, in);

    const auto peak = peakOf (a.left, 0, a.left.size());
    REQUIRE (peak > 1.0e-3f);

    auto worst = 0.0f;

    for (size_t i = 0; i < in.size(); ++i)
        worst = juce::jmax (worst, std::abs (a.left[i] - b.left[i]));

    INFO ("room difference " << worst << " against a peak of " << peak);
    REQUIRE (worst <= 1.0e-4f * peak);
}

TEST_CASE ("Microphones: all of them off leaves the room audible and the close sound silent", "[microphones][room]")
{
    auto allOff = settingsFor (Physics::Preset::usTrad);
    allOff.roomMix = 0.35f;

    for (auto& mic : allOff.mics)
        mic.enabled = false;

    const auto in = tone (96000, 110.0, 0.2f);
    const auto out = renderAll (allOff, in);

    REQUIRE (rmsOf (out.left, in.size() / 2, in.size()) > 1.0e-3f);
    REQUIRE (rmsOf (out.right, in.size() / 2, in.size()) > 1.0e-3f);
}

TEST_CASE ("Room: turning the cabinet changes what the room hears", "[room]")
{
    // The room's own contribution: the output with the room at its mix, less the output
    // with it at none. The close microphone is the same in both, so what is left is the room.
    const auto roomOf = [] (PhysicalCabinet::Settings settings)
    {
        const auto in = tone (48000, 1000.0, 0.05f);

        settings.roomMix = 0.0f;
        const auto dry = renderAll (settings, in);

        settings.roomMix = 0.7f;
        const auto wet = renderAll (settings, in);

        std::vector<float> difference (in.size());

        for (size_t i = 0; i < in.size(); ++i)
            difference[i] = wet.left[i] - dry.left[i];

        return rmsOf (difference, in.size() / 2, in.size());
    };

    auto into = settingsFor (Physics::Preset::usTrad);
    into.cabX = 0.5f;
    into.cabY = 0.0f;
    into.cabAngleDegrees = 0.0f;

    auto turned = into;
    turned.cabAngleDegrees = 40.0f;

    const auto a = roomOf (into);
    const auto b = roomOf (turned);

    INFO ("room level facing into the room " << a << ", turned 40 degrees " << b);
    REQUIRE (a > 0.0f);
    REQUIRE (std::abs (b - a) > 0.01f * a);
}

TEST_CASE ("Room: the cabinet's footprint stays off every wall", "[room]")
{
    // A turned cabinet's bounding box is what must clear the walls, at every size of room
    // and every place the placement can put it.
    const auto clearance = Physics::wallClearanceM;

    for (float size = 0.0f; size <= 1.0f; size += 0.25f)
        for (float x = 0.0f; x <= 1.0f; x += 0.25f)
            for (float y = 0.0f; y <= 1.0f; y += 0.25f)
                for (float angle = -90.0f; angle <= 90.0f; angle += 15.0f)
                {
                    const auto cabinet = Physics::layoutFor (Physics::Preset::usTrad);
                    const auto room = Physics::placeCabinet (Physics::roomFor (size),
                                                             { x, y, angle },
                                                             cabinet.widthM, cabinet.depthM);

                    const auto t = juce::degreesToRadians (angle);
                    const auto halfX = 0.5f * cabinet.widthM * std::abs (std::cos (t))
                                     + 0.5f * cabinet.depthM * std::abs (std::sin (t));
                    const auto halfY = 0.5f * cabinet.widthM * std::abs (std::sin (t))
                                     + 0.5f * cabinet.depthM * std::abs (std::cos (t));

                    INFO ("size " << size << " x " << x << " y " << y << " angle " << angle);
                    REQUIRE (room.positionX - halfX >= clearance - 1.0e-4f);
                    REQUIRE (room.width - room.positionX - halfX >= clearance - 1.0e-4f);
                    REQUIRE (room.positionY - halfY >= clearance - 1.0e-4f);
                    REQUIRE (room.depth - room.positionY - halfY >= clearance - 1.0e-4f);
                }
}

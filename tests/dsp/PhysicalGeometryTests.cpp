#include <dsp/PhysicalCabinet.h>
#include <dsp/Enclosure.h>
#include <dsp/Motor.h>
#include <physics/Physics.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

/*
    The parts of the model that are geometry and bookkeeping rather than tone: which
    cones are in the sum, which way the port faces, what the room-size knob reaches, and
    the numbers the readout column prints. Each case here failed before the fix it is
    named after, which is why it exists.
*/

namespace
{
    constexpr double rate = 48000.0;

    PhysicalCabinet::Settings dry (int cabinet, int mic)
    {
        PhysicalCabinet::Settings settings;
        settings.cabinet = cabinet;
        settings.mics[0].model = mic;
        settings.roomMix = 0.0f;
        return settings;
    }

    float rmsAt (const PhysicalCabinet::Settings& settings, float hz)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        // Long enough for a fifteen-hertz sine to settle through a port tuned below forty.
        constexpr int length = 96000;
        std::vector<float> in ((size_t) length), left ((size_t) length), right ((size_t) length);

        const auto step = 2.0 * juce::MathConstants<double>::pi * (double) hz / rate;

        for (int i = 0; i < length; ++i)
            in[(size_t) i] = 0.05f * (float) std::sin (step * (double) i);

        engine.process (in.data(), left.data(), right.data(), length);

        auto energy = 0.0;

        for (int i = length / 2; i < length; ++i)
            energy += (double) left[(size_t) i] * (double) left[(size_t) i];

        return (float) std::sqrt (energy / (double) (length / 2));
    }

    float db (float a, float b) { return 20.0f * std::log10 (juce::jmax (1.0e-12f, a) / juce::jmax (1.0e-12f, b)); }

    constexpr int condenser = 2;   // a low cut at 20 Hz, so the box is what is measured
    constexpr int eightByTen = Physics::Preset::usSv810;
    constexpr int oneByFifteen = Physics::Preset::britDbs115;
}

//==============================================================================
TEST_CASE ("Physics: a port cancels the cone below its tuning", "[physics]")
{
    // Below fb the port's air moves opposite to the cone's front, and the two cancel: that is
    // the vented box's fourth-order roll-off. With the port added in the cone's polarity they
    // summed instead, and the bottom octave came up rather than down. Measured on what the box
    // radiates -- the cone and the port together, as far off as the room hears them -- since a
    // capsule seven centimetres off the cone hears the cone's near field, whose proximity lift
    // rises six decibels an octave towards the bottom and would be measured instead.
    const auto& spec = Physics::cabinets[(size_t) oneByFifteen];
    REQUIRE (spec.tuningHz > 0.0f);

    const auto layout = Physics::layoutFor (oneByFifteen);

    const auto radiated = [&] (float hz)
    {
        Motor motor;
        motor.prepare (4096);
        motor.build (*spec.driver, layout.count, rate);

        const auto size = Physics::sizeOf (*spec.driver);
        std::array<const Physics::DriverSpec*, Physics::numSizes> present {};
        present[(size_t) size] = spec.driver;

        Enclosure box;
        box.prepare (rate);
        box.build (layout, Physics::materials[(size_t) spec.material], present, *spec.driver, false, rate);

        auto energy = 0.0;
        auto peak = 0.0f;
        const auto length = (int) rate;
        std::array<float, Physics::numSizes> flow {};

        for (int i = 0; i < length; ++i)
        {
            motor.step (0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / rate),
                        box.pressureOn (size), peak);
            flow[(size_t) size] = motor.volumeVelocity();
            box.step (flow);

            auto out = motor.radiatedPressure();

            for (int p = 0; p < box.activePorts(); ++p)
                out += box.portRadiation (p) / (float) layout.count;

            if (i >= length / 2)
                energy += (double) out * out;
        }

        return (float) std::sqrt (energy / (double) (length / 2));
    };

    const auto dropDb = db (radiated (spec.tuningHz * 0.5f), radiated (spec.tuningHz * 2.0f));

    WARN ("1x15: an octave below tuning is " << dropDb << " dB against an octave above");

    // In the cone's polarity the port filled in what it should have cancelled, and the drop
    // was a few decibels; a vented box's is the best part of thirty.
    REQUIRE (dropDb < -16.0f);
}

TEST_CASE ("Physics: every cone of the 8x10 is in the sum", "[physics]")
{
    // A capsule on the bottom-left cone and one on the top-left cone see the same cabinet
    // turned upside down, so they hear the same thing. With six cones modelled the bottom
    // pair was missing, and the capsule over it was hearing cones half a metre away.
    const auto& spec = Physics::cabinets[(size_t) eightByTen];
    REQUIRE (spec.driverCount == 8);

    const auto brightness = [&] (int cone)
    {
        auto settings = dry (eightByTen, condenser);
        settings.mics[0].distanceCm = 4.0f;
        settings.mics[0].offsetXCm = spec.positions[cone].x * 100.0f;
        settings.mics[0].offsetYCm = spec.positions[cone].y * 100.0f;

        return db (rmsAt (settings, 3000.0f), rmsAt (settings, 300.0f));
    };

    const auto top = brightness (0);
    const auto bottom = brightness (6);

    INFO ("top cone " << top << " dB, bottom cone " << bottom << " dB");
    REQUIRE (std::abs (top - bottom) < 0.5f);
}

TEST_CASE ("Physics: the room-size control resizes the room", "[physics]")
{
    // It used to move only the room microphone: the walls, and so the reverberation time,
    // were rebuilt with the model and nowhere else.
    PhysicalCabinet engine;
    engine.prepare (rate);

    auto settings = dry (3, 0);
    settings.roomMix = 0.5f;
    settings.roomSize = 0.0f;
    engine.setSettings (settings);

    const auto small = engine.getRoomReverbSeconds();

    settings.roomSize = 1.0f;
    engine.setSettings (settings);

    std::vector<float> in (48000, 0.0f), left (48000), right (48000);
    engine.process (in.data(), left.data(), right.data(), (int) in.size());

    const auto big = engine.getRoomReverbSeconds();
    const auto expected = Physics::reverberationTime (Physics::roomFor (1.0f),
                                                      0.06f + 0.62f * settings.roomDamping);

    INFO ("small " << small << " s, big " << big << " s, expected " << expected << " s");
    REQUIRE (big > small * 1.2f);
    REQUIRE (std::abs (big - expected) < 0.01f);
}

TEST_CASE ("Physics: the early reflections are first and second order", "[physics]")
{
    // The earliest reflection a room microphone hears off a cabinet standing against a
    // wall is one bounce, and it arrives later than the direct path but well inside the
    // first twenty milliseconds. The lattice this replaced had no first-order images at
    // all, so its earliest was three walls deep.
    PhysicalCabinet engine;
    engine.prepare (rate);
    engine.setSettings (dry (3, 0));

    // Twenty-four images exist; a cardioid pointed at the cabinet is deaf to the one or
    // two arriving straight from behind it, and those are dropped rather than played at
    // nothing.
    REQUIRE (engine.getReflectionCount() >= 20);
    REQUIRE (engine.getReflectionCount() <= 24);

    // An image one wall away is the direct path's 1/r against its own: a cardioid pointed
    // back at the cabinet still hears a good fraction of the floor.
    REQUIRE (engine.getFirstReflectionGain() > 0.2f);
}

TEST_CASE ("Physics: the alignment readout is the box's Q, not its reciprocal", "[physics]")
{
    // A sealed box stiffens the suspension, so the system's Q is always above the
    // driver's own. Printed as R sqrt(C/M) it came out below one over it instead.
    for (const auto& cabinet : Physics::cabinets)
    {
        if (cabinet.tuningHz > 0.0f)
            continue;

        for (const auto& speaker : Physics::speakers)
        {
            const auto alignment = Physics::alignmentFor (cabinet, speaker);

            INFO (cabinet.name << " with " << speaker.name << ": Qtc " << alignment.qtc
                               << ", fc " << alignment.boxResonanceHz << ", f3 " << alignment.f3Hz);

            REQUIRE (alignment.qtc > speaker.qts);
            REQUIRE (alignment.qtc < 3.0f);
            REQUIRE (alignment.boxResonanceHz > speaker.fs);

            // Above 0.707 the box peaks and its -3 dB point is below fc.
            if (alignment.qtc > 0.75f)
                REQUIRE (alignment.f3Hz < alignment.boxResonanceHz);
        }
    }
}

TEST_CASE ("Physics: a model change taken back before it lands does not land", "[physics]")
{
    // Cabinet A, then B, then A again inside the ten-millisecond fade: the fade turns
    // round. It used to finish, rebuild as B, and then fade a second time back to A.
    PhysicalCabinet engine;
    engine.prepare (rate);

    auto settings = dry (Physics::Preset::usTrad, 0);
    engine.setSettings (settings);

    std::vector<float> in (2048), left (2048), right (2048);

    for (size_t i = 0; i < in.size(); ++i)
        in[i] = 0.1f * (float) std::sin (0.05 * (double) i);

    engine.process (in.data(), left.data(), right.data(), 2048);

    settings.cabinet = 0;
    engine.setSettings (settings);
    engine.process (in.data(), left.data(), right.data(), 64);

    settings.cabinet = Physics::Preset::usTrad;
    engine.setSettings (settings);

    // Long enough for the round trip the bug made: out, rebuild, in, out, rebuild, in.
    engine.process (in.data(), left.data(), right.data(), 2048);

    // RMS over windows of a sine period or so: turned round sixty-four samples into a
    // 480-sample fade, no window comes anywhere near the silence a landed fade passes
    // through.
    const auto windowRms = [&] (size_t start)
    {
        auto energy = 0.0;

        for (size_t i = start; i < start + 128; ++i)
            energy += (double) left[i] * (double) left[i];

        return std::sqrt (energy / 128.0);
    };

    auto quietest = 1.0e9;
    auto loudest = 0.0;

    for (size_t start = 0; start + 128 <= 2048; start += 32)
    {
        quietest = juce::jmin (quietest, windowRms (start));
        loudest = juce::jmax (loudest, windowRms (start));
    }

    INFO ("quietest window " << quietest << ", loudest " << loudest);
    REQUIRE (quietest > 0.5 * loudest);
}

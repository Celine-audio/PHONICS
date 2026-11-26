#include <dsp/PhysicalCabinet.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <vector>

/*
    The drive is the speaker's: how hard the coil is pushed, with the level held. A quiet note comes
    out the same at any setting; a loud one comes out with what the speaker does to it -- the cone
    running out of travel and flex, the coil heating -- and a speaker rated for less does more of it.
*/

namespace
{
    constexpr double rate = 48000.0;

    PhysicalCabinet::Settings settingsFor (int cabinet, float driveDb)
    {
        PhysicalCabinet::Settings settings;
        const auto& spec = Physics::cabinets[(size_t) cabinet];

        settings.cabinet = cabinet;
        settings.roomMix = 0.0f;
        settings.driveDb = driveDb;
        settings.material = spec.material;
        settings.openBack = spec.backOff;

        if (Physics::sizeOf (*spec.driver) == Physics::size10)
            settings.speaker10 = Physics::modelIndexOf (*spec.driver);
        else
            settings.speaker = Physics::modelIndexOf (*spec.driver);

        const auto layout = Physics::layoutFor (cabinet);
        settings.mics[0].offsetXCm = layout.drivers[0].x * 100.0f;
        settings.mics[0].offsetYCm = layout.drivers[0].y * 100.0f;
        return settings;
    }

    /** A second of a sine through the model; the fundamental's amplitude and the 2nd to 5th
        harmonics' share of it, over the last half. */
    struct Tone
    {
        double fundamental = 0.0;
        double distortion = 0.0;
    };

    Tone toneThrough (const PhysicalCabinet::Settings& settings, float hz, float amplitude)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        constexpr int length = 48000;
        std::vector<float> in ((size_t) length), left ((size_t) length), right ((size_t) length);

        for (int i = 0; i < length; ++i)
            in[(size_t) i] = amplitude * std::sin (juce::MathConstants<float>::twoPi * hz * (float) i / (float) rate);

        engine.process (in.data(), left.data(), right.data(), length);

        const auto amplitudeAt = [&] (double f)
        {
            double re = 0.0, im = 0.0;

            for (int i = length / 2; i < length; ++i)
            {
                const auto phase = juce::MathConstants<double>::twoPi * f * (double) i / rate;
                re += left[(size_t) i] * std::cos (phase);
                im += left[(size_t) i] * std::sin (phase);
            }

            return std::sqrt (re * re + im * im) / (double) (length / 4);
        };

        Tone tone;
        tone.fundamental = amplitudeAt (hz);

        auto harmonics = 0.0;

        for (int k = 2; k <= 5; ++k)
            harmonics += std::pow (amplitudeAt ((double) hz * k), 2.0);

        tone.distortion = std::sqrt (harmonics) / juce::jmax (1.0e-12, tone.fundamental);
        return tone;
    }
}

TEST_CASE ("Speaker drive: a quiet note comes out at the same level at any drive", "[drive][level]")
{
    // -50 dBFS is a quiet note at any setting the control has: the speaker stays linear, and what
    // the drive puts in the coil the output takes back off.
    for (int cabinet : { Physics::Preset::usTrad, Physics::Preset::ukCombo, Physics::Preset::britDbs410 })
    {
        const auto reference = toneThrough (settingsFor (cabinet, 0.0f), 1000.0f, 0.003f).fundamental;

        for (float drive : { -18.0f, -6.0f, 12.0f, 24.0f, 30.0f })
        {
            INFO (Physics::cabinetNames[(size_t) cabinet] << " at " << drive << " dB");
            const auto level = toneThrough (settingsFor (cabinet, drive), 1000.0f, 0.003f).fundamental;
            CHECK_THAT (20.0 * std::log10 (level / reference), Catch::Matchers::WithinAbs (0.0, 0.2));
        }
    }
}

TEST_CASE ("Speaker drive: a loud note distorts more as the drive rises", "[drive]")
{
    // A -6 dBFS tone in the presence region: the cone's breakup is what is heard there, and the
    // breakup runs out of flex as the drive takes the speaker past its rating.
    auto last = 0.0;

    for (float drive : { 0.0f, 12.0f, 24.0f })
    {
        const auto tone = toneThrough (settingsFor (Physics::Preset::usTrad, drive), 1000.0f, 0.5f);
        INFO ("drive " << drive << " dB: " << 100.0 * tone.distortion << " %");
        CHECK (tone.distortion > last);
        last = tone.distortion;
    }

    CHECK (last > 0.03);
}

TEST_CASE ("Speaker drive: a coil driven hard heats and sags, and a small speaker more", "[drive][heat]")
{
    // Seconds of noise at a level a cranked amplifier puts into a cabinet: the coil warms, its
    // resistance rises and the output falls, over the few seconds a voice coil takes. At no drive
    // the same noise barely warms it. A 15 W Blue sags further than a 60 W Vintage 30.
    const auto sag = [] (int cabinet, float drive)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settingsFor (cabinet, drive));

        juce::Random random (3);
        auto noise = 0.0f;
        std::vector<float> in (48000), left (48000), right (48000);
        double first = 0.0, last = 0.0;

        for (int second = 0; second < 8; ++second)
        {
            for (auto& x : in)
            {
                noise += 0.1f * (random.nextFloat() * 2.0f - 1.0f - noise);
                x = 0.9f * noise;
            }

            engine.process (in.data(), left.data(), right.data(), 48000);

            auto energy = 0.0;

            for (auto y : left)
                energy += (double) y * y;

            if (second == 0)
                first = energy;

            if (second >= 6)
                last += energy * 0.5;
        }

        return 10.0 * std::log10 (last / first);
    };

    const auto vintageHot = sag (Physics::Preset::usTrad, 30.0f);
    const auto blueHot = sag (Physics::Preset::ukCombo, 30.0f);
    const auto blueCold = sag (Physics::Preset::ukCombo, 0.0f);

    INFO ("Vintage 30 at +30: " << vintageHot << " dB, Blue at +30: " << blueHot << " dB, Blue at 0: " << blueCold << " dB");
    CHECK (vintageHot < -0.5);
    CHECK (blueHot < vintageHot);
    CHECK (std::abs (blueCold) < 0.3);
}

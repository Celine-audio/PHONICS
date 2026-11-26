#include <PluginProcessor.h>

#include <dsp/PhysicalCabinet.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

/*
    The physical model, measured rather than listened to.

    These cases are here because a model that makes a noise is not the same thing as a
    model that makes the right noise, and the difference is invisible until somebody
    plays through it. Two kinds of check live
    here -- properties that must hold for any speaker at all (it is a band-pass, it
    compresses, moving the microphone changes it) and properties that separate the nine
    cabinets, nine capsules, six speakers and four materials from each other, because a
    menu whose entries all sound the same is a menu with one entry.

    **Measured with sines, not with an impulse.** A sine is what the thing being measured
    is a filter of, and it settles: an impulse through a high-passed mechanical system
    carries a DC transient for a tenth of a second, and a transform of that reads the
    transient rather than the speaker.
*/

namespace
{
    constexpr double rate = 48000.0;

    PhysicalCabinet::Settings settingsFor (int cabinetIndex, int micIndex)
    {
        PhysicalCabinet::Settings settings;
        settings.cabinet = cabinetIndex;
        settings.mics[0].model = micIndex;
        settings.mics[0].distanceCm = 7.0f;
        settings.roomMix = 0.0f;
        return settings;
    }

    /** The steady-state RMS of a sine through a freshly built model, in dB relative to
        what the same model does at a kilohertz. */
    float levelAt (const PhysicalCabinet::Settings& settings, float hz, float amplitude = 0.05f)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        constexpr int length = 24000;
        std::vector<float> in ((size_t) length, 0.0f);
        std::vector<float> left ((size_t) length, 0.0f);
        std::vector<float> right ((size_t) length, 0.0f);

        const auto phaseStep = 2.0 * juce::MathConstants<double>::pi * (double) hz / rate;

        for (int i = 0; i < length; ++i)
            in[(size_t) i] = amplitude * (float) std::sin (phaseStep * (double) i);

        engine.process (in.data(), left.data(), right.data(), length);

        auto energy = 0.0;

        for (int i = length / 2; i < length; ++i)
            energy += (double) left[(size_t) i] * (double) left[(size_t) i];

        return (float) std::sqrt (energy / (double) (length / 2));
    }

    std::vector<float> octavePoints()
    {
        return { 40.0f, 63.0f, 100.0f, 160.0f, 250.0f, 400.0f, 630.0f, 1000.0f,
                 1600.0f, 2500.0f, 4000.0f, 6300.0f, 8000.0f, 12000.0f };
    }

    std::vector<float> responseDb (const PhysicalCabinet::Settings& settings,
                                   const std::vector<float>& frequencies)
    {
        const auto reference = juce::jmax (1.0e-9f, levelAt (settings, 1000.0f));
        std::vector<float> result;

        for (auto hz : frequencies)
            result.push_back (20.0f * std::log10 (juce::jmax (1.0e-9f, levelAt (settings, hz)) / reference));

        return result;
    }

    juce::String describe (const std::vector<float>& values)
    {
        juce::String text;

        for (auto value : values)
            text += juce::String (value, 1) + " ";

        return text;
    }
}

//==============================================================================
TEST_CASE ("Physics: the response of every cabinet and microphone")
{
    const auto points = octavePoints();

    for (int cabinet = 0; cabinet < Physics::numCabinets; ++cabinet)
    {
        auto settings = settingsFor (cabinet, 0);
        settings.mics[0].offsetXCm = Physics::cabinets[(size_t) cabinet].positions[0].x * 100.0f;
        settings.mics[0].offsetYCm = Physics::cabinets[(size_t) cabinet].positions[0].y * 100.0f;

        const auto response = responseDb (settings, points);

        WARN (Physics::cabinets[(size_t) cabinet].name << ", Dynamic 1: " << describe (response));
    }

    for (int mic = 0; mic < Physics::numMics; ++mic)
    {
        const auto response = responseDb (settingsFor (Physics::Preset::usTrad, mic), points);

        WARN (Physics::mics[(size_t) mic].name << " 4x12: " << describe (response));
    }

    SUCCEED();
}

TEST_CASE ("Physics: the tables agree with themselves")
{
    // The same two numbers draw the cabinet and drive it -- where its cones are, and how
    // big the baffle is -- so a cone that does not fit inside its own baffle is both a
    // picture nobody could build and a capsule that drags off the edge of the panel.
    std::vector<int> outlines;

    for (int cabinet = 0; cabinet < Physics::numCabinets; ++cabinet)
    {
        const auto& spec = Physics::cabinets[(size_t) cabinet];
        INFO (spec.name);

        REQUIRE (spec.driver != nullptr);
        REQUIRE (spec.driverCount > 0);
        REQUIRE (spec.driverCount <= 8);
        // The label is the size, then the family the cabinet is called.
        REQUIRE (juce::String (Physics::cabinetNames[(size_t) cabinet]).endsWith (spec.name));

        const auto radius = spec.driver->diameterM * 0.5f;
        REQUIRE (radius < spec.baffleWidthM * 0.5f);
        REQUIRE (radius < spec.baffleHeightM * 0.5f);

        for (int d = 0; d < spec.driverCount; ++d)
        {
            const auto& position = spec.positions[d];

            REQUIRE (std::abs (position.x) + radius <= spec.baffleWidthM * 0.5f);
            REQUIRE (std::abs (position.y) + radius <= spec.baffleHeightM * 0.5f);

            // And no two cones occupy the same air.
            for (int other = d + 1; other < spec.driverCount; ++other)
                REQUIRE (std::hypot (position.x - spec.positions[other].x,
                                     position.y - spec.positions[other].y) >= radius * 2.0f);
        }

        REQUIRE (spec.boxVolumeLitres > 0.0f);
        REQUIRE (spec.depthM > spec.grilleDepthM);
        REQUIRE (spec.grilleDepthM > 0.0f);
    }

    std::vector<juce::String> names;

    for (int mic = 0; mic < Physics::numMics; ++mic)
    {
        const auto& spec = Physics::mics[(size_t) mic];
        INFO (spec.name);

        // A family name, a caption naming what it was drawn from, and an outline: the
        // plugin is shipped without badges, so the caption is the only thing carrying the
        // relationship, and a missing one is a menu entry nobody can place.
        REQUIRE (juce::String (spec.inspiredBy).isNotEmpty());
        REQUIRE (juce::String (spec.name) == juce::String (Physics::micNames[(size_t) mic]));
        REQUIRE (names.end() == std::find (names.begin(), names.end(), juce::String (spec.name)));
        names.push_back (spec.name);

        // Six capsules, six shapes: if two shared one, one of them would be drawn as
        // something it is not.
        const auto outline = (int) spec.outline;
        REQUIRE (outlines.end() == std::find (outlines.begin(), outlines.end(), outline));
        outlines.push_back (outline);

        REQUIRE (spec.polar >= 0.0f);
        REQUIRE (spec.polar <= 1.0f);
        REQUIRE (spec.capsuleRadiusM < spec.bodyRadiusM);
    }

    REQUIRE (outlines.size() == (size_t) Physics::numMics);
}

TEST_CASE ("Physics: every cabinet comes out at the same level")
{
    // The trims in physics/Cabinets.h are measured, not dialled in, and this is the measurement:
    // pink noise with the capsule seven centimetres off each cabinet's first cone has to
    // come back at the same RMS. It is what makes the cabinet menu a comparison of tone
    // rather than of loudness, and it is the reason a trim that stops being right is a
    // test failure rather than a sound somebody has to notice.
    const auto levelOf = [] (int cabinet)
    {
        const auto& spec = Physics::cabinets[(size_t) cabinet];

        // As it comes, which is how it is chosen on the page: its own speaker, board and back.
        auto settings = settingsFor (cabinet, 0);
        settings.speaker = Physics::sizeOf (*spec.driver) == Physics::size12 ? Physics::modelIndexOf (*spec.driver) : 0;
        settings.speaker10 = Physics::sizeOf (*spec.driver) == Physics::size10 ? Physics::modelIndexOf (*spec.driver) : 0;
        settings.material = spec.material;
        settings.openBack = spec.backOff;
        settings.mics[0].offsetXCm = spec.positions[0].x * 100.0f;
        settings.mics[0].offsetYCm = spec.positions[0].y * 100.0f;

        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        juce::Random random { 0x5eed + cabinet };
        std::vector<float> in ((size_t) 48000, 0.0f);
        std::vector<float> left ((size_t) 48000, 0.0f);
        std::vector<float> right ((size_t) 48000, 0.0f);

        auto pink = 0.0f;

        for (auto& sample : in)
        {
            pink += 0.02f * (random.nextFloat() * 2.0f - 1.0f - pink);
            sample = pink * 0.4f;
        }

        engine.process (in.data(), left.data(), right.data(), (int) in.size());

        auto energy = 0.0;

        for (size_t i = in.size() / 2; i < in.size(); ++i)
            energy += (double) left[i] * (double) left[i];

        return (float) std::sqrt (energy / (double) (in.size() / 2));
    };

    std::vector<float> levels;

    for (int cabinet = 0; cabinet < Physics::numCabinets; ++cabinet)
    {
        const auto level = levelOf (cabinet);

        INFO (Physics::cabinets[(size_t) cabinet].name << " at " << level);
        REQUIRE (level > 0.0f);

        levels.push_back (level);
    }

    // Against the 4x12, which is the reference the whole page is calibrated on, and to a
    // decibel: the trims are rounded to a tenth.
    const auto reference = levels[(size_t) Physics::Preset::usTrad];

    for (int cabinet = 0; cabinet < Physics::numCabinets; ++cabinet)
    {
        const auto offsetDb = 20.0f * std::log10 (levels[(size_t) cabinet] / reference);

        // Printed every run, so a trim can be re-measured from the output when the model
        // changes rather than found one failure at a time.
        WARN (Physics::cabinets[(size_t) cabinet].name << " is " << offsetDb << " dB from the 4x12");
        CHECK (std::abs (offsetDb) < 1.0f);
    }
}

TEST_CASE ("Physics: the model is finite, band-limited and audible")
{
    for (int cabinet = 0; cabinet < Physics::numCabinets; ++cabinet)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settingsFor (cabinet, 0));

        std::vector<float> in ((size_t) 2048, 0.0f);
        std::vector<float> left ((size_t) 2048, 0.0f);
        std::vector<float> right ((size_t) 2048, 0.0f);

        for (size_t i = 0; i < in.size(); ++i)
            in[i] = 0.25f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (double) i / rate);

        engine.process (in.data(), left.data(), right.data(), (int) in.size());

        auto peak = 0.0f;
        auto energy = 0.0;

        for (size_t i = 0; i < left.size(); ++i)
        {
            REQUIRE (std::isfinite (left[i]));
            REQUIRE (std::isfinite (right[i]));
            peak = juce::jmax (peak, std::abs (left[i]));
            energy += (double) left[i] * (double) left[i];
        }

        const auto rms = (float) std::sqrt (energy / (double) left.size());

        INFO (Physics::cabinets[(size_t) cabinet].name);
        REQUIRE (peak > 0.01f);
        REQUIRE (peak < 1.5f);
        REQUIRE (rms > 0.005f);
    }
}

TEST_CASE ("Physics: a bigger box and more cones change the low end")
{
    // The 4x12 is four cones in 130 litres, so each sees a tight 32; the 1x12 is one
    // cone in 50. That is a Qtc difference, not an EQ choice, and it should show up as
    // one cabinet being fuller at 100 Hz than the other.
    const auto small = levelAt (settingsFor (0, 0), 100.0f);
    const auto big = levelAt (settingsFor (Physics::Preset::usTrad, 0), 100.0f);
    const auto smallReference = levelAt (settingsFor (0, 0), 1000.0f);
    const auto bigReference = levelAt (settingsFor (Physics::Preset::usTrad, 0), 1000.0f);

    const auto smallDb = 20.0f * std::log10 (small / smallReference);
    const auto bigDb = 20.0f * std::log10 (big / bigReference);

    WARN ("1x12 at 100 Hz: " << smallDb << " dB, 4x12: " << bigDb << " dB");
    REQUIRE (std::abs (smallDb - bigDb) > 1.0f);
}

TEST_CASE ("Physics: moving the microphone changes what it hears")
{
    // On the first cone rather than between the pair: a capsule centred between two
    // cones is seventy degrees off axis to both of them, and what it hears is the pair's
    // beaming rather than the distance effect this case is about.
    // Four and twelve centimetres from the cone: both inside the near field, and both
    // far enough off it that the two cases are heard through the same geometry. The
    // distance control now reads from the cone rather than from the cloth, so these are
    // two and ten centimetres in front of the grille.
    //
    // Comparing three against thirty would be measuring something else: half a metre of
    // path difference across the baffle puts a comb through the middle of the band at
    // one kilohertz, and a tilt measured against that reads as "less proximity" at the
    // far setting rather than as less proximity.
    auto closeSettings = settingsFor (Physics::Preset::usTwin, 0);
    closeSettings.mics[0].distanceCm = 4.0f;
    closeSettings.mics[0].offsetXCm = -18.5f;

    auto farSettings = closeSettings;
    farSettings.mics[0].distanceCm = 12.0f;

    const auto points = octavePoints();
    const auto a = responseDb (closeSettings, points);
    const auto b = responseDb (farSettings, points);

    WARN ("4 cm:  " << describe (a));
    WARN ("12 cm: " << describe (b));

    // The proximity effect: up close a gradient capsule lifts the bottom octaves, and
    // the further off it is the less of the gradient survives -- each against its own
    // midrange, the mean of 400 Hz to 2.5 kHz, since a single tone there sits on whichever
    // notch the cones' paths make at that distance. A cone is a surface a quarter of a metre
    // across, and close to it the wave is nearly flat, so the lift is smaller than a point
    // source's: Fractal's close-miked Rectifier IRs move half a decibel between the grille and
    // ten centimetres off it. So the lift is asked for in its direction, and more than one.
    const auto mids = [] (const std::vector<float>& response)
    {
        return (response[5] + response[6] + response[7] + response[8] + response[9]) / 5.0f;
    };

    REQUIRE ((a[1] - mids (a)) - (b[1] - mids (b)) > 1.0f);

    // And the overall level is held, because the preamp follows the microphone: moving
    // it changes what is heard rather than how loud the take is. Measured as broadband
    // energy rather than at one frequency, because the comb between two cones moves with
    // the microphone and any single tone would be measuring that instead.
    const auto noiseLevel = [] (const PhysicalCabinet::Settings& settings)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        juce::Random random { 0x51ee7 };

        constexpr int length = 24000;
        std::vector<float> in ((size_t) length, 0.0f);
        std::vector<float> left ((size_t) length, 0.0f);
        std::vector<float> right ((size_t) length, 0.0f);

        for (auto& sample : in)
            sample = 0.1f * (random.nextFloat() * 2.0f - 1.0f);

        engine.process (in.data(), left.data(), right.data(), length);

        auto energy = 0.0;

        for (int i = length / 2; i < length; ++i)
            energy += (double) left[(size_t) i] * (double) left[(size_t) i];

        return (float) std::sqrt (energy / (double) (length / 2));
    };

    const auto closeLevel = noiseLevel (closeSettings);
    const auto farLevel = noiseLevel (farSettings);
    WARN ("level: 4 cm " << closeLevel << ", 12 cm " << farLevel);

    REQUIRE (std::abs (20.0f * std::log10 (closeLevel / farLevel)) < 2.5f);
}

TEST_CASE ("Physics: a loud input compresses rather than getting louder forever")
{
    PhysicalCabinet engine;
    engine.prepare (rate);
    engine.setSettings (settingsFor (Physics::Preset::usTrad, 0));

    const auto measure = [&engine] (float amplitude)
    {
        engine.reset();

        std::vector<float> in ((size_t) 24000, 0.0f);
        std::vector<float> left ((size_t) 24000, 0.0f);
        std::vector<float> right ((size_t) 24000, 0.0f);

        for (size_t i = 0; i < in.size(); ++i)
            in[i] = amplitude * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 110.0 * (double) i / rate);

        engine.process (in.data(), left.data(), right.data(), (int) in.size());

        auto peak = 0.0f;

        for (size_t i = in.size() / 2; i < in.size(); ++i)
            peak = juce::jmax (peak, std::abs (left[i]));

        return peak;
    };

    const auto quiet = measure (0.01f);
    const auto loud = measure (1.0f);

    WARN ("quiet peak " << quiet << ", loud peak " << loud
          << ", excursion " << engine.getExcursion());

    // A hundred times the input must not be a hundred times the output: the coil leaves
    // the gap and the suspension stiffens, which is the whole of what makes a speaker
    // sound like a speaker when it is driven hard.
    REQUIRE (loud < quiet * 100.0f * 0.98f);
    REQUIRE (loud > quiet * 100.0f * 0.5f);
}

TEST_CASE ("Physics: the room is audible and its tail decays")
{
    auto dry = settingsFor (Physics::Preset::usTrad, 0);
    dry.roomMix = 0.0f;

    auto roomy = dry;
    roomy.roomMix = 0.7f;
    roomy.roomSize = 0.5f;

    // Broadband, not a sine: a room's first reflections comb-filter the close microphone,
    // and a single tone can sit in one of the notches -- measured at 500 Hz it did, once
    // the floor and the wall behind the cabinet were in the image list at all.
    const auto noiseLevel = [] (const PhysicalCabinet::Settings& settings)
    {
        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        juce::Random random { 0x400f };
        std::vector<float> in ((size_t) 48000), left ((size_t) 48000), right ((size_t) 48000);
        auto pink = 0.0f;

        for (auto& sample : in)
        {
            pink += 0.02f * (random.nextFloat() * 2.0f - 1.0f - pink);
            sample = pink * 0.4f;
        }

        engine.process (in.data(), left.data(), right.data(), (int) in.size());

        auto energy = 0.0;

        for (size_t i = in.size() / 2; i < in.size(); ++i)
            energy += (double) left[i] * (double) left[i];

        return (float) std::sqrt (energy / (double) (in.size() / 2));
    };

    const auto dryLevel = noiseLevel (dry);
    const auto roomyLevel = noiseLevel (roomy);

    WARN ("room: dry " << dryLevel << " roomy " << roomyLevel
          << " (" << 20.0f * std::log10 (roomyLevel / dryLevel) << " dB)");

    PhysicalCabinet probe;
    probe.prepare (rate);
    probe.setSettings (roomy);
    WARN ("room taps " << probe.getReflectionCount() << " first gain "
          << probe.getFirstReflectionGain()
          << " rt " << probe.getRoomReverbSeconds());

    // A close microphone in a real room is not dry: the walls are a few decibels away,
    // not sixty. The exact amount is the mix control's business; that there is some is
    // not.
    REQUIRE (roomyLevel > dryLevel * 1.05f);

    // And the tail decays rather than ringing for ever.
    auto settings = roomy;
    PhysicalCabinet engine;
    engine.prepare (rate);
    engine.setSettings (settings);

    std::vector<float> in ((size_t) 48000, 0.0f);
    std::vector<float> left ((size_t) 48000, 0.0f);
    std::vector<float> right ((size_t) 48000, 0.0f);

    in[100] = 0.5f;
    engine.process (in.data(), left.data(), right.data(), (int) in.size());

    auto early = 0.0f;
    auto late = 0.0f;

    for (int i = 200; i < 4800; ++i)
        early = juce::jmax (early, std::abs (left[(size_t) i]));

    for (int i = 7200; i < 12000; ++i)
        late = juce::jmax (late, std::abs (left[(size_t) i]));

    WARN ("room impulse: early " << early << " 150 ms " << late);

    REQUIRE (early > 0.0f);
    REQUIRE (late < early);
}

TEST_CASE ("Physics: the box the speaker is bolted into")
{
    // The panels are two plates ringing at their own fundamental, and the speaker is one
    // of six. Neither is a profile of a recording: both come out of the numbers in
    // physics/, so what has to be true is that changing them changes the sound, and
    // that the direction of the change is the one the physics says.
    const auto frequencyOf = [] (int material, const Physics::CabinetSpec& cabinet)
    {
        return Physics::materials[(size_t) material].firstModeHz (cabinet.baffleWidthM,
                                                                 cabinet.baffleHeightM);
    };

    // Every material gives every cabinet a mode inside the band a guitar occupies, and
    // the four are ordered the way their stiffness against their mass orders them.
    for (int cabinet = 0; cabinet < Physics::numCabinets; ++cabinet)
    {
        const auto& spec = Physics::cabinets[(size_t) cabinet];
        INFO (spec.name);

        for (int material = 0; material < Physics::numMaterials; ++material)
        {
            const auto hz = frequencyOf (material, spec);
            INFO (Physics::materials[(size_t) material].name);
            REQUIRE (hz > 60.0f);
            REQUIRE (hz < 2000.0f);
        }

        // The four are four, and in the order their stiffness against their weight puts
        // them: MDF is heavy and floppy and rings low, spruce is light and stiff for its
        // weight and rings high, pine is the dead one.
        REQUIRE (frequencyOf (1, spec) < frequencyOf (0, spec));
        REQUIRE (frequencyOf (2, spec) > frequencyOf (0, spec));
        REQUIRE (frequencyOf (3, spec) > frequencyOf (1, spec));
    }
}

TEST_CASE ("Physics: the material is audible and the open back is not a switch")
{
    auto settings = settingsFor (Physics::Preset::usTrad, 0);

    const auto points = std::vector<float> { 100.0f, 160.0f, 250.0f, 400.0f, 630.0f, 1000.0f };

    settings.material = 0;
    const auto birch = responseDb (settings, points);

    settings.material = 1;
    const auto mdf = responseDb (settings, points);

    auto biggest = 0.0f;

    for (size_t i = 0; i < points.size(); ++i)
        biggest = juce::jmax (biggest, std::abs (birch[i] - mdf[i]));

    WARN ("panels: birch vs MDF at 250 Hz " << birch[2] << " vs " << mdf[2] << " dB");

    // A cabinet's material is a colour, not a filter setting: a couple of decibels in one
    // place. What it must not be is inaudible, or the control is a decoration.
    REQUIRE (biggest > 0.4f);
    REQUIRE (biggest < 8.0f);

    // An open back is two things at once -- the box stops loading the cone, and the rear
    // of the cone arrives at the capsule out of phase -- so what it must not be is a
    // single number either. The low end moves, and the middle moves differently.
    auto closed = settings;
    closed.material = 0;
    closed.openBack = false;

    auto open = closed;
    open.openBack = true;

    // Where it is worth hearing, which is not the 4x12: a combo is nearly all hole, and
    // that is the cabinet whose back people actually take off.
    auto combo = settingsFor (0, 0);
    combo.openBack = false;
    const auto closedCombo = combo;
    combo.openBack = true;

    // Below the speaker's resonance, where the box's air is what the cone is working against.
    const auto closedLow = levelAt (closedCombo, 60.0f);
    const auto openLow = levelAt (combo, 60.0f);
    const auto closedMid = levelAt (closedCombo, 500.0f);
    const auto openMid = levelAt (combo, 500.0f);

    WARN ("open combo: 60 Hz " << 20.0f * std::log10 (openLow / closedLow) << " dB, 500 Hz "
          << 20.0f * std::log10 (openMid / closedMid) << " dB");

    // The box stops loading the cone, and the chamber stops holding the pressure the walls ring
    // with, so the bottom goes thin -- that is the sound of an open back, and the number is a
    // decibel or so rather than a switch between two samples (-1.2 dB at 60 Hz, measured). A
    // close microphone hears the front of the cone; the rear of it is most of a metre away
    // round the box, so what comes back is a fraction of a decibel of dipole -- enough to make
    // the bottom and the lower middle move differently, and not enough to be a second sound.
    // Both halves of that are asserted: it must thin, and it must not move like a switch.
    REQUIRE (20.0f * std::log10 (openLow / closedLow) < -0.3f);
    REQUIRE (20.0f * std::log10 (openLow / closedLow) > -3.0f);
    REQUIRE (std::abs (20.0f * std::log10 (openLow / closedLow)
                       - 20.0f * std::log10 (openMid / closedMid)) > 0.1f);

    // And the rear of the cone arrives round the box, late and inverted, so what is left
    // of the front is a different sum: the impulse response is not the closed one.
    {
        auto makeImpulse = [] (const PhysicalCabinet::Settings& impulseSettings, std::vector<float>& out)
        {
            PhysicalCabinet engine;
            engine.prepare (rate);
            engine.setSettings (impulseSettings);

            std::vector<float> in ((size_t) 4096, 0.0f);
            out.assign ((size_t) 4096, 0.0f);
            std::vector<float> right ((size_t) 4096, 0.0f);
            in[16] = 0.4f;

            engine.process (in.data(), out.data(), right.data(), 4096);
        };

        std::vector<float> closedImpulse, openImpulse;
        makeImpulse (closedCombo, closedImpulse);
        makeImpulse (combo, openImpulse);

        auto difference = 0.0f;

        for (size_t i = 0; i < closedImpulse.size(); ++i)
            difference = juce::jmax (difference, std::abs (openImpulse[i] - closedImpulse[i]));

        REQUIRE (difference > 1.0e-4f);
    }
}

TEST_CASE ("Physics: six speakers are six speakers")
{
    auto settings = settingsFor (Physics::Preset::usTrad, 0);

    std::vector<float> levels;

    for (int speaker = 0; speaker < Physics::numSpeakers; ++speaker)
    {
        settings.speaker = speaker;

        const auto low = levelAt (settings, 70.0f);
        const auto high = levelAt (settings, 2500.0f);

        INFO (Physics::speakers[(size_t) speaker].name);
        WARN ("speaker " << Physics::speakers[(size_t) speaker].name << ": 70 Hz " << low
              << " 2.5 kHz " << high);

        REQUIRE (low > 0.0f);
        levels.push_back (low);
    }

    // Six voices, not six names for one: the light American cone and the heavy stage one
    // cannot come out at the same level at their own resonance.
    auto smallest = levels[0];
    auto largest = levels[0];

    for (const auto level : levels)
    {
        smallest = juce::jmin (smallest, level);
        largest = juce::jmax (largest, level);
    }

    REQUIRE (largest > smallest * 1.1f);

    // And a menu that changes the speaker must not be a menu that changes the level: the
    // cabinet's own trim is what keeps the comparison a comparison.
    REQUIRE (largest < smallest * 2.5f);
}

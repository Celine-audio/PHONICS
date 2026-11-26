#include <dsp/Enclosure.h>
#include <dsp/Motor.h>
#include <plugin/IrExport.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <vector>

/*
    The air inside the cabinet (`Enclosure`): its standing waves are the box's own, a closed box's
    in half-waves and an open one's in quarter-waves; the ports, as tubes, tune the box where the
    builder says; and a close-miked cabinet comes out with the fine run of peaks and dips a real
    one's IR has, not a smooth curve.
*/

namespace
{
    constexpr double rate = 48000.0;

    std::array<const Physics::DriverSpec*, Physics::numSizes> driversOf (int cabinet)
    {
        std::array<const Physics::DriverSpec*, Physics::numSizes> present {};
        const auto* driver = Physics::cabinets[(size_t) cabinet].driver;
        present[(size_t) Physics::sizeOf (*driver)] = driver;
        return present;
    }

    Enclosure built (int cabinet, bool backOff)
    {
        const auto& spec = Physics::cabinets[(size_t) cabinet];
        Enclosure box;
        box.prepare (rate);
        box.build (Physics::layoutFor (cabinet), Physics::materials[(size_t) spec.material], driversOf (cabinet),
                   backOff, rate);
        return box;
    }

    /** The inside depth: the outside less a board front and back. */
    float insideDepth (int cabinet)
    {
        const auto& spec = Physics::cabinets[(size_t) cabinet];
        return Physics::layoutFor (cabinet).depthM - 2.0f * Physics::materials[(size_t) spec.material].thicknessM;
    }

    bool hasModeNear (const Enclosure& box, float hz, float tolerance)
    {
        for (int i = 0; i < box.numModes(); ++i)
            if (std::abs (box.modeHz (i) / hz - 1.0f) < tolerance)
                return true;

        return false;
    }
}

TEST_CASE ("Enclosure: a closed box rings in half-waves of its inside", "[enclosure]")
{
    // The 4x12's first mode along its depth is half a wavelength of the depth inside it.
    const auto box = built (Physics::Preset::usTrad, false);
    const auto depthMode = Physics::speedOfSound / (2.0f * insideDepth (Physics::Preset::usTrad));

    INFO ("depth half-wave " << depthMode << " Hz");
    REQUIRE (box.numModes() > 4);
    CHECK (hasModeNear (box, depthMode, 0.01f));
}

TEST_CASE ("Enclosure: an open back's hole resonates against the box's spring", "[enclosure]")
{
    // The hole's air is a mass against the box's air, a Helmholtz resonance: driven by a cone, the
    // box holds the most pressure there, and little below it, where the hole lets the air out as
    // fast as the cone puts it in. It lands where the hole's geometry and the volume put it.
    for (int cabinet : { Physics::Preset::ukCombo, Physics::Preset::lemon })
    {
        const auto& spec = Physics::cabinets[(size_t) cabinet];
        const auto layout = Physics::layoutFor (cabinet);
        const auto size = Physics::sizeOf (*spec.driver);
        const auto hole = Physics::openBackHole (layout.widthM, layout.heightM, layout.openBack,
                                                 Physics::materials[(size_t) spec.material].thicknessM);
        const auto mass = Physics::airDensity * (hole.innerLengthM + hole.outerLengthM) / hole.areaM2;
        const auto spring = layout.boxLitres * 0.001f / (Physics::airDensity * Physics::speedOfSound * Physics::speedOfSound);
        const auto expected = 1.0f / (juce::MathConstants<float>::twoPi * std::sqrt (mass * spring));

        const auto pressureAt = [&] (float hz)
        {
            auto box = built (cabinet, true);
            std::array<float, Physics::numSizes> flow {};
            auto energy = 0.0;
            constexpr int length = 9600;

            for (int i = 0; i < length; ++i)
            {
                flow[(size_t) size] = 1.0e-4f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / rate);
                box.step (flow);

                if (i >= length / 2)
                    energy += (double) box.pressureOn (size) * box.pressureOn (size);
            }

            return energy;
        };

        auto peakHz = 0.0f;
        auto most = 0.0;

        for (auto hz = 60.0f; hz < 500.0f; hz *= std::pow (2.0f, 1.0f / 24.0f))
            if (const auto e = pressureAt (hz); e > most)
            {
                most = e;
                peakHz = hz;
            }

        INFO (Physics::cabinetNames[(size_t) cabinet] << ": the hole's resonance " << expected << " Hz from its geometry, the box's pressure peaks at " << peakHz);
        CHECK (std::abs (peakHz / expected - 1.0f) < 0.15f);
        CHECK (pressureAt (0.4f * expected) < 0.2 * most);
    }
}

TEST_CASE ("Enclosure: a ported box tunes where the builder says", "[enclosure][ports]")
{
    // The cone barely moves at a vented box's tuning, the port's air doing the work: so the cone's
    // own output has its null there. The ports are tubes here, not the lumped mass the tuning is
    // worked out with, and each is held to land within six percent of it.
    for (int cabinet : { Physics::Preset::britDbs115, Physics::Preset::mb115, Physics::Preset::britDbs410, Physics::Preset::usSv410 })
    {
        const auto& spec = Physics::cabinets[(size_t) cabinet];
        const auto layout = Physics::layoutFor (cabinet);
        const auto size = Physics::sizeOf (*spec.driver);
        REQUIRE (layout.tuningHz > 0.0f);

        auto nullHz = 0.0f;
        auto quietest = 1.0e30;

        for (auto hz = 0.8f * layout.tuningHz; hz < 1.2f * layout.tuningHz; hz *= std::pow (2.0f, 1.0f / 96.0f))
        {
            Motor motor;
            motor.prepare (4096);
            motor.build (*spec.driver, layout.count, rate);
            auto box = built (cabinet, false);

            std::array<float, Physics::numSizes> flow {};
            auto energy = 0.0;
            auto peak = 0.0f;
            constexpr int length = 24000;

            for (int i = 0; i < length; ++i)
            {
                motor.step (0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * (double) i / rate),
                            box.pressureOn (size), peak);
                flow[(size_t) size] = motor.volumeVelocity();
                box.step (flow);

                if (i >= length / 2)
                    energy += (double) motor.radiatedPressure() * motor.radiatedPressure();
            }

            if (energy < quietest)
            {
                quietest = energy;
                nullHz = hz;
            }
        }

        INFO (Physics::cabinetNames[(size_t) cabinet] << ": tuned to " << layout.tuningHz << " Hz, the cone's null at " << nullHz);
        CHECK (std::abs (nullHz / layout.tuningHz - 1.0f) < 0.06f);
    }
}

TEST_CASE ("Enclosure: a close-miked cabinet is not a smooth curve", "[enclosure][realism]")
{
    // A real cab IR, close-miked, has a fine run of peaks and dips over its broad shape: the box's
    // standing waves, the cone's breakup, the echo between the microphone and the cone, the baffle's
    // edges. Measured as the response at 1/24 octave against its own third-octave average, RMS, over
    // 150 Hz to 6 kHz, an SM57 a couple of centimetres off the cap, at the grille: Fractal's DynaCab
    // IRs of a Rectifier 4x12 measure 1.6 dB there; this model measured 0.4 before the cabinet's
    // inside was modelled and 0.7 to 0.9 after, and is held over 0.65.
    PhysicalCabinet::Settings settings;
    settings.cabinet = Physics::Preset::usTrad;
    settings.roomMix = 0.0f;
    const auto layout = Physics::layoutFor (Physics::Preset::usTrad);
    settings.mics[0].offsetXCm = layout.drivers[0].x * 100.0f + 2.5f;
    settings.mics[0].offsetYCm = layout.drivers[0].y * 100.0f;
    settings.mics[0].distanceCm = layout.grilleDepthM * 100.0f + 1.0f;

    const auto ir = IrExport::render (settings, {});

    constexpr int order = 16, size = 1 << order;
    std::vector<float> data ((size_t) (2 * size), 0.0f);

    for (int i = 0; i < juce::jmin (2048, ir.getNumSamples()); ++i)
        data[(size_t) i] = ir.getSample (0, i);

    juce::dsp::FFT fft (order);
    fft.performFrequencyOnlyForwardTransform (data.data());

    const auto band = [&] (float centre, float octaves)
    {
        const auto lo = centre * std::pow (2.0f, -0.5f * octaves), hi = centre * std::pow (2.0f, 0.5f * octaves);
        auto sum = 0.0;
        auto count = 0;

        for (int k = (int) (lo / IrExport::rate * size); k <= (int) (hi / IrExport::rate * size); ++k)
        {
            sum += (double) data[(size_t) k] * data[(size_t) k];
            ++count;
        }

        return 10.0 * std::log10 (sum / juce::jmax (1, count) + 1.0e-30);
    };

    auto squares = 0.0;
    auto points = 0;

    for (auto centre = 150.0f; centre < 6000.0f; centre *= std::pow (2.0f, 1.0f / 48.0f))
    {
        const auto difference = band (centre, 1.0f / 24.0f) - band (centre, 1.0f / 3.0f);
        squares += difference * difference;
        ++points;
    }

    const auto roughness = std::sqrt (squares / points);
    INFO ("roughness " << roughness << " dB");
    CHECK (roughness > 0.65);
}

TEST_CASE ("Enclosure: a port pushed hard compresses at its tuning", "[enclosure][ports]")
{
    // At the tuning the port's air is at its fastest, and fast air leaves the mouth as a jet whose
    // energy is lost: the port gives less, for what goes into the box, the harder it is pushed.
    // Below the jet's speeds it is linear, as it was.
    const auto cabinet = Physics::Preset::mb115;
    const auto layout = Physics::layoutFor (cabinet);
    const auto size = Physics::sizeOf (*Physics::cabinets[(size_t) cabinet].driver);

    const auto portGain = [&] (float amplitude)
    {
        auto box = built (cabinet, false);
        std::array<float, Physics::numSizes> flow {};
        auto out = 0.0;
        constexpr int length = 48000;

        for (int i = 0; i < length; ++i)
        {
            flow[(size_t) size] = amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * layout.tuningHz * (double) i / rate);
            box.step (flow);

            if (i >= length / 2)
                out += (double) box.portRadiation (0) * box.portRadiation (0);
        }

        return 10.0 * std::log10 (out / ((double) amplitude * amplitude));
    };

    const auto quiet = portGain (1.0e-5f);
    const auto moderate = portGain (1.0e-4f);
    const auto loud = portGain (2.0e-2f);

    INFO ("port gain at the tuning: quiet " << quiet << " dB, moderate " << moderate << " dB, loud " << loud << " dB");
    CHECK (std::abs (moderate - quiet) < 0.2);
    CHECK (quiet - loud > 2.0);
}

TEST_CASE ("Enclosure: a port's own pipe resonance rings with a real port's Q", "[enclosure][ports]")
{
    // Above the tuning a port is a pipe with its own half-wave resonances, through which a ported
    // box leaks midrange. With only the outer mouth letting its top out the tube rang them with a Q
    // of 24; the inner mouth lets its top into the box as well, and a real port's are a Q of ten
    // or so.
    // The presets' ports are short, their half-waves up where the mouths let most of it out; a long
    // one -- 30 cm of 10 cm tube, the kind a deep bass cabinet has -- rings in the midrange.
    const auto cabinet = Physics::Preset::mb115;
    const auto& spec = Physics::cabinets[(size_t) cabinet];
    const auto size = Physics::sizeOf (*spec.driver);
    auto layout = Physics::layoutFor (cabinet);
    layout.ports[0].lengthM = 0.30f;
    layout.tuningHz = Physics::portTuningHz (layout.ports, layout.portCount, layout.boxLitres);

    Enclosure box;
    box.prepare (rate);
    box.build (layout, Physics::materials[(size_t) spec.material], driversOf (cabinet), false, rate);

    constexpr int order = 15, length = 1 << order;
    std::vector<float> data ((size_t) (2 * length), 0.0f);
    std::array<float, Physics::numSizes> flow {};

    for (int i = 0; i < length; ++i)
    {
        flow[(size_t) size] = i == 0 ? 1.0e-3f : 0.0f;
        box.step (flow);
        data[(size_t) i] = box.portRadiation (0);
    }

    juce::dsp::FFT fft (order);
    fft.performFrequencyOnlyForwardTransform (data.data());

    const auto binHz = (float) rate / (float) length;
    const auto& port = layout.ports[0];
    const auto halfWave = Physics::speedOfSound / (2.0f * Physics::portEffectiveLength (port));

    // The peak near the half-wave, and where it falls 3 dB either side. The box's own modes ring
    // through the port too, at their Q of thirty, and are kept out by looking only near the pipe's.
    auto peakBin = (int) (0.9f * halfWave / binHz);

    for (int k = peakBin; k < (int) (1.1f * halfWave / binHz); ++k)
        if (data[(size_t) k] > data[(size_t) peakBin])
            peakBin = k;

    const auto threshold = data[(size_t) peakBin] / std::sqrt (2.0f);
    auto lo = peakBin, hi = peakBin;

    while (lo > 1 && data[(size_t) lo] > threshold)
        --lo;

    while (hi < length / 2 && data[(size_t) hi] > threshold)
        ++hi;

    const auto q = (float) peakBin / (float) juce::jmax (1, hi - lo);

    INFO ("half-wave near " << halfWave << " Hz, peak at " << (float) peakBin * binHz << " Hz, Q " << q);
    CHECK (q < 16.0f);
    CHECK (q > 3.0f);
}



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
                   *spec.driver, backOff, rate);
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

TEST_CASE ("Enclosure: an open back makes the depth a quarter-wave", "[enclosure]")
{
    // With the back off, the box is a tube closed at the baffle and open at the back: its depth
    // rings at a quarter of a wavelength, not half.
    const auto box = built (Physics::Preset::ukCombo, true);
    const auto quarter = Physics::speedOfSound / (4.0f * insideDepth (Physics::Preset::ukCombo));

    INFO ("depth quarter-wave " << quarter << " Hz");
    CHECK (hasModeNear (box, quarter, 0.01f));
    CHECK_FALSE (hasModeNear (box, 2.0f * quarter, 0.01f));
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

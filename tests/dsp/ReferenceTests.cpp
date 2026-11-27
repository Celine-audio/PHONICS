#include <dsp/PhysicalCabinet.h>
#include <plugin/IrExport.h>
#include <physics/Cabinets.h>

#include <catch2/catch_test_macros.hpp>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

namespace
{
    constexpr int order = 14, size = 1 << order;

    std::vector<double> spectrum (const float* h, int length, double sampleRate)
    {
        std::vector<float> buf (2 * size, 0.0f);
        int peak = 0;
        for (int i = 0; i < length; ++i) if (std::abs (h[i]) > std::abs (h[peak])) peak = i;
        const auto start = juce::jmax (0, peak - (int) (0.0005 * sampleRate));
        const auto gate = (int) (0.004 * sampleRate);
        for (int i = 0; i < juce::jmin (gate, length - start); ++i)
        {
            const auto fade = i < 2 * gate / 3 ? 1.0 : 0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * (i - 2 * gate / 3) / (gate / 3.0));
            buf[(size_t) i] = (float) (h[start + i] * fade);
        }
        juce::dsp::FFT (order).performFrequencyOnlyForwardTransform (buf.data());
        std::vector<double> fine;
        for (double f = 700; f < 8000; f *= std::pow (2.0, 1.0 / 12))
        {
            double e = 0; int c = 0;
            for (int k = (int) (f / sampleRate * size); k <= (int) (f * std::pow (2.0, 1.0 / 12) / sampleRate * size); ++k) { e += buf[(size_t) k] * buf[(size_t) k]; ++c; }
            fine.push_back (10 * std::log10 (e / juce::jmax (1, c) + 1e-30));
        }
        double mean = 0; for (auto v : fine) mean += v; mean /= (double) fine.size();
        for (auto& v : fine) v -= mean;
        return fine;
    }

    /** The ripple about a half-octave trend, a twelfth of an octave at a time, over the bands from
        `from` to `to` (700 Hz is band 0, 2 kHz band 18). */
    double rippleOf (const std::vector<double>& s, size_t from = 3, size_t to = 1000)
    {
        double r = 0; int c = 0;
        for (size_t k = juce::jmax ((size_t) 3, from); k + 3 < s.size() && k < to; ++k) { double m = 0; for (size_t j = k - 3; j <= k + 3; ++j) m += s[j]; m /= 7; r += (s[k] - m) * (s[k] - m); ++c; }
        return std::sqrt (r / c);
    }

    double stepOf (const std::vector<double>& a, const std::vector<double>& b)
    {
        double d = 0; for (size_t k = 0; k < a.size(); ++k) d += (a[k] - b[k]) * (a[k] - b[k]);
        return std::sqrt (d / (double) a.size());
    }

    double topOf (const std::vector<double>& s)
    {
        // 3 to 6 kHz against 0.7 to 2 kHz
        double hi = 0, lo = 0; int nh = 0, nl = 0; double f = 700;
        for (auto v : s) { if (f < 2000) { lo += v; ++nl; } else if (f > 3000 && f < 6000) { hi += v; ++nh; } f *= std::pow (2.0, 1.0 / 12); }
        return hi / nh - lo / nl;
    }

    void report (const char* name, const std::vector<std::vector<double>>& set, double& rippleMean, double& stepMean)
    {
        juce::String steps, ripples, tops; rippleMean = stepMean = 0;
        double low = 0, high = 0;
        for (const auto& x : set) { low += rippleOf (x, 3, 18) / 6; high += rippleOf (x, 18) / 6; }
        for (const auto& x : set) tops << juce::String (topOf (x), 0) << " ";
        for (size_t p = 0; p < set.size(); ++p)
        {
            if (p > 0) { const auto s = stepOf (set[p], set[p - 1]); stepMean += s / 5; steps << juce::String (s, 1) << " "; }
            const auto r = rippleOf (set[p]); rippleMean += r / 6; ripples << juce::String (r, 1) << " ";
        }
        WARN (name << ": steps " << steps << "(mean " << juce::String (stepMean, 2) << ") | ripple " << ripples << "(mean " << juce::String (rippleMean, 2) << ", under 2 kHz " << juce::String (low, 2)
                   << ", over " << juce::String (high, 2) << ") | top " << tops);
    }
}

/*  The model against real cabinets, close up: Fractal's DynaCab captures of a Rectifier 4x12 and a
    Class A 2x12 and an SVT 8x10 (SM57, at the grille and 13 cm off it, cap to cone edge in six steps), compared by
    how rough each is a twelfth of an octave at a time from 700 Hz to 8 kHz, how far each position
    is from the next, and how much top each has against its middle. The captures are not part of
    this repository -- they sit beside it, in "FRACTAL AXE FX III", and are never read by the
    model -- so the test is hidden and skips without them: run it with
    `./cmake-build-debug/Tests "[.reference]"` after changing the cone. */
TEST_CASE ("Reference: as rough as a real cabinet close up", "[.reference]")
{
    juce::AudioFormatManager formats; formats.registerBasicFormats();
    const auto fractal = juce::File::getCurrentWorkingDirectory().getSiblingFile ("FRACTAL AXE FX III");

    if (! fractal.isDirectory())
        SKIP ("the captures are not beside the project");

    auto totalTopError = 0.0;
    struct Case { const char* folder; int preset; };
    for (const auto& [folder, preset] : { Case { "4x12_RECTO_STRAIGHT", Physics::Preset::usTrad }, Case { "2x12_CLASS-A 30W", Physics::Preset::ukCombo },
                                         Case { "8x10_SV_BASS", Physics::Preset::usSv810 } })
        for (const auto d : { 1, 3 })
        {
            std::vector<std::vector<double>> real, model;
            for (int p = 1; p <= 6; ++p)
            {
                const auto file = fractal.getChildFile (folder).getChildFile ("Dynamic 1")
                                      .getChildFile (juce::String (folder) + " Dynamic 1 D" + juce::String (d) + " P" + juce::String (p) + ".wav");
                std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
                REQUIRE (reader != nullptr);
                juce::AudioBuffer<float> b (1, (int) reader->lengthInSamples);
                reader->read (&b, 0, b.getNumSamples(), 0, true, false);
                real.push_back (spectrum (b.getReadPointer (0), b.getNumSamples(), reader->sampleRate));

                PhysicalCabinet::Settings s;
                s.cabinet = preset;
                const auto& spec = Physics::cabinets[(size_t) preset];
                s.material = spec.material;
                s.openBack = spec.backOff;
                s.speaker = Physics::modelIndexOf (*spec.driver);
                s.speaker10 = Physics::modelIndexOf (*spec.driver);
                s.roomMix = 0.0f;
                const auto layout = Physics::layoutFor (preset);
                s.mics[0].model = 0;
                s.mics[0].distanceCm = 3.0f + (float) (d - 1) * 4.8f;
                s.mics[0].offsetXCm = layout.drivers[0].x * 100.0f - (float) (p - 1) * 2.4f;
                s.mics[0].offsetYCm = layout.drivers[0].y * 100.0f;
                const auto ir = IrExport::render (s, {});
                model.push_back (spectrum (ir.getReadPointer (0), ir.getNumSamples(), IrExport::rate));
            }
            double rr, rs, mr, ms;
            const auto label = juce::String (folder) + " D" + juce::String (d);
            report (("Fractal " + label).toRawUTF8(), real, rr, rs);
            report (("Model   " + label).toRawUTF8(), model, mr, ms);

            // How far the model's top against its middle is from the real one's, position by position.
            double topError = 0.0;
            for (size_t p = 0; p < real.size(); ++p)
                topError += std::pow (topOf (model[p]) - topOf (real[p]), 2.0) / (double) real.size();
            topError = std::sqrt (topError);
            totalTopError += topError / 6.0;
            WARN ("  top off by " << juce::String (topError, 2) << " dB RMS");

            // As rough as the real one, within about a quarter of what each has.
            CHECK (std::abs (mr - rr) < 0.6);
        }
    WARN ("top off by " << juce::String (totalTopError, 2) << " dB RMS on average over the six");
}

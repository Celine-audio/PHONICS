#include "IrView.h"

#include "Lean.h"
#include "FrequencyPlot.h"
#include "plugin/IrExport.h"

#include <juce_dsp/juce_dsp.h>

#include <cmath>

using namespace Ui;

namespace
{
    /** The FFT the response is taken with: 2^15 samples, the quarter-second IR zero-padded, so a
        bin is under a hertz and a half wide and the bottom octave is drawn from real bins. */
    constexpr int fftOrder = 15;
    constexpr int fftSize = 1 << fftOrder;

    /** How many points the response is drawn through, and how wide a band each one averages: a
        twelfth of an octave, the usual smoothing for a cabinet's curve -- enough to take the comb of
        single bins away and keep the dips and peaks a speaker has. */
    constexpr int responsePoints = 320;
    constexpr float smoothingOctaves = 1.0f / 12.0f;
}

//==============================================================================
IrView::IrView()
    : juce::Thread ("PHONICS IR preview")
{
    setTitle ("Frequency response");
    setInterceptsMouseClicks (false, false);
    startThread (juce::Thread::Priority::low);
    setSize (1000, designHeight);
}

IrView::~IrView()
{
    signalThreadShouldExit();
    wake.signal();
    stopThread (10000);
}

//==============================================================================
CabinetSettings IrView::cabOnly (CabinetSettings settings)
{
    const CabinetSettings defaults;

    settings.roomMix = 0.0f;
    settings.roomSize = defaults.roomSize;
    settings.roomDamping = defaults.roomDamping;
    settings.cabX = defaults.cabX;
    settings.cabY = defaults.cabY;
    settings.cabAngleDegrees = defaults.cabAngleDegrees;
    settings.roomMicMode = defaults.roomMicMode;
    settings.roomMicPattern = defaults.roomMicPattern;
    settings.roomMics = defaults.roomMics;

    for (auto& mic : settings.mics)
        mic.pan = 0.0f;

    return settings;
}

void IrView::setState (const CabinetSettings& next)
{
    const auto key = cabOnly (next);

    if (! requested.has_value() || *requested != key)
    {
        requested = key;
        ++requestedGeneration;

        {
            const juce::ScopedLock sl (lock);
            pending = key;
            pendingGeneration = requestedGeneration;
        }

        wake.signal();
    }

    if (takeFinished())
        repaint();
}

bool IrView::takeFinished()
{
    std::optional<Result> result;

    {
        const juce::ScopedLock sl (lock);
        result.swap (finished);
    }

    if (! result.has_value())
        return false;

    shown = std::move (*result);
    return true;
}

bool IrView::waitForRender (int timeoutMs)
{
    const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;

    while (shown.generation != requestedGeneration)
    {
        if (takeFinished())
            repaint();

        if (shown.generation == requestedGeneration)
            break;

        if (juce::Time::getMillisecondCounter() > until)
            return false;

        juce::Thread::sleep (2);
    }

    return true;
}

//==============================================================================
void IrView::run()
{
    while (! threadShouldExit())
    {
        std::optional<CabinetSettings> job;
        int generation = 0;

        {
            const juce::ScopedLock sl (lock);
            job.swap (pending);
            generation = pendingGeneration;
        }

        if (! job.has_value())
        {
            wake.wait (-1);
            continue;
        }

        auto result = render (*job, generation);

        const juce::ScopedLock sl (lock);
        finished = std::move (result);
    }
}

const std::vector<float>& IrView::responseFrequencies()
{
    static const auto frequencies = []
    {
        std::vector<float> f ((size_t) responsePoints);

        for (int i = 0; i < responsePoints; ++i)
            f[(size_t) i] = FrequencyPlot::lowestHz * std::pow (FrequencyPlot::highestHz / FrequencyPlot::lowestHz,
                                                                (float) i / (float) (responsePoints - 1));

        return f;
    }();

    return frequencies;
}

IrView::Result IrView::render (const CabinetSettings& settings, int generation)
{
    Result result;
    result.generation = generation;
    result.responseDb = responseOf (IrExport::render (settings, IrExport::Options { IrExport::Options::Kind::cabMono }));
    result.silent = result.responseDb.empty();
    return result;
}

std::vector<float> IrView::responseOf (const juce::AudioBuffer<float>& ir)
{
    const auto length = ir.getNumSamples();
    const auto peak = length > 0 ? ir.getMagnitude (0, 0, length) : 0.0f;

    if (peak <= 0.0f)
        return {};

    // The power in each bin, then averaged over a twelfth of an octave round each point the curve is
    // drawn through, by a running sum so every band costs two reads.
    std::vector<float> fft ((size_t) (2 * fftSize), 0.0f);
    std::copy (ir.getReadPointer (0), ir.getReadPointer (0) + juce::jmin (length, fftSize), fft.begin());

    juce::dsp::FFT transform (fftOrder);
    transform.performFrequencyOnlyForwardTransform (fft.data(), true);

    constexpr int bins = fftSize / 2 + 1;
    std::vector<double> sum ((size_t) bins + 1, 0.0);

    for (int k = 0; k < bins; ++k)
        sum[(size_t) k + 1] = sum[(size_t) k] + (double) fft[(size_t) k] * (double) fft[(size_t) k];

    const auto binHz = IrExport::rate / (double) fftSize;
    const auto halfBand = std::pow (2.0, 0.5 * (double) smoothingOctaves);
    const auto& frequencies = responseFrequencies();

    std::vector<float> response (frequencies.size());
    auto loudest = -1000.0f;

    for (size_t i = 0; i < frequencies.size(); ++i)
    {
        const auto f = (double) frequencies[i];
        const auto lo = juce::jlimit (0, bins - 1, (int) std::floor (f / halfBand / binHz));
        const auto hi = juce::jlimit (lo + 1, bins, (int) std::ceil (f * halfBand / binHz) + 1);
        const auto power = (sum[(size_t) hi] - sum[(size_t) lo]) / (double) (hi - lo);

        response[i] = 10.0f * (float) std::log10 (juce::jmax (power, 1.0e-20));
        loudest = juce::jmax (loudest, response[i]);
    }

    for (auto& db : response)
        db -= loudest;

    return response;
}

//==============================================================================
void IrView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto heading = bounds.withHeight ((float) Space::sectionHeader);

    Sheet::drawHeading (g, heading, "FREQUENCY RESPONSE");
    textOnCaps (g, "CLOSE MICS ONLY", heading.withTrimmedBottom (1.0f), spaced (medium (8.0f), 1.2f), Theme::phDim(),
                juce::Justification::centredRight);

    paintResponse (g, bounds.withTrimmedTop ((float) (Space::sectionHeader + Space::gutter)));
}

void IrView::paintResponse (juce::Graphics& g, juce::Rectangle<float> area) const
{
    FrequencyPlot::drawGround (g, area);
    const auto plot = FrequencyPlot::plotIn (area);

    // The top is the curve's peak with a little air over it; the floor is `floorDb` under the peak.
    constexpr float topDb = 6.0f;
    const auto toY = [plot] (float db) { return plot.getY() + plot.getHeight() * (topDb - db) / (topDb - floorDb); };

    for (int db = 0; db >= (int) floorDb; db -= 12)
        FrequencyPlot::drawLevel (g, plot, toY ((float) db), db == 0 ? juce::String ("0 DB") : juce::String (db));

    if (shown.silent)
    {
        textOnCaps (g, shown.generation == 0 ? "RENDERING" : "NO MICROPHONE ON", plot, spaced (medium (7.5f), 1.2f),
                    Theme::phDim(), juce::Justification::centred);
        return;
    }

    const auto& frequencies = responseFrequencies();
    juce::Path curve;

    for (size_t i = 0; i < frequencies.size(); ++i)
    {
        const auto x = FrequencyPlot::xFor (plot, frequencies[i]);
        const auto y = toY (juce::jmax (floorDb - 6.0f, shown.responseDb[i]));

        if (i == 0)
            curve.startNewSubPath (x, y);
        else
            curve.lineTo (x, y);
    }

    auto fill = curve;
    fill.lineTo (plot.getRight(), plot.getBottom());
    fill.lineTo (plot.getX(), plot.getBottom());
    fill.closeSubPath();

    g.saveState();
    g.reduceClipRegion (plot.toNearestInt());
    g.setColour (Theme::phInk().withAlpha (0.06f));
    g.fillPath (fill);
    g.setColour (Theme::phInk());
    g.strokePath (curve, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));
    g.restoreState();
}

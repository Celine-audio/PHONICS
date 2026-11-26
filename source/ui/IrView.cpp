#include "IrView.h"

#include "Controls.h"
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
    constexpr float lowestHz = 20.0f, highestHz = 20000.0f;
    constexpr float smoothingOctaves = 1.0f / 12.0f;

    /** The band under each plot that holds its scale. */
    constexpr float scaleHeight = 14.0f;

    juce::Font scaleFont() { return mono (7.0f); }
}

//==============================================================================
IrView::IrView()
    : juce::Thread ("PHONICS IR preview")
{
    setTitle ("Impulse response");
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

void IrView::setColumns (int newLeftWidth, int newRightLeft)
{
    leftWidth = newLeftWidth;
    rightLeft = newRightLeft;
    repaint();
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
    settings.cabTiltDegrees = defaults.cabTiltDegrees;
    settings.roomMicMode = defaults.roomMicMode;
    settings.roomMicPattern = defaults.roomMicPattern;
    settings.roomMics = defaults.roomMics;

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
            f[(size_t) i] = lowestHz * std::pow (highestHz / lowestHz, (float) i / (float) (responsePoints - 1));

        return f;
    }();

    return frequencies;
}

IrView::Result IrView::render (const CabinetSettings& settings, int generation)
{
    Result result;
    result.generation = generation;

    const auto ir = IrExport::render (settings, IrExport::Options { IrExport::Options::Kind::cabMono });
    const auto length = ir.getNumSamples();
    const auto peak = length > 0 ? ir.getMagnitude (0, 0, length) : 0.0f;

    if (peak <= 0.0f)
        return result;

    result.silent = false;

    // The impulse, its peak at one.
    const auto shownLength = juce::jmin (length, (int) std::ceil (shownSeconds * IrExport::rate));
    result.impulse.resize ((size_t) shownLength);

    for (int i = 0; i < shownLength; ++i)
        result.impulse[(size_t) i] = ir.getSample (0, i) / peak;

    // The response: the power in each bin, then averaged over a twelfth of an octave round each
    // point the curve is drawn through, by a running sum so every band costs two reads.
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

    result.responseDb.resize (frequencies.size());
    auto loudest = -1000.0f;

    for (size_t i = 0; i < frequencies.size(); ++i)
    {
        const auto f = (double) frequencies[i];
        const auto lo = juce::jlimit (0, bins - 1, (int) std::floor (f / halfBand / binHz));
        const auto hi = juce::jlimit (lo + 1, bins, (int) std::ceil (f * halfBand / binHz) + 1);
        const auto power = (sum[(size_t) hi] - sum[(size_t) lo]) / (double) (hi - lo);

        result.responseDb[i] = 10.0f * (float) std::log10 (juce::jmax (power, 1.0e-20));
        loudest = juce::jmax (loudest, result.responseDb[i]);
    }

    for (auto& db : result.responseDb)
        db -= loudest;

    return result;
}

//==============================================================================
void IrView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto heading = (float) Space::sectionHeader;

    // Each plot has its own heading over it, as ROOM PARAMETERS' groups do: the response under the
    // left half, saying what it is drawn from, and the impulse under the right.
    const auto responseHeading = bounds.withHeight (heading).withWidth ((float) leftWidth);
    const auto impulseHeading = bounds.withHeight (heading).withTrimmedLeft ((float) rightLeft);

    Sheet::drawHeading (g, responseHeading, "FREQUENCY RESPONSE");
    textOnCaps (g, "CLOSE MICS ONLY", responseHeading.withTrimmedBottom (1.0f), spaced (medium (8.0f), 1.2f), Theme::phDim(),
                juce::Justification::centredRight);

    Sheet::drawHeading (g, impulseHeading, "IMPULSE RESPONSE");

    const auto plotsTop = heading + (float) Space::gutter;
    const auto plots = bounds.withTrimmedTop (plotsTop);

    paintResponse (g, plots.withWidth ((float) leftWidth));
    paintImpulse (g, plots.withTrimmedLeft ((float) rightLeft));
}

void IrView::paintImpulse (juce::Graphics& g, juce::Rectangle<float> area) const
{
    auto plot = area.withTrimmedBottom (scaleHeight);
    const auto scale = area.withTop (plot.getBottom());

    g.setColour (Theme::phWell());
    g.fillRect (plot);

    const auto toX = [plot] (double seconds) { return plot.getX() + plot.getWidth() * (float) (seconds / shownSeconds); };

    // A line every millisecond, numbered every second one, and the zero line.
    const auto lastMs = juce::roundToInt (shownSeconds * 1000.0);

    for (int ms = 0; ms <= lastMs; ++ms)
    {
        const auto x = juce::jlimit (plot.getX(), plot.getRight() - 1.0f, toX (ms * 0.001));
        g.setColour (Theme::phRule());
        g.fillRect (x, plot.getY(), 1.0f, plot.getHeight());

        if (ms % 2 != 0)
            continue;

        const auto label = ms == 0 ? juce::String ("0") : juce::String (ms) + (ms == lastMs ? " MS" : "");
        const auto justification = ms == 0 ? juce::Justification::centredLeft
                                 : ms == lastMs ? juce::Justification::centredRight : juce::Justification::centred;
        const auto box = ms == 0 ? scale.withX (x).withWidth (60.0f)
                       : ms == lastMs ? scale.withRight (x + 1.0f).withLeft (x - 60.0f)
                                      : scale.withX (x - 30.0f).withWidth (60.0f);
        text (g, label, box, scaleFont(), Theme::phDim(), justification);
    }

    const auto mid = plot.getCentreY();
    const auto halfHeight = plot.getHeight() * 0.45f;
    g.setColour (Theme::phRule());
    g.fillRect (plot.getX(), mid, plot.getWidth(), 1.0f);

    if (shown.silent)
    {
        textOnCaps (g, shown.generation == 0 ? "RENDERING" : "NO MICROPHONE ON", plot, spaced (medium (7.5f), 1.2f),
                    Theme::phDim(), juce::Justification::centred);
        return;
    }

    juce::Path trace;
    const auto n = (int) shown.impulse.size();

    for (int i = 0; i < n; ++i)
    {
        const auto x = toX ((double) i / IrExport::rate);
        const auto y = mid - shown.impulse[(size_t) i] * halfHeight;

        if (i == 0)
            trace.startNewSubPath (x, y);
        else
            trace.lineTo (x, y);
    }

    g.saveState();
    g.reduceClipRegion (plot.toNearestInt());
    g.setColour (Theme::phInk());
    g.strokePath (trace, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));
    g.restoreState();
}

void IrView::paintResponse (juce::Graphics& g, juce::Rectangle<float> area) const
{
    auto plot = area.withTrimmedBottom (scaleHeight);
    const auto scale = area.withTop (plot.getBottom());

    g.setColour (Theme::phWell());
    g.fillRect (plot);

    const auto logSpan = std::log (highestHz / lowestHz);
    const auto toX = [plot, logSpan] (float hz) { return plot.getX() + plot.getWidth() * std::log (hz / lowestHz) / logSpan; };

    // The top is the curve's peak with a little air over it; the floor is `floorDb` under the peak.
    constexpr float topDb = 6.0f;
    const auto toY = [plot] (float db) { return plot.getY() + plot.getHeight() * (topDb - db) / (topDb - floorDb); };

    for (const auto hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const auto x = toX (hz);
        g.setColour (Theme::phRule());
        g.fillRect (x, plot.getY(), 1.0f, plot.getHeight());

        const auto label = hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "K" : juce::String ((int) hz);
        text (g, label, scale.withX (x - 30.0f).withWidth (60.0f), scaleFont(), Theme::phDim(), juce::Justification::centred);
    }

    text (g, "HZ", scale, scaleFont(), Theme::phDim(), juce::Justification::centredRight);

    for (int db = 0; db >= (int) floorDb; db -= 12)
    {
        const auto y = toY ((float) db);
        g.setColour (Theme::phRule());
        g.fillRect (plot.getX(), y, plot.getWidth(), 1.0f);

        // At the right end, just over its line.
        constexpr float labelHeight = 10.0f;
        text (g, db == 0 ? juce::String ("0 DB") : juce::String (db), { plot.getRight() - 40.0f - (float) Space::inner, y - labelHeight, 40.0f, labelHeight },
              scaleFont(), Theme::phDim(), juce::Justification::centredRight);
    }

    if (shown.silent)
        return;

    const auto& frequencies = responseFrequencies();
    juce::Path curve;

    for (size_t i = 0; i < frequencies.size(); ++i)
    {
        const auto x = toX (frequencies[i]);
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

#include "IrExport.h"

#include <cmath>

namespace IrExport
{
    namespace
    {
        /** The impulse's height, at the input. Small enough that the speaker stays in its linear
            range -- the model's non-linearities are what a loud note does, and an IR is the answer
            to a quiet one -- and large enough to sit far above the float's rounding. The output is
            divided by it, so the IR is the response to a unit impulse. */
        constexpr float impulseHeight = 1.0e-3f;

        constexpr int blockSize = 512;

        /** How long a cab IR is: the speaker and the box have rung out well inside it. */
        constexpr double cabSeconds = 0.25;

        /** A room's tail runs as long as it takes to fall 60 dB and half as long again, within these. */
        constexpr double shortestRoomSeconds = 0.5, longestRoomSeconds = 6.0;
    }

    double rateFor (const Options& options, double sessionRate) noexcept
    {
        if (options.sampleRate > 0.0)
            return options.sampleRate;

        return sessionRate > 0.0 ? sessionRate : 48000.0;
    }

    juce::AudioBuffer<float> render (PhysicalCabinet::Settings settings, float outputGainDb,
                                     const Options& options, double sessionRate)
    {
        const auto rate = rateFor (options, sessionRate);
        const auto stereo = options.kind == Options::Kind::roomStereo;

        // A cab IR is the close microphones and nothing else.
        if (! stereo)
            settings.roomMix = 0.0f;

        PhysicalCabinet engine;
        engine.prepare (rate);
        engine.setSettings (settings);

        const auto seconds = stereo ? juce::jlimit (shortestRoomSeconds, longestRoomSeconds,
                                                    1.5 * (double) engine.getRoomReverbSeconds() + 0.2)
                                    : cabSeconds;
        const auto length = (int) std::ceil (seconds * rate);

        juce::AudioBuffer<float> rendered (2, length);
        rendered.clear();

        std::vector<float> in ((size_t) blockSize, 0.0f), left ((size_t) blockSize), right ((size_t) blockSize);

        for (int start = 0; start < length; start += blockSize)
        {
            const auto n = juce::jmin (blockSize, length - start);
            std::fill (in.begin(), in.end(), 0.0f);

            if (start == 0)
                in[0] = impulseHeight;

            engine.process (in.data(), left.data(), right.data(), n);
            rendered.copyFrom (0, start, left.data(), n);
            rendered.copyFrom (1, start, right.data(), n);
        }

        // The response to a unit impulse, at the level the plugin plays it.
        rendered.applyGain (juce::Decibels::decibelsToGain (outputGainDb) / impulseHeight);

        // Where it has fallen a hundred decibels under its peak, it is over: cut there, and fade the
        // last few milliseconds so the cut is not a step a convolver plays as a click.
        const auto peak = rendered.getMagnitude (0, length);
        auto end = length;

        if (peak > 0.0f)
        {
            const auto floor = peak * 1.0e-5f;

            while (end > 1 && std::abs (rendered.getSample (0, end - 1)) < floor
                   && std::abs (rendered.getSample (1, end - 1)) < floor)
                --end;
        }

        const auto fade = juce::jmin (end, (int) (0.005 * rate));
        rendered.applyGainRamp (end - fade, fade, 1.0f, 0.0f);

        if (options.normalise && peak > 0.0f)
            rendered.applyGain (juce::Decibels::decibelsToGain (-1.0f) / peak);

        juce::AudioBuffer<float> ir (stereo ? 2 : 1, end);
        ir.copyFrom (0, 0, rendered, 0, 0, end);

        if (stereo)
            ir.copyFrom (1, 0, rendered, 1, 0, end);

        return ir;
    }

    juce::String suggestedName (const PhysicalCabinet::Settings& settings, const Options& options)
    {
        const auto cabinet = settings.customLayout
                               ? juce::String ("Custom")
                               : juce::String (Physics::cabinetNames[(size_t) juce::jlimit (0, Physics::numCabinets - 1, settings.cabinet)]);

        return "PHONICS " + cabinet + (options.kind == Options::Kind::cabMono ? " cab" : " room") + ".wav";
    }

    juce::Result writeWav (const juce::File& file, const juce::AudioBuffer<float>& buffer, double sampleRate)
    {
        if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0)
            return juce::Result::fail ("The model gave no response to export.");

        if (file.existsAsFile() && ! file.deleteFile())
            return juce::Result::fail ("Could not overwrite " + file.getFullPathName());

        auto stream = std::make_unique<juce::FileOutputStream> (file);

        if (! stream->openedOk())
            return juce::Result::fail ("Could not create " + file.getFullPathName());

        const auto options = juce::AudioFormatWriterOptions {}
                                 .withSampleRate (sampleRate)
                                 .withNumChannels (buffer.getNumChannels())
                                 .withBitsPerSample (32)
                                 .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);

        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> out (std::move (stream));
        auto writer = wav.createWriterFor (out, options);

        if (writer == nullptr)
        {
            file.deleteFile();
            return juce::Result::fail ("Could not write a WAV file to " + file.getFullPathName());
        }

        if (! writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples()))
        {
            writer.reset();
            file.deleteFile();
            return juce::Result::fail ("Writing the impulse response failed. Is the disk full?");
        }

        return juce::Result::ok();
    }
}

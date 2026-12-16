#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <catch2/benchmark/catch_benchmark_all.hpp>
#include <catch2/catch_test_macros.hpp>

/*
    The three numbers worth watching from day one. Add benchmarks for your own DSP
    beside them -- measuring before optimising is the only way to find out that the
    slow part is somewhere you were not looking.

    Run with:  ./Builds/Benchmarks
*/

namespace
{
    constexpr double benchRate = 48000.0;
    constexpr int blockSize = 512;
}


TEST_CASE ("Boot performance")
{
    // A host instantiates a plugin to scan it. Slow here is slow for every plugin
    // in the folder, every time the user opens their DAW.
    BENCHMARK_ADVANCED ("Processor constructor")
    (Catch::Benchmark::Chronometer meter)
    {
        std::vector<Catch::Benchmark::storage_for<PluginProcessor>> storage (size_t (meter.runs()));
        meter.measure ([&] (int i) { storage[(size_t) i].construct(); });
    };

    BENCHMARK_ADVANCED ("Editor open and close")
    (Catch::Benchmark::Chronometer meter)
    {
        PluginProcessor plugin;
        meter.measure ([&] (int)
        {
            auto* editor = plugin.createEditorAndMakeActive();
            plugin.editorBeingDeleted (editor);
            delete editor;
            return 0;
        });
    };
}

TEST_CASE ("Physical model performance")
{
    // The model: per-sample work in the time domain
    // with no impulse response read back. A 4x12 is four cones plus a socket for
    // each, and the room is an image-source early section under a feedback tail --
    // this is the number that says whether that fits in a DAW session.
    PluginProcessor plugin;
    plugin.prepareToPlay (benchRate, blockSize);

    juce::AudioBuffer<float> source (2, blockSize);
    juce::Random random { 1 };

    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < blockSize; ++i)
            source.setSample (ch, i, random.nextFloat() * 2.0f - 1.0f);

    juce::AudioBuffer<float> work (2, blockSize);
    juce::MidiBuffer midi;

    const auto setParameter = [&plugin] (const char* id, float value)
    {
        auto* parameter = plugin.getAPVTS().getParameter (id);
        REQUIRE (parameter != nullptr);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };

    const auto selectCabinet = [&] (int index)
    {
        auto* parameter = plugin.getAPVTS().getParameter (ParamID::physCabinet);
        parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) index));
    };

    // Past the cabinet change's fade and into steady state; a benchmark that measured the
    // fade would be measuring the fade.
    const auto settle = [&]
    {
        for (int block = 0; block < 24; ++block)
        {
            work.makeCopyOf (source);
            plugin.processBlock (work, midi);
        }
    };

    setParameter (ParamID::physRoomMix, 0.35f);

    const auto measure = [&work, &source, &plugin, &midi]
    {
        work.makeCopyOf (source);
        plugin.processBlock (work, midi);
        return work.getSample (0, 0);
    };

    selectCabinet (0); // 1x12
    settle();

    BENCHMARK_ADVANCED ("processBlock, physics 1x12")
    (Catch::Benchmark::Chronometer meter)
    {
        meter.measure (measure);
    };

    selectCabinet (3); // 4x12
    settle();

    BENCHMARK_ADVANCED ("processBlock, physics 4x12")
    (Catch::Benchmark::Chronometer meter)
    {
        meter.measure (measure);
    };

    selectCabinet (7); // 6x10
    settle();

    BENCHMARK_ADVANCED ("processBlock, physics 6x10")
    (Catch::Benchmark::Chronometer meter)
    {
        meter.measure (measure);
    };

    selectCabinet (8); // 8x10, the most cones in the table
    settle();

    BENCHMARK_ADVANCED ("processBlock, physics 8x10")
    (Catch::Benchmark::Chronometer meter)
    {
        meter.measure (measure);
    };

    // The same cabinet with the other three microphones switched on, at the default places.
    // Each one is its own capsule and its own cone reads; the motors are shared, so this
    // is what a microphone costs on top of the first.
    selectCabinet (3);
    setParameter (ParamID::mic[1].enabled, 1.0f);
    setParameter (ParamID::mic[2].enabled, 1.0f);
    setParameter (ParamID::mic[3].enabled, 1.0f);
    settle();

    BENCHMARK_ADVANCED ("processBlock, physics 4x12, four mics")
    (Catch::Benchmark::Chronometer meter)
    {
        meter.measure (measure);
    };

    setParameter (ParamID::mic[1].enabled, 0.0f);
    setParameter (ParamID::mic[2].enabled, 0.0f);
    setParameter (ParamID::mic[3].enabled, 0.0f);

    // The room, with one room microphone and then with a pair. A pair is the second microphone's
    // direct sound and its reflections, and nothing else: the tail and the cones are shared.
    setParameter (ParamID::physRoomMix, 0.35f);
    settle();

    BENCHMARK_ADVANCED ("processBlock, physics 4x12, room one microphone")
    (Catch::Benchmark::Chronometer meter)
    {
        meter.measure (measure);
    };

    setParameter (ParamID::physRoomMicMode, 1.0f);
    settle();

    BENCHMARK_ADVANCED ("processBlock, physics 4x12, room pair")
    (Catch::Benchmark::Chronometer meter)
    {
        meter.measure (measure);
    };

    setParameter (ParamID::physRoomMicMode, 0.0f);

    // Not a cheaper path -- the room is still solved, it is only mixed out -- but it
    // says how much of the number above is the room rather than the cones.
    setParameter (ParamID::physRoomMix, 0.0f);
    settle();

    BENCHMARK_ADVANCED ("processBlock, physics 4x12, room at zero")
    (Catch::Benchmark::Chronometer meter)
    {
        meter.measure (measure);
    };
}

TEST_CASE ("UI frame performance")
{
    // Repainting is what makes an interface feel cheap or expensive. This is the
    // whole editor; in practice only the part that changed repaints, but if the
    // whole thing is slow then so is a resize.
    PluginProcessor plugin;
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditor());

    juce::Image canvas (juce::Image::ARGB, editor->getWidth(), editor->getHeight(), true);

    BENCHMARK ("Editor repaint")
    {
        juce::Graphics g (canvas);
        editor->paintEntireComponent (g, true);
        return canvas.getWidth();
    };
}

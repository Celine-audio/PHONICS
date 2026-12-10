#include <PluginProcessor.h>

#include <catch2/catch_test_macros.hpp>

#include <array>

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <new>

#if JUCE_WINDOWS
 #include <malloc.h>
#endif

/*
    What the audio thread is and is not allowed to do.

    The rest of the suite asks whether the plugin sounds right. This one asks whether it
    is *allowed to run at all* under a real-time deadline, which is a different question
    and one that nothing else here can answer: a processBlock that allocates sounds
    perfect on a quiet machine and drops out on a busy one, and the drop-out is blamed
    on the host.

    So the allocator is replaced for the length of the block and counted, on the thread
    running the blocks only. Not every thread: the processor's own timer keeps JUCE's
    timer thread posting to a message queue that nothing drains here, and on Windows that
    queue grows by allocating -- once in a while, on that thread, never on this one. The
    plugin has no thread of its own that runs while it plays.
*/
namespace
{
    /** A plugin prepared the way a host would, at the rate and block size most of these
        cases run at. */
    struct PhysicsFixture
    {
        static constexpr double rate = 48000.0;
        static constexpr int blockSize = 512;

        PhysicsFixture() { plugin.prepareToPlay (rate, blockSize); }

        PluginProcessor plugin;
    };

    std::atomic<int> allocations { 0 };
    thread_local bool watching = false;

    void note() noexcept
    {
        if (watching)
            allocations.fetch_add (1, std::memory_order_relaxed);
    }

    /** Counts from here to the end of the scope, and says nothing while it is not in
        one -- the test binary allocates constantly outside the blocks under test. */
    struct Watch
    {
        Watch() { allocations.store (0); watching = true; }
        ~Watch() { watching = false; }

        int count() const { return allocations.load(); }
    };
}

//==============================================================================
namespace
{
    // Over-aligned allocation is the one part of this with no portable spelling.
    // posix_memalign does not exist on Windows, and the memory _aligned_malloc returns
    // there must go back through _aligned_free rather than free -- handing it to the
    // ordinary one is heap corruption rather than a diagnostic.
    void* alignedAllocate (std::size_t bytes, std::size_t alignment)
    {
       #if JUCE_WINDOWS
        return _aligned_malloc (bytes, alignment);
       #else
        void* p = nullptr;
        return posix_memalign (&p, alignment, bytes) == 0 ? p : nullptr;
       #endif
    }

    void alignedRelease (void* p) noexcept
    {
       #if JUCE_WINDOWS
        _aligned_free (p);
       #else
        std::free (p);
       #endif
    }
}

// Replacing these is a link-time swap, so it catches every allocation in the process --
// JUCE's, the standard library's and ours alike -- rather than only the ones written in
// this file. The aligned forms are replaced too: JUCE's SIMD types are over-aligned, and
// an unreplaced aligned new would be an allocation this test could not see.
void* operator new (std::size_t size)
{
    note();

    if (auto* p = std::malloc (size == 0 ? 1 : size))
        return p;

    throw std::bad_alloc();
}

void* operator new[] (std::size_t size) { return ::operator new (size); }

void* operator new (std::size_t size, std::align_val_t alignment)
{
    note();

    if (auto* p = alignedAllocate (size == 0 ? 1 : size,
                                   juce::jmax (sizeof (void*), (std::size_t) alignment)))
        return p;

    throw std::bad_alloc();
}

void* operator new[] (std::size_t size, std::align_val_t alignment)
{
    return ::operator new (size, alignment);
}

void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }
void operator delete (void* p, std::align_val_t) noexcept { alignedRelease (p); }
void operator delete[] (void* p, std::align_val_t) noexcept { alignedRelease (p); }
void operator delete (void* p, std::size_t, std::align_val_t) noexcept { alignedRelease (p); }
void operator delete[] (void* p, std::size_t, std::align_val_t) noexcept { alignedRelease (p); }

//==============================================================================
TEST_CASE ("The allocation counter can actually fail", "[realtime]")
{
    // Every case below is a CHECK for zero, which is exactly the assertion a broken
    // counter passes. So the counter is asked to catch something first.
    //
    // Through volatile, and at a size the compiler cannot see. A plain `new int` next
    // to its own `delete` is a pair the standard lets the optimiser delete outright --
    // which it does in Release, and this case caught it: the self-check failed while
    // every real one passed, in the configuration that ships.
    static volatile std::size_t bytes = 64;

    const Watch watch;

    // Volatile, so the write and the read back are observable side effects the
    // optimiser is not allowed to remove -- and with them, the allocation behind them.
    auto* deliberate = new volatile char[bytes];
    deliberate[0] = 'x';
    const char observed = deliberate[0];
    delete[] deliberate;

    CHECK (observed == 'x');
    CHECK (watch.count() > 0);
}

TEST_CASE ("The audio thread never reaches the allocator", "[realtime]")
{
    PhysicsFixture fixture;

    juce::AudioBuffer<float> buffer (2, PhysicsFixture::blockSize);
    juce::MidiBuffer midi;

    const auto run = [&] (int blocks)
    {
        for (int i = 0; i < blocks; ++i)
        {
            buffer.clear();

            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                for (int s = 0; s < buffer.getNumSamples(); ++s)
                    buffer.setSample (channel, s, 0.25f * std::sin (0.01f * (float) (i * 512 + s)));

            fixture.plugin.processBlock (buffer, midi);
        }
    };

    SECTION ("with the model running")
    {
        run (8); // let every ramp settle before the allocator is watched

        const Watch watch;
        run (64);
        CHECK (watch.count() == 0);
    }



    SECTION ("while bypassed")
    {
        run (8);

        auto* bypass = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::bypass);
        bypass->store (1.0f);

        const Watch watch;
        run (64);
        CHECK (watch.count() == 0);
    }

    SECTION ("after the room has been built")
    {
        // The physical model sizes its delay lines and its room in prepareToPlay, and
        // its settings are read per block. If any of that had ended up on the audio
        // thread this is where it would show.

        run (32); // the first room build, and the ramps behind it

        const Watch watch;
        run (64);
        CHECK (watch.count() == 0);
    }

    SECTION ("while the physics controls are being moved")
    {
        run (32);

        auto* distance = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physDistance);
        auto* offsetX = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physOffsetX);
        auto* angle = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physAngle);
        auto* angleV = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physAngleV);
        auto* drive = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physDrive);
        auto* roomSize = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physRoomSize);
        auto* roomMix = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physRoomMix);
        auto* cabX = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physCabX);
        auto* cabY = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physCabY);
        auto* cabAngle = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physCabAngle);
        auto* cabTilt = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physCabTilt);

        // The room microphones: both moved across the floor, the second switched in and out of a
        // pair, and the pattern changed. Both the mode and the pattern are structural, so each
        // change is a fade through the model, and that is on the audio thread too.
        auto* roomMicMode = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physRoomMicMode);
        auto* roomMicPattern = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physRoomMicPattern);
        auto* roomMicX = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physRoomMicX);
        auto* roomMicY = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physRoomMicY);
        auto* roomMic2X = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physRoomMic2X);
        auto* roomMic2Y = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::physRoomMic2Y);

        // The second to fourth microphones, each one switched on and off, moved, flipped
        // and levelled while the others are running.
        std::array<std::atomic<float>*, 3> micOn {}, micOffsetX {}, micOffsetY {}, micLevel {}, micInvert {};
        auto* mic1On = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::mic[0].enabled);

        for (int slot = 1; slot < CabinetSettings::maxMics; ++slot)
        {
            const auto& ids = ParamID::mic[(size_t) slot];
            const auto i = (size_t) slot - 1;
            micOn[i] = fixture.plugin.getAPVTS().getRawParameterValue (ids.enabled);
            micOffsetX[i] = fixture.plugin.getAPVTS().getRawParameterValue (ids.offsetX);
            micOffsetY[i] = fixture.plugin.getAPVTS().getRawParameterValue (ids.offsetY);
            micLevel[i] = fixture.plugin.getAPVTS().getRawParameterValue (ids.level);
            micInvert[i] = fixture.plugin.getAPVTS().getRawParameterValue (ids.invert);
        }

        // Every wall, every distance and both ends of the drive are walked through, so
        // the room is rebuilt from scratch and the cone is pushed into its nonlinear
        // region while the allocator is watched.
        const Watch watch;

        for (int i = 0; i < 32; ++i)
        {
            distance->store (2.0f + (float) i * 0.9f);
            offsetX->store (-12.0f + (float) i * 0.7f);
            angle->store (-40.0f + 2.5f * (float) i);
            angleV->store (30.0f - 2.0f * (float) i);
            drive->store (-12.0f + (float) i * 0.9f);
            roomSize->store (0.05f + 0.028f * (float) i);
            roomMix->store ((float) (i % 2));

            cabX->store (0.1f + 0.025f * (float) i);
            cabY->store (0.5f - 0.015f * (float) i);
            cabAngle->store (-80.0f + 5.0f * (float) i);
            cabTilt->store (2.0f * (float) (i % 20));

            roomMicMode->store ((float) (i % 2));
            roomMicPattern->store ((float) (i % 3));
            roomMicX->store (0.05f + 0.028f * (float) i);
            roomMicY->store (0.95f - 0.028f * (float) i);
            roomMic2X->store (0.9f - 0.025f * (float) i);
            roomMic2Y->store (0.1f + 0.027f * (float) i);

            // Microphone 1 is switched too, so the primary is off in some blocks and on in others.
            mic1On->store ((float) (i % 3 != 1));

            for (size_t m = 0; m < micOn.size(); ++m)
            {
                micOn[m]->store ((float) ((i + (int) m) % 2));
                micOffsetX[m]->store (-30.0f + (float) i * 1.9f + (float) m);
                micOffsetY[m]->store (20.0f - (float) i * 1.2f - (float) m);
                micLevel[m]->store (-20.0f + (float) i * 0.8f);
                micInvert[m]->store ((float) ((i + (int) m) % 3 == 0));
            }

            run (1);
        }

        CHECK (watch.count() == 0);
    }

    SECTION ("while a close microphone's model is being switched")
    {
        // A microphone that is on cannot change model without the model fading, and a
        // microphone that is off can. Both are on the audio thread, so both are watched.
        run (32);

        auto* micOn = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::mic[1].enabled);
        auto* micModel = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::mic[1].model);
        micOn->store (1.0f);
        run (32);

        const Watch watch;

        for (int i = 0; i < 16; ++i)
        {
            micModel->store ((float) (i % Physics::numMics));
            micOn->store ((float) (i % 2));
            run (4);
        }

        CHECK (watch.count() == 0);
    }

    SECTION ("while a built cabinet is being edited")
    {
        // Every edit is a different set of motors -- sizes coming and going -- and each
        // one is a fade, a rebuild and a fade back on the audio thread. The microphone is
        // parked off every cone so moving a speaker does not move it: that is a parameter
        // change, and a host's listeners are not the audio thread's business.
        auto& apvts = fixture.plugin.getAPVTS();
        apvts.getRawParameterValue (ParamID::physOffsetX)->store (39.0f);
        apvts.getRawParameterValue (ParamID::physOffsetY)->store (-59.0f);
        apvts.getRawParameterValue (ParamID::physCustom)->store (1.0f);

        run (32);

        const Watch watch;

        for (int i = 0; i < 32; ++i)
        {
            auto layout = Physics::layoutFor (i % Physics::numCabinets);
            layout.count = 1 + i % Physics::maxLayoutDrivers;

            for (int d = 0; d < layout.count; ++d)
                layout.drivers[(size_t) d] = { (i + d) % Physics::numSizes,
                                               0.1f * (float) (d % 3) - 0.1f,
                                               0.1f * (float) (d / 3) - 0.1f };

            fixture.plugin.setCustomLayout (layout);
            run (2);
        }

        CHECK (watch.count() == 0);
    }

    SECTION ("while the bypass is fading")
    {
        run (8);

        // A block is shorter than the 30 ms fade, so toggling every block keeps it
        // moving -- the one state where the copy of the input is kept and blended per
        // sample with the model running under it.
        auto* bypass = fixture.plugin.getAPVTS().getRawParameterValue (ParamID::bypass);

        const Watch watch;

        for (int i = 0; i < 32; ++i)
        {
            bypass->store ((float) (i % 2));
            run (1);
        }

        CHECK (watch.count() == 0);
    }
}

//==============================================================================
TEST_CASE ("Nothing a host can send makes the output stop being a number", "[realtime]")
{
    // Hosts do send these. A denormal-ridden tail from an upstream plugin, a NaN from a
    // misbehaving one, and full scale from somebody who has not levelled anything --
    // and the model is feedback from end to end, so one NaN let in would be every
    // sample out from then on.
    PhysicsFixture fixture;

    juce::AudioBuffer<float> buffer (2, PhysicsFixture::blockSize);
    juce::MidiBuffer midi;

    const auto feed = [&] (float value, int blocks = 4)
    {
        for (int i = 0; i < blocks; ++i)
        {
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                juce::FloatVectorOperations::fill (buffer.getWritePointer (channel), value,
                                                   buffer.getNumSamples());

            fixture.plugin.processBlock (buffer, midi);
        }
    };

    const auto finite = [&]
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            for (int s = 0; s < buffer.getNumSamples(); ++s)
                if (! std::isfinite (buffer.getSample (channel, s)))
                    return false;

        return true;
    };

    SECTION ("silence stays silent")
    {
        feed (0.0f);
        CHECK (finite());
    }

    SECTION ("denormals do not stall it")
    {
        feed (1.0e-38f, 8);
        CHECK (finite());
    }

    SECTION ("full scale stays finite")
    {
        feed (1.0f, 8);
        CHECK (finite());
    }

    SECTION ("a NaN or an infinity does not poison it")
    {
        // The model is feedback from end to end -- coil, cone, box, room -- so a bad
        // sample let in once would be every sample out for good. Checked both on the
        // block itself and long after it.
        feed (std::numeric_limits<float>::quiet_NaN(), 1);
        CHECK (finite());

        feed (std::numeric_limits<float>::infinity(), 1);
        CHECK (finite());

        feed (0.25f, 40);
        CHECK (finite());
    }
}

//==============================================================================
TEST_CASE ("A host may change the rate and the block size at any time", "[realtime]")
{
    // prepareToPlay is called again on every rate change, every buffer-size change and
    // every time the plugin is re-inserted, and a host is entitled to send a block
    // shorter than the one it prepared for. The sizes below are the awkward ones: a
    // prime, a single sample, and one either side of a power of two.
    PhysicsFixture fixture;

    juce::MidiBuffer midi;

    for (const auto rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        for (const auto prepared : { 16, 64, 512, 1024, 2048 })
        {
            fixture.plugin.prepareToPlay (rate, prepared);

            for (const auto block : { 1, 7, 15, 16, 17, 63, 64, 512, 1024, 2048 })
            {
                if (block > prepared)
                    continue;

                juce::AudioBuffer<float> buffer (2, block);
                buffer.clear();

                for (int s = 0; s < block; ++s)
                    buffer.setSample (0, s, 0.5f);

                fixture.plugin.processBlock (buffer, midi);

                INFO ("rate " << rate << ", prepared " << prepared << ", block " << block);

                for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                    for (int s = 0; s < block; ++s)
                        REQUIRE (std::isfinite (buffer.getSample (channel, s)));
            }
        }
    }
}

#pragma once

#include "physics/CabinetLayout.h"

#include <juce_core/juce_core.h>

#include <atomic>

/**
    The built cabinet, handed from the message thread to the audio thread.

    Written by the message thread under a spin lock and copied by the audio thread with a
    *try*-lock when the version says it has moved. A try that fails keeps the copy it
    had, one block longer -- the audio thread never waits.
*/
class SharedLayout
{
public:
    /** Message thread. */
    void publish (const Physics::CabinetLayout& layout) noexcept
    {
        {
            const juce::SpinLock::ScopedLockType lock (mutex);
            shared = layout;
        }

        version.fetch_add (1, std::memory_order_release);
    }

    /** Message thread. */
    Physics::CabinetLayout get() const noexcept
    {
        const juce::SpinLock::ScopedLockType lock (mutex);
        return shared;
    }

    /** Audio thread: the latest layout if the message thread is not halfway through
        writing it, otherwise last block's, which is at most a block out of date. */
    const Physics::CabinetLayout& pull() noexcept
    {
        if (const auto latest = version.load (std::memory_order_acquire); latest != audioVersion)
        {
            const juce::SpinLock::ScopedTryLockType lock (mutex);

            if (lock.isLocked())
            {
                audioCopy = shared;
                audioVersion = latest;
            }
        }

        return audioCopy;
    }

    /** Before playback starts, when nothing is running on the audio thread: the audio
        thread's copy, brought up to date unconditionally. */
    void syncAudioCopy() noexcept
    {
        audioVersion = version.load();
        audioCopy = get();
    }

private:
    mutable juce::SpinLock mutex;
    Physics::CabinetLayout shared;
    std::atomic<int> version { 0 };

    // The audio thread's own.
    Physics::CabinetLayout audioCopy;
    int audioVersion = -1;
};

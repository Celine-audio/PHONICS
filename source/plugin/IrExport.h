#pragma once

#include "dsp/PhysicalCabinet.h"

#include <juce_audio_formats/juce_audio_formats.h>

/**
    The cabinet as it stands, written out as an impulse response, for a convolver somewhere else.

    There is no curve stored anywhere to write out: the IR is the model's own answer to an impulse,
    rendered offline on a fresh copy of the model built from the settings in force -- the cabinet,
    every close microphone that is on, its level and polarity, the drive and the output trim -- so
    loading it into a convolver reproduces what the plugin plays (at a level well inside the
    speaker's linear range: an IR cannot carry the compression a loud note gets, which is the one
    thing the model has and a file does not).

    Two kinds, as AURA's export offers two layouts:

    - **Cab, mono**: every close microphone summed, no room -- what a cab IR is.
    - **Cab and room, stereo**: the plugin's left and right as they are, the room microphones and
      the tail baked in, as long as the room takes to die away.
*/
namespace IrExport
{
    struct Options
    {
        enum class Kind
        {
            cabMono,
            roomStereo
        };

        Kind kind = Kind::cabMono;

        /** The file's sample rate. Zero is the session's, which is what a convolver in the same
            session wants; the model renders at any rate, so another can be asked for. */
        double sampleRate = 0.0;

        /** Scaled so its loudest sample is at -1 dBFS, rather than at the level it plays at here. */
        bool normalise = false;
    };

    /** The rate a render will use: the one asked for, the session's, or 48 kHz before there is one. */
    double rateFor (const Options&, double sessionRate) noexcept;

    /** Renders the model, built from `settings`, into an impulse response: one channel for a cab,
        two for the cab and the room. `outputGainDb` is the plugin's output trim, which is part of
        what is heard. The tail is cut where it has fallen 100 dB and faded over its last 5 ms. */
    juce::AudioBuffer<float> render (PhysicalCabinet::Settings settings, float outputGainDb,
                                     const Options&, double sessionRate);

    /** A name for the file: the cabinet and the kind, "PHONICS 4x12 US Trad cab.wav". */
    juce::String suggestedName (const PhysicalCabinet::Settings&, const Options&);

    /** Writes the buffer as a 32-bit float WAV. A failure says why, in words a user can act on. */
    juce::Result writeWav (const juce::File&, const juce::AudioBuffer<float>&, double sampleRate);
}

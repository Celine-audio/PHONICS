#pragma once

#include "Biquad.h"
#include "physics/Microphones.h"

#include <array>

/**
    The microphone's capsule, after the sound has reached it.

    Five sections and a short FIR: the proximity effect (a low shelf whose height is the
    distance), the pattern's own low cut, the diaphragm's resonance, its top-end roll-off,
    the cloth and the air between cone and capsule, and then the body's diffraction -- the
    sound reaching the capsule directly and again round the body, which is the ripple every
    real microphone has and no generic EQ shape has.

    The whole chain is normalised to unity at a kilohertz, so changing microphone changes
    the sound and not the level. That makeup is ramped like every other gain here.
*/
class Capsule
{
public:
    static constexpr int numFilters = 5;
    static constexpr int diffractionTaps = 12;

    void reset() noexcept;

    /** Rebuilds the filters for `mic` at `distanceCm` from the cone. Only the proximity
        shelf moves with the distance, but every section's shape is set here so a change
        of microphone and a move of this one are the same call; state is never touched. */
    void build (const Physics::MicSpec& mic, float distanceCm, double sampleRate) noexcept;

    /** After a rebuild at silence: the makeup lands rather than ramps. */
    void snap() noexcept { makeupGain = makeupTarget; }

    /** How much of a diffuse field this capsule picks up, for the room's tail. */
    float diffuseFactor() const noexcept { return diffuse; }

    /** One sample through the capsule. `ramp` is the per-sample coefficient the makeup
        gain walks to its target at. */
    inline float process (float x, float ramp) noexcept;

private:
    void buildDiffraction (const Physics::MicSpec&, double sampleRate) noexcept;

    std::array<Dsp::Biquad, numFilters> filters {};

    std::array<float, diffractionTaps> diffraction {};
    std::array<float, diffractionTaps> history {};
    int historyWrite = 0;

    float makeupGain = 1.0f;
    float makeupTarget = 1.0f;
    float diffuse = 1.0f;
};

//==============================================================================
inline float Capsule::process (float x, float ramp) noexcept
{
    makeupGain += ramp * (makeupTarget - makeupGain);

    for (auto& filter : filters)
        x = filter.process (x);

    history[(size_t) historyWrite] = x;

    auto diffracted = 0.0f;

    for (int k = 0; k < diffractionTaps; ++k)
        diffracted += diffraction[(size_t) k]
                    * history[(size_t) ((historyWrite - k + diffractionTaps * 2) % diffractionTaps)];

    historyWrite = (historyWrite + 1) % diffractionTaps;

    return diffracted * makeupGain;
}

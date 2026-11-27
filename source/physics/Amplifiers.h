#pragma once

#include "CabinetLayout.h"
#include "Drivers.h"

#include <array>
#include <complex>

namespace Physics
{
    //==============================================================================
    /** What the power amplifier looks like from the speaker: its output impedance, which the coil
        is fed through (`Motor::setAmplifier`).

        A solid-state amp with plenty of negative feedback is a perfect voltage source, an output
        impedance of nothing. A valve amp is an output transformer and as much feedback as its
        designer chose, and its output impedance is the speaker's own or more. The feedback is seldom
        flat: a **resonance** control (Mesa, Peavey, Marshall's later amps) takes it away at the bottom,
        and a **presence** control takes it away at the top, so the output impedance rises there and
        the speaker's resonance and its rising top come through more. Three numbers, each a share of
        the speaker's nominal impedance:

        - `impedance`: the midband's, flat;
        - `resonance`: added below `resonanceCornerHz`, as a one-pole low-pass of the current;
        - `presence`: added above `presenceCornerHz`, as a one-pole high-pass of it.

        The midband's level is held whatever they are (`Motor::setAmplifier`), so the controls change
        the speaker's curve, not the volume. */
    struct AmplifierShape
    {
        float impedance = 0.0f;
        float resonance = 0.0f;
        float presence = 0.0f;

        bool operator== (const AmplifierShape& o) const noexcept
        {
            return juce::exactlyEqual (impedance, o.impedance) && juce::exactlyEqual (resonance, o.resonance)
                && juce::exactlyEqual (presence, o.presence);
        }
    };

    inline constexpr float resonanceCornerHz = 120.0f;
    inline constexpr float presenceCornerHz = 2500.0f;

    /** The amps a cabinet is most often heard on, by family, with the real one beside it. ESTIMATES,
        all of them: no maker publishes a damping factor, so each is what its circuit implies -- a
        push-pull pair with global feedback is a fraction of the load, a class A pair with none is
        twice it or more -- and a presence or resonance control a setting of it halfway up. */
    struct AmplifierSpec
    {
        const char* name = "";
        const char* inspiredBy = "";
        AmplifierShape shape;
    };

    inline constexpr std::array<AmplifierSpec, 6> amplifiers {{
        { "Off",         "Solid state, plenty of feedback", { 0.0f, 0.0f, 0.0f } },
        { "US Clean",    "Fender Twin Reverb (6L6, feedback)", { 0.35f, 0.15f, 0.3f } },
        { "US Tweed",    "Fender 5E3 Deluxe (6V6, no feedback)", { 1.5f, 0.2f, 0.6f } },
        { "US Hi-Gain",  "Mesa Dual Rectifier (resonance up)", { 0.5f, 1.2f, 0.6f } },
        { "UK Classic",  "Marshall Super Lead (EL34, presence up)", { 0.6f, 0.3f, 1.0f } },
        { "UK Class A",  "Vox AC30 (EL84, no feedback)", { 2.0f, 0.3f, 0.8f } }
    }};

    inline constexpr int numAmplifiers = (int) amplifiers.size();

    /** Which entry `shape` is, or -1 when it has been moved off all of them. */
    inline int amplifierIndexOf (const AmplifierShape& shape) noexcept
    {
        for (int i = 0; i < numAmplifiers; ++i)
        {
            const auto& a = amplifiers[(size_t) i].shape;

            if (std::abs (a.impedance - shape.impedance) < 1.0e-3f && std::abs (a.resonance - shape.resonance) < 1.0e-3f
                && std::abs (a.presence - shape.presence) < 1.0e-3f)
                return i;
        }

        return -1;
    }

    /** The speaker's nominal impedance, ohms, from its resistance: the 4, 8, 16 or 32 it is sold as. */
    inline float nominalOhms (float re) noexcept { return re < 5.0f ? 4.0f : (re < 11.0f ? 8.0f : (re < 22.0f ? 16.0f : 32.0f)); }

    /** The amplifier's output impedance at `hz`, ohms, against a speaker of `nominal` ohms: the
        same three terms the motor solves with. */
    inline std::complex<float> amplifierImpedance (const AmplifierShape& shape, float nominal, float hz) noexcept
    {
        using C = std::complex<float>;
        const auto low = C (1.0f, 0.0f) / C (1.0f, hz / resonanceCornerHz);
        const auto ratio = C (0.0f, hz / presenceCornerHz);
        const auto high = ratio / (C (1.0f, 0.0f) + ratio);

        return nominal * (shape.impedance + shape.resonance * low + shape.presence * high);
    }

    //==============================================================================
    /** How a speaker has been changed from the figures in its table: the three things that set
        the shape of its impedance curve, each as a ratio of the table's own (1 is the speaker as
        published). They are the speaker's, not a curve's -- the motor runs on them
        (`Motor::setSpeakerShape`), so the sound moves with the curve.

        - `resonance`: the suspension's stiffness, as the resonance it gives (the stiffness goes as
          its square). A new speaker's spider is stiff and its resonance high; one played in for
          years is softer and lower.
        - `peak`: how tall the resonance stands, as the inverse of the suspension's own losses -- a
          lossy surround, cloth or treated, damps the cone's motion and flattens the peak; a free one
          lets it stand up.
        - `coil`: the voice coil's inductance, which is how early and how far the top rises: a long
          coil in deep iron has more, an aluminium shorting ring in the gap less. More is also less
          current at the top, so a darker speaker. */
    struct SpeakerShape
    {
        float resonance = 1.0f;
        float peak = 1.0f;
        float coil = 1.0f;

        bool operator== (const SpeakerShape& o) const noexcept
        {
            return juce::exactlyEqual (resonance, o.resonance) && juce::exactlyEqual (peak, o.peak)
                && juce::exactlyEqual (coil, o.coil);
        }

        /** What the motor and the curve take from it. */
        float stiffnessScale() const noexcept { return resonance * resonance; }
        float resistanceScale() const noexcept { return 1.0f / juce::jmax (0.05f, peak); }
        float inductanceScale() const noexcept { return juce::jmax (0.05f, coil); }
    };

    /** The speaker as it is in some well-known cabinets: the three ratios that bring this model's
        impedance, in that cabinet with its own speakers, closest to the shape such a cabinet is
        known to have -- where its resonance sits, how tall, and how its top rises (fitted on the
        resonance's place and height and the rise to 10 kHz, 20 Hz to 8 kHz on a log scale, with
        everything else the model's: the box, the ports, the open back). In another cabinet they are
        the same changes to its speaker, and the curve lands where that box puts it. The STOCK entry
        is the speaker as its table has it. ESTIMATES, like the tables they lean on. */
    struct SpeakerCurveSpec
    {
        const char* name = "";
        const char* inspiredBy = "";
        SpeakerShape shape;
    };

    //
    // What each fit gives, against the stock speaker in the same box (ohms on an 8 ohm speaker):
    //   UK Combo       70 Hz both; 42 -> 46 ohms (the known curve's 47); the top 15 -> 37 ohms at 10 kHz.
    //                  The open back's hole puts the resonance where an AC30's is with no help from the
    //                  shape (and the Blue's Qts, made possible, its height).
    //   US Trad        97 -> 87 Hz, 43 -> 39 ohms; 20 -> 31 ohms at 10 kHz.
    //   US Trad Slant  102 -> 127 Hz, 42 -> 24 ohms; the top as it was. A known slant's curve is
    //                  lower and higher than a straight one's, which the box alone does not give.
    //   US SV          On its 32 ohm B810s, the known curve's 31 and 30 ohms on 8 being 124 and 120:
    //                  89 -> 87 Hz, 494 -> 144 ohms (PEAK at its floor: the B810's suspension loses
    //                  so little that a quarter of its losses' Q is as low as it goes); 73 -> 120
    //                  ohms at 10 kHz.
    inline constexpr std::array<SpeakerCurveSpec, 5> speakerCurves {{
        { "Stock",         "The speaker as published", { 1.0f, 1.0f, 1.0f } },
        { "UK Combo",      "Vox AC30 2x12, open back", { 1.03f, 1.17f, 2.81f } },
        { "US Trad",       "Mesa Rectifier 4x12 straight", { 0.76f, 0.89f, 1.7f } },
        { "US Trad Slant", "Mesa Rectifier 4x12 slanted", { 1.42f, 0.47f, 0.96f } },
        { "US SV",         "Ampeg SVT-810E 8x10", { 0.94f, 0.25f, 1.79f } }
    }};

    inline constexpr int numSpeakerCurves = (int) speakerCurves.size();

    /** Which entry `shape` is, or -1 when it has been moved off all of them. */
    inline int speakerCurveIndexOf (const SpeakerShape& shape) noexcept
    {
        for (int i = 0; i < numSpeakerCurves; ++i)
        {
            const auto& a = speakerCurves[(size_t) i].shape;

            if (std::abs (a.resonance - shape.resonance) < 1.0e-3f && std::abs (a.peak - shape.peak) < 1.0e-3f
                && std::abs (a.coil - shape.coil) < 1.0e-3f)
                return i;
        }

        return -1;
    }

    /** One speaker's electrical impedance in `layout`, at `hz`, ohms: what its coil looks like to the
        amplifier, as the model has it. Re; the coil's lossy inductance (a third of Le plain, Le shunted
        by the eddy currents' R2, as `Motor::build` splits it); and the motional part, Bl^2 over the
        cone's mechanical impedance -- its mass, suspension and losses, and the air in the box behind
        it, its share of the box's spring, through the ports where there are any, or out of an open
        back's hole. `boardM`, the panels' thickness, sets the inside and the hole. The resonance in its box is the peak; the midrange's floor is about Re; the top
        rises with the coil. Small-signal: the motor's curves at rest. */
    inline std::complex<float> speakerImpedance (const DriverSpec& spec, const CabinetLayout& layout, bool backOff, float boardM,
                                                 float hz, const SpeakerShape& shape = {}) noexcept
    {
        using C = std::complex<float>;
        const auto w = 2.0f * juce::MathConstants<float>::pi * juce::jmax (1.0f, hz);
        const auto jw = C (0.0f, w);

        const auto le = spec.le * shape.inductanceScale();
        const auto plain = jw * (le / 3.0f);
        const auto r2 = 2.0f * juce::MathConstants<float>::pi * 1000.0f * le;
        const auto eddy = (jw * le * r2) / (C (r2, 0.0f) + jw * le);
        const auto electrical = C (spec.re, 0.0f) + plain + eddy;

        // The box behind one cone: its share of the air, a spring; in parallel, the ports' air, a mass
        // with the leak of its mouths (a Q of seven, the usual box), or the open back's hole, a mass
        // and what its mouth radiates -- the same hole the engine runs (`openBackHole`).
        constexpr auto rhoC2 = airDensity * speedOfSound * speedOfSound;
        const auto cones = (float) juce::jmax (1, layout.count);
        const auto spring = juce::jmax (1.0e-3f, layout.boxLitres * 0.001f) / cones / rhoC2;
        auto admittance = jw * spring;

        const auto compliance = spec.compliance() / shape.stiffnessScale();

        if (backOff)
        {
            // The hole's air and its mouth's radiation, shared among the cones as the spring is.
            const auto hole = openBackHole (layout.widthM, layout.heightM, layout.openBack, boardM);
            admittance += C (1.0f, 0.0f) / (hole.impedance (w) * cones);
        }
        else if (layout.portCount > 0)
        {
            auto conductance = 0.0f;

            for (int i = 0; i < layout.portCount; ++i)
                conductance += layout.ports[(size_t) i].areaM2() / juce::jmax (0.005f, portEffectiveLength (layout.ports[(size_t) i]));

            const auto mass = airDensity / juce::jmax (1.0e-6f, conductance) * cones;
            const auto tuning = 1.0f / std::sqrt (mass * spring);
            admittance += C (1.0f, 0.0f) / (jw * mass + C (tuning * mass / 7.0f, 0.0f));
        }

        const auto box = spec.sd * spec.sd / admittance;
        const auto mechanical = C (spec.mechanicalResistance() * shape.resistanceScale(), 0.0f) + jw * spec.mms
                              + C (1.0f, 0.0f) / (jw * compliance) + box;

        return electrical + spec.bl * spec.bl / mechanical;
    }
} // namespace Physics

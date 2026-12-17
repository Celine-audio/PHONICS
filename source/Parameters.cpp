#include "Parameters.h"

#include "dsp/CabinetSettings.h"
#include "physics/Physics.h"

namespace Parameters
{
    namespace
    {
        juce::NormalisableRange<float> frequencyRange (float low, float high, float centre)
        {
            juce::NormalisableRange<float> range { low, high };
            range.setSkewForCentre (centre);
            return range;
        }

        juce::AudioParameterFloatAttributes decibels()
        {
            return juce::AudioParameterFloatAttributes()
                .withLabel ("dB")
                .withStringFromValueFunction ([] (float v, int)
                {
                    return (v > 0.0f ? "+" : "") + juce::String (v, 1);
                })
                .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); });
        }

        juce::AudioParameterFloatAttributes panning()
        {
            return juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int)
                {
                    const auto amount = juce::roundToInt (std::abs (v) * 100.0f);

                    if (amount == 0)
                        return juce::String ("C");

                    return (v < 0.0f ? "L" : "R") + juce::String (amount);
                })
                .withValueFromStringFunction ([] (const juce::String& t)
                {
                    if (t.trim().equalsIgnoreCase ("C"))
                        return 0.0f;

                    const auto amount = t.retainCharacters ("0123456789.").getFloatValue() * 0.01f;
                    return (t.containsIgnoreCase ("L") || t.trimStart().startsWithChar ('-')) ? -amount : amount;
                });
        }

        auto boolParam (const char* id, const juce::String& name, bool defaultValue)
        {
            return std::make_unique<juce::AudioParameterBool> (
                juce::ParameterID { id, 1 }, name, defaultValue);
        }

        auto floatParam (const char* id, const juce::String& name,
                         juce::NormalisableRange<float> range, float defaultValue,
                         juce::AudioParameterFloatAttributes attributes = {})
        {
            return std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { id, 1 }, name, range, defaultValue, std::move (attributes));
        }
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        layout.add (boolParam (ParamID::bypass, "Bypass", false));

        layout.add (floatParam (ParamID::outputGain, "Output",
                                juce::NormalisableRange<float> { -12.0f, 12.0f, 0.1f },
                                0.0f, decibels()));

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { ParamID::routing, 1 }, "Routing",
            juce::StringArray { "Stereo", "Dual Mono" }, 0));

        {
            juce::StringArray choices;

            for (const auto* name : Physics::cabinetNames)
                choices.add (name);

            layout.add (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { ParamID::physCabinet, 1 }, "Cabinet", choices,
                ParamID::defaultCabinet));
        }

        {
            juce::StringArray choices;

            for (const auto* name : Physics::micNames)
                choices.add (name);

            layout.add (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { ParamID::physMic, 1 }, "Microphone", choices,
                ParamID::defaultMic));
        }

        // The box: which speaker is in it, what it is made of, and whether the back is
        // on. The names come from the same tables the model runs on, so a menu cannot
        // offer a speaker the physics has not been told about.
        {
            juce::StringArray choices;

            for (const auto& speaker : Physics::speakers)
                choices.add (speaker.name);

            layout.add (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { ParamID::physSpeaker, 1 }, "Speaker", choices,
                ParamID::defaultSpeaker));
        }

        // The ten-inch model, for a box of tens: every ten in it is this one.
        {
            juce::StringArray choices;

            for (const auto& speaker : Physics::tens)
                choices.add (speaker.name);

            layout.add (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { ParamID::physSpeaker10, 1 }, "Speaker 10\"", choices, 0));
        }

        {
            juce::StringArray choices;

            for (const auto& material : Physics::materials)
                choices.add (material.name);

            layout.add (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { ParamID::physMaterial, 1 }, "Cabinet Material", choices,
                ParamID::defaultMaterial));
        }

        layout.add (boolParam (ParamID::physBack, "Open Back", false));
        layout.add (boolParam (ParamID::physCustom, "Custom Cabinet", false));

        /** Centimetres, one decimal. The difference between two microphone positions on
            a cone is millimetres, and a readout that rounded it away would be a readout
            nobody could set anything by -- but the number itself is what the box is for,
            and the unit is on the parameter's label. */
        const auto centimetres = juce::AudioParameterFloatAttributes()
            .withLabel ("cm")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); })
            .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); });

        /** The one distance readout that carries its unit in the box: it is the only
            control on the page whose number is a physical measurement somebody could
            check against the room. */
        const auto distanceInCentimetres = juce::AudioParameterFloatAttributes()
            .withLabel ("cm")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " cm"; })
            .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); });

        const auto degrees = juce::AudioParameterFloatAttributes()
            .withLabel ("deg")
            .withStringFromValueFunction ([] (float v, int)
            {
                return (v > 0.0f ? "+" : "") + juce::String (v, 0) + juce::String::fromUTF8 ("\xc2\xb0");
            })
            .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); });

        const juce::NormalisableRange<float> proportionRange { 0.0f, 1.0f, 0.001f };

        const auto proportion = juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })
            .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() * 0.01f; });

        // What the control reads is the distance the microphone physically is from the
        // cone: baffle, grille cloth and all. The engine subtracts the cloth, because
        // the delay and the proximity effect both live between the cone and the capsule
        // -- but nobody setting up a microphone measures from the inside of a cabinet,
        // and a readout that did would be two centimetres wrong on every cabinet here.
        //
        // Three centimetres is the grille with a centimetre to spare; past thirty the
        // room control is the one doing the work. Skewed towards the close end, where
        // every decision is actually made.
        // Microphone 1's switch, on by default. Switched off, its close output is silent and the
        // room is unchanged: the room is fed by the cabinet, not by this microphone.
        layout.add (boolParam (ParamID::physMicOn1, "Mic 1 On", true));

        layout.add (floatParam (ParamID::physDistance, "Mic Distance",
                                frequencyRange (3.0f, 32.0f, 6.0f), 7.0f, distanceInCentimetres));

        // As far as the widest and the tallest baffles in the table reach, which is what
        // the face pane lets the capsule be dragged to: an 8x10 is 1.2 m tall with cones
        // at +-47 cm, and a range of +-30 left its top and bottom pairs out of reach --
        // and left changing to it snapping the capsule to somewhere that is not a cone.
        layout.add (floatParam (ParamID::physOffsetX, "Mic X",
                                juce::NormalisableRange<float> { -40.0f, 40.0f, 0.1f },
                                ParamID::defaultOffsetXCm, centimetres));

        layout.add (floatParam (ParamID::physOffsetY, "Mic Y",
                                juce::NormalisableRange<float> { -60.0f, 60.0f, 0.1f },
                                ParamID::defaultOffsetYCm, centimetres));

        // The aim: left or right across the baffle, and up or down. Two angles, because a
        // microphone tipped off a cone is tipped in whichever direction the stand allows.
        layout.add (floatParam (ParamID::physAngle, "Mic Angle",
                                juce::NormalisableRange<float> { -60.0f, 60.0f, 0.5f },
                                0.0f, degrees));
        layout.add (floatParam (ParamID::physAngleV, "Mic Angle V",
                                juce::NormalisableRange<float> { -60.0f, 60.0f, 0.5f },
                                0.0f, degrees));

        layout.add (floatParam (ParamID::physLevel1, "Mic 1 Level",
                                juce::NormalisableRange<float> { -30.0f, 6.0f, 0.1f },
                                0.0f, decibels()));
        layout.add (floatParam (ParamID::physPan1, "Mic 1 Pan",
                                juce::NormalisableRange<float> { -1.0f, 1.0f, 0.01f },
                                0.0f, panning()));
        layout.add (boolParam (ParamID::physInvert1, "Mic 1 Invert", false));
        layout.add (boolParam (ParamID::physMicRear1, "Mic 1 Rear", false));

        // Microphones 2 to 4. Off until they are turned on, and each one starts somewhere
        // useful on the cabinet: the second on the top right cone of a 4x12 at ten
        // centimetres, the third centred at twenty, the fourth on the bottom left at five.
        {
            struct Defaults { bool on; int model; float distance; float x; float y; };

            static constexpr std::array<Defaults, 3> defaults {{
                { false, 1, 10.0f,  18.5f,  18.5f },
                { false, 2, 20.0f,   0.0f,   0.0f },
                { false, 4,  5.0f, -18.5f, -18.5f }
            }};

            for (int slot = 1; slot < CabinetSettings::maxMics; ++slot)
            {
                const auto& ids = ParamID::mic[(size_t) slot];
                const auto& d = defaults[(size_t) slot - 1];
                const auto name = "Mic " + juce::String (slot + 1);

                layout.add (boolParam (ids.enabled, name + " On", d.on));

                {
                    juce::StringArray choices;

                    for (const auto* micName : Physics::micNames)
                        choices.add (micName);

                    layout.add (std::make_unique<juce::AudioParameterChoice> (
                        juce::ParameterID { ids.model, 1 }, name, choices, d.model));
                }

                layout.add (floatParam (ids.distance, name + " Distance",
                                        frequencyRange (3.0f, 32.0f, 6.0f), d.distance, distanceInCentimetres));

                layout.add (floatParam (ids.offsetX, name + " X",
                                        juce::NormalisableRange<float> { -40.0f, 40.0f, 0.1f },
                                        d.x, centimetres));

                layout.add (floatParam (ids.offsetY, name + " Y",
                                        juce::NormalisableRange<float> { -60.0f, 60.0f, 0.1f },
                                        d.y, centimetres));

                layout.add (floatParam (ids.angle, name + " Angle",
                                        juce::NormalisableRange<float> { -60.0f, 60.0f, 0.5f },
                                        0.0f, degrees));
                layout.add (floatParam (ids.angleV, name + " Angle V",
                                        juce::NormalisableRange<float> { -60.0f, 60.0f, 0.5f },
                                        0.0f, degrees));

                layout.add (floatParam (ids.level, name + " Level",
                                        juce::NormalisableRange<float> { -30.0f, 6.0f, 0.1f },
                                        0.0f, decibels()));

                layout.add (floatParam (ids.pan, name + " Pan",
                                        juce::NormalisableRange<float> { -1.0f, 1.0f, 0.01f },
                                        0.0f, panning()));

                layout.add (boolParam (ids.invert, name + " Invert", false));
                layout.add (boolParam (ids.rear, name + " Rear", false));
            }
        }

        // How hard the speaker is driven, the level held (`PhysicalCabinet::process`). Its top is
        // high because a cabinet's level of input is a mix's: -18 dBFS of guitar at nought is a
        // watt or two in the coil, and taking a 60 W twelve to its rating and past it is +24 to +30.
        layout.add (floatParam (ParamID::physDrive, "Speaker Drive",
                                juce::NormalisableRange<float> { -18.0f, 30.0f, 0.1f },
                                0.0f, decibels()));

        // The amplifier's output impedance, as shares of the speaker's nominal impedance
        // (`Physics::AmplifierShape`): the midband's -- nought a solid-state amp with plenty of
        // feedback, about one a valve amp with a little, two or three one with none -- and what a
        // resonance and a presence control add at the bottom and the top. Shown as percentages.
        const auto percent = juce::AudioParameterFloatAttributes {}
                                 .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; })
                                 .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.0f; });

        layout.add (floatParam (ParamID::physAmpImpedance, "Amp Output Impedance",
                                juce::NormalisableRange<float> { 0.0f, 3.0f, 0.01f }, 0.0f, percent));
        layout.add (floatParam (ParamID::physAmpResonance, "Amp Resonance",
                                juce::NormalisableRange<float> { 0.0f, 2.0f, 0.01f }, 0.0f, percent));
        layout.add (floatParam (ParamID::physAmpPresence, "Amp Presence",
                                juce::NormalisableRange<float> { 0.0f, 2.0f, 0.01f }, 0.0f, percent));

        layout.add (floatParam (ParamID::physRoomMix, "Room", proportionRange, 0.35f, proportion));
        layout.add (floatParam (ParamID::physRoomSize, "Room Size", proportionRange, 0.45f, proportion));
        layout.add (floatParam (ParamID::physRoomDamping, "Room Damping", proportionRange, 0.4f, proportion));

        // Where the cabinet stands in the room. A fraction of the free floor on each axis, so
        // it stays inside the room whatever size the room control makes it. Continuous.
        layout.add (floatParam (ParamID::physCabX, "Cabinet X",
                                proportionRange, 0.5f, proportion));
        layout.add (floatParam (ParamID::physCabY, "Cabinet Y",
                                proportionRange, 0.0f, proportion));
        layout.add (floatParam (ParamID::physCabAngle, "Cabinet Angle",
                                juce::NormalisableRange<float> { -90.0f, 90.0f, 0.5f }, 0.0f, degrees));
        layout.add (floatParam (ParamID::physCabTilt, "Cabinet Tilt",
                                juce::NormalisableRange<float> { 0.0f, Physics::maxTiltDegrees, 0.5f }, 0.0f, degrees));

        // Corner, Wall and Center are not a parameter: they are places the three controls above
        // are set to (PluginProcessor::applyPlacementPreset), and the page names the one the
        // cabinet stands at, or FREE.

        // The room microphones. A choice of one or a pair, and of the pattern they both have,
        // then where each one stands on the floor (defaults in Physics::defaultRoomMics).
        {
            juce::StringArray choices { "Mono", "Pair" };

            layout.add (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { ParamID::physRoomMicMode, 1 }, "Room Mics",
                choices, Physics::defaultRoomMicMode));
        }

        {
            juce::StringArray choices;

            for (const auto* name : Physics::roomMicPatternNames)
                choices.add (name);

            layout.add (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { ParamID::physRoomMicPattern, 1 }, "Room Mic Pattern",
                choices, Physics::defaultRoomMicPattern));
        }

        // The floor's fractions, to a ten-thousandth: a step of a thousandth is nearly five
        // millimetres on a floor five metres deep, and a session moved to its old place would
        // be out by that much.
        const juce::NormalisableRange<float> floorRange { 0.0f, 1.0f, 0.0001f };

        layout.add (floatParam (ParamID::physRoomMicX, "Room Mic X", floorRange,
                                Physics::defaultRoomMics[0].x, proportion));
        layout.add (floatParam (ParamID::physRoomMicY, "Room Mic Y", floorRange,
                                Physics::defaultRoomMics[0].y, proportion));
        layout.add (floatParam (ParamID::physRoomMic2X, "Room Mic 2 X", floorRange,
                                Physics::defaultRoomMics[1].x, proportion));
        layout.add (floatParam (ParamID::physRoomMic2Y, "Room Mic 2 Y", floorRange,
                                Physics::defaultRoomMics[1].y, proportion));

        return layout;
    }
}

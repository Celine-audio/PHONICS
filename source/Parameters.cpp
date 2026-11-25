#include "Parameters.h"

#include "dsp/PhysicsSpecs.h"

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

        layout.add (floatParam (ParamID::physAngle, "Mic Angle",
                                juce::NormalisableRange<float> { -60.0f, 60.0f, 0.5f },
                                0.0f, degrees));

        layout.add (floatParam (ParamID::physDrive, "Amp Drive",
                                juce::NormalisableRange<float> { -18.0f, 18.0f, 0.1f },
                                0.0f, decibels()));

        const juce::NormalisableRange<float> proportionRange { 0.0f, 1.0f, 0.001f };

        layout.add (floatParam (ParamID::physRoomMix, "Room", proportionRange, 0.35f, proportion));
        layout.add (floatParam (ParamID::physRoomSize, "Room Size", proportionRange, 0.45f, proportion));
        layout.add (floatParam (ParamID::physRoomDamping, "Room Damping", proportionRange, 0.4f, proportion));

        {
            juce::StringArray choices;

            for (const auto* name : Physics::placementNames)
                choices.add (name);

            layout.add (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { ParamID::physRoomPlacement, 1 }, "Cabinet Position",
                choices, 1));
        }

        return layout;
    }
}

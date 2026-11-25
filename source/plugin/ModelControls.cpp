#include "ModelControls.h"

#include "Parameters.h"

namespace
{
    std::atomic<float>* raw (juce::AudioProcessorValueTreeState& apvts, const char* id)
    {
        auto* value = apvts.getRawParameterValue (id);
        jassert (value != nullptr);
        return value;
    }

    /** The primary has no switch: its ID is null, and the pointer stays null. */
    std::atomic<float>* rawOrNull (juce::AudioProcessorValueTreeState& apvts, const char* id)
    {
        return id != nullptr ? raw (apvts, id) : nullptr;
    }
}

ModelControls::ModelControls (juce::AudioProcessorValueTreeState& apvts)
    : bypass (raw (apvts, ParamID::bypass)),
      outputGain (raw (apvts, ParamID::outputGain)),
      cabinet (raw (apvts, ParamID::physCabinet)),
      custom (raw (apvts, ParamID::physCustom)),
      speaker (raw (apvts, ParamID::physSpeaker)),
      back (raw (apvts, ParamID::physBack)),
      material (raw (apvts, ParamID::physMaterial)),
      drive (raw (apvts, ParamID::physDrive)),
      roomMix (raw (apvts, ParamID::physRoomMix)),
      roomSize (raw (apvts, ParamID::physRoomSize)),
      roomDamping (raw (apvts, ParamID::physRoomDamping)),
      cabX (raw (apvts, ParamID::physCabX)),
      cabY (raw (apvts, ParamID::physCabY)),
      cabAngle (raw (apvts, ParamID::physCabAngle))
{
    for (int slot = 0; slot < CabinetSettings::maxMics; ++slot)
    {
        const auto& ids = ParamID::mic[(size_t) slot];
        auto& controls = mics[(size_t) slot];

        controls.enabled = rawOrNull (apvts, ids.enabled);
        controls.model = raw (apvts, ids.model);
        controls.distance = raw (apvts, ids.distance);
        controls.offsetX = raw (apvts, ids.offsetX);
        controls.offsetY = raw (apvts, ids.offsetY);
        controls.angle = raw (apvts, ids.angle);
        controls.level = raw (apvts, ids.level);
        controls.invert = raw (apvts, ids.invert);
    }
}

CabinetSettings ModelControls::read() const noexcept
{
    CabinetSettings settings;
    settings.customLayout = customSelected();

    settings.cabinet = (int) cabinet->load();
    settings.speaker = (int) speaker->load();
    settings.material = (int) material->load();
    settings.openBack = back->load() > 0.5f;

    for (int slot = 0; slot < CabinetSettings::maxMics; ++slot)
    {
        const auto& controls = mics[(size_t) slot];
        auto& mic = settings.mics[(size_t) slot];

        mic.enabled = micEnabled (slot);
        mic.model = (int) controls.model->load();
        mic.distanceCm = controls.distance->load();
        mic.offsetXCm = controls.offsetX->load();
        mic.offsetYCm = controls.offsetY->load();
        mic.angleDegrees = controls.angle->load();
        mic.levelDb = controls.level->load();
        mic.invert = controls.invert->load() > 0.5f;
    }

    settings.driveDb = drive->load();
    settings.roomMix = roomMix->load();
    settings.roomSize = roomSize->load();
    settings.roomDamping = roomDamping->load();
    settings.cabX = cabX->load();
    settings.cabY = cabY->load();
    settings.cabAngleDegrees = cabAngle->load();

    return settings;
}

void setParameterAsGesture (juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
{
    if (auto* parameter = apvts.getParameter (id))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        parameter->endChangeGesture();
    }
}

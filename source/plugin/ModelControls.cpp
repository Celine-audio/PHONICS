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
}

ModelControls::ModelControls (juce::AudioProcessorValueTreeState& apvts)
    : bypass (raw (apvts, ParamID::bypass)),
      outputGain (raw (apvts, ParamID::outputGain)),
      cabinet (raw (apvts, ParamID::physCabinet)),
      custom (raw (apvts, ParamID::physCustom)),
      mic (raw (apvts, ParamID::physMic)),
      speaker (raw (apvts, ParamID::physSpeaker)),
      back (raw (apvts, ParamID::physBack)),
      material (raw (apvts, ParamID::physMaterial)),
      distance (raw (apvts, ParamID::physDistance)),
      offsetX (raw (apvts, ParamID::physOffsetX)),
      offsetY (raw (apvts, ParamID::physOffsetY)),
      angle (raw (apvts, ParamID::physAngle)),
      drive (raw (apvts, ParamID::physDrive)),
      roomMix (raw (apvts, ParamID::physRoomMix)),
      roomSize (raw (apvts, ParamID::physRoomSize)),
      roomDamping (raw (apvts, ParamID::physRoomDamping)),
      placement (raw (apvts, ParamID::physRoomPlacement))
{
}

CabinetSettings ModelControls::read() const noexcept
{
    CabinetSettings settings;
    settings.customLayout = customSelected();

    settings.cabinet = (int) cabinet->load();
    settings.mic = (int) mic->load();
    settings.speaker = (int) speaker->load();
    settings.material = (int) material->load();
    settings.openBack = back->load() > 0.5f;

    settings.distanceCm = distance->load();
    settings.offsetXCm = offsetX->load();
    settings.offsetYCm = offsetY->load();
    settings.angleDegrees = angle->load();
    settings.driveDb = drive->load();
    settings.roomMix = roomMix->load();
    settings.roomSize = roomSize->load();
    settings.roomDamping = roomDamping->load();
    settings.roomPlacement = (int) placement->load();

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

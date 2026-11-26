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
      speaker (raw (apvts, ParamID::physSpeaker)),
      speaker10 (raw (apvts, ParamID::physSpeaker10)),
      back (raw (apvts, ParamID::physBack)),
      material (raw (apvts, ParamID::physMaterial)),
      drive (raw (apvts, ParamID::physDrive)),
      ampImpedance (raw (apvts, ParamID::physAmpImpedance)),
      ampResonance (raw (apvts, ParamID::physAmpResonance)),
      ampPresence (raw (apvts, ParamID::physAmpPresence)),
      speakerResonance (raw (apvts, ParamID::physSpeakerResonance)),
      speakerPeak (raw (apvts, ParamID::physSpeakerPeak)),
      speakerCoil (raw (apvts, ParamID::physSpeakerCoil)),
      roomMix (raw (apvts, ParamID::physRoomMix)),
      roomSize (raw (apvts, ParamID::physRoomSize)),
      roomDamping (raw (apvts, ParamID::physRoomDamping)),
      cabX (raw (apvts, ParamID::physCabX)),
      cabY (raw (apvts, ParamID::physCabY)),
      cabAngle (raw (apvts, ParamID::physCabAngle)),
      cabTilt (raw (apvts, ParamID::physCabTilt)),
      roomMicMode (raw (apvts, ParamID::physRoomMicMode)),
      roomMicPattern (raw (apvts, ParamID::physRoomMicPattern)),
      roomMicX (raw (apvts, ParamID::physRoomMicX)),
      roomMicY (raw (apvts, ParamID::physRoomMicY)),
      roomMic2X (raw (apvts, ParamID::physRoomMic2X)),
      roomMic2Y (raw (apvts, ParamID::physRoomMic2Y))
{
    for (int slot = 0; slot < CabinetSettings::maxMics; ++slot)
    {
        const auto& ids = ParamID::mic[(size_t) slot];
        auto& controls = mics[(size_t) slot];

        controls.enabled = raw (apvts, ids.enabled);
        controls.model = raw (apvts, ids.model);
        controls.distance = raw (apvts, ids.distance);
        controls.offsetX = raw (apvts, ids.offsetX);
        controls.offsetY = raw (apvts, ids.offsetY);
        controls.angle = raw (apvts, ids.angle);
        controls.angleV = raw (apvts, ids.angleV);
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
    settings.speaker10 = (int) speaker10->load();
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
        mic.elevationDegrees = controls.angleV->load();
        mic.levelDb = controls.level->load();
        mic.invert = controls.invert->load() > 0.5f;
    }

    settings.driveDb = drive->load();
    settings.ampImpedance = ampImpedance->load();
    settings.ampResonance = ampResonance->load();
    settings.ampPresence = ampPresence->load();
    settings.speakerResonance = speakerResonance->load();
    settings.speakerPeak = speakerPeak->load();
    settings.speakerCoil = speakerCoil->load();
    settings.roomMix = roomMix->load();
    settings.roomSize = roomSize->load();
    settings.roomDamping = roomDamping->load();
    settings.cabX = cabX->load();
    settings.cabY = cabY->load();
    settings.cabAngleDegrees = cabAngle->load();
    settings.cabTiltDegrees = cabTilt->load();

    settings.roomMicMode = (int) roomMicMode->load();
    settings.roomMicPattern = (int) roomMicPattern->load();
    settings.roomMics[0] = { roomMicX->load(), roomMicY->load() };
    settings.roomMics[1] = { roomMic2X->load(), roomMic2Y->load() };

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

#pragma once
#include "public.sdk/source/vst/vsteditcontroller.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace PolyGlide {

static const Steinberg::FUID PluginProcessorUID(0x71839210, 0x11AB4902, 0x93201948, 0x58291039);
static const Steinberg::FUID PluginControllerUID(0x82910394, 0x22BC5013, 0xA4312059, 0x69302140);

static constexpr size_t kWavetableSize = 2048;

enum ParamIDs : Steinberg::Vst::ParamID {
    kMasterVolId = 0,
    kMasterGlideId,
    kGlideModeId,

    // Osc 1
    kOsc1OnId,
    kOsc1WaveId,
    kOsc1VolId,
    kOsc1TuneId,
    kOsc1AipsId,

    // Osc 2
    kOsc2OnId,
    kOsc2WaveId,
    kOsc2VolId,
    kOsc2TuneId,
    kOsc2AipsId,

    // Aux Generators (Ring & Noise)
    kRingOnId,
    kRingVolId,
    kNoiseOnId,
    kNoiseVolId,

    // Pitch Env & Pitch LFO
    kPitchEnvAmtId,
    kPitchEnvDecId,
    kPitchLfoRateId,
    kPitchLfoAmtId,

    // Filter 1
    kF1OnId,
    kF1TypeId,
    kF1CutoffId,
    kF1ResoId,
    kF1EnvAmtId,

    // Filter 2
    kF2OnId,
    kF2TypeId,
    kF2CutoffId,
    kF2ResoId,
    kF2RouteF1Id,

    // Filter 3
    kF3OnId,
    kF3TypeId,
    kF3CutoffId,
    kF3ResoId,
    kF3RouteF2Id,

    // Filter Envelope & Filter LFO
    kFiltAttackId,
    kFiltDecayId,
    kFiltSustainId,
    kFiltReleaseId,
    kFiltLfoRateId,
    kFiltLfoAmtId,

    // Amp Envelope
    kAmpAttackId,
    kAmpDecayId,
    kAmpSustainId,
    kAmpReleaseId,

    // Distortion & Delay
    kDistOnId,
    kDistDriveId,
    kFxDelayId,

    kNumParams
};

// Logarithmic Frequency Parameter (20 Hz to 20,000 Hz)
class LogFreqParameter : public Steinberg::Vst::RangeParameter {
public:
    LogFreqParameter(const Steinberg::Vst::TChar* title, Steinberg::Vst::ParamID tag, double defaultPlain)
        : RangeParameter(title, tag, STR16("Hz"), 20.0, 20000.0, defaultPlain) {}

    Steinberg::Vst::ParamValue toPlain(Steinberg::Vst::ParamValue norm) const SMTG_OVERRIDE {
        return 20.0 * std::pow(1000.0, std::max(0.0, std::min(1.0, norm)));
    }

    Steinberg::Vst::ParamValue toNormalized(Steinberg::Vst::ParamValue plain) const SMTG_OVERRIDE {
        double clamped = std::max(20.0, std::min(20000.0, plain));
        return std::log(clamped / 20.0) / std::log(1000.0);
    }
};

class PluginController : public Steinberg::Vst::EditController {
public:
    static Steinberg::FUnknown* createInstance(void*) { return (Steinberg::Vst::IEditController*)new PluginController(); }
    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setComponentState(Steinberg::IBStream* state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API getParamStringByValue(Steinberg::Vst::ParamID tag, Steinberg::Vst::ParamValue valueNormalized, Steinberg::Vst::String128 string) SMTG_OVERRIDE;
    Steinberg::IPlugView* PLUGIN_API createView(Steinberg::FIDString name) SMTG_OVERRIDE;

    bool loadWavetableFromFile(int oscIndex, const std::string& filePath);
    void sendWavetableToProcessor(int oscIndex);

    bool hasCustomWave[2] = { false, false };
    std::string customWaveName[2] = { "", "" };
    std::array<float, kWavetableSize> customWaveData[2]{};
    std::string currentPresetName = "LOAD PRESET";
};

} // namespace PolyGlide

#include "PluginController.h"
#include "PluginEditor.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ustring.h"
#include "public.sdk/source/vst/vstparameters.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace PolyGlide {

static void addWaveListParameter(Steinberg::Vst::ParameterContainer& params, const Steinberg::Vst::TChar* title, Steinberg::Vst::ParamID id, int defaultIdx) {
    auto* list = new Steinberg::Vst::StringListParameter(title, id);
    list->appendString(STR16("Saw-Straight"));
    list->appendString(STR16("Saw-Sharp"));
    list->appendString(STR16("Sine-Pure"));
    list->appendString(STR16("Sine-Octaved"));
    list->appendString(STR16("Triangle-Pure"));
    list->appendString(STR16("Saturated Sine"));
    list->appendString(STR16("Block-12"));
    list->appendString(STR16("Block-25"));
    list->appendString(STR16("Block-50"));
    list->appendString(STR16("Decaying Square"));
    list->appendString(STR16("AKWF_1201"));
    list->appendString(STR16("Custom WAV"));
    list->setNormalized(list->toNormalized(defaultIdx));
    params.addParameter(list);
}

static void addFilterTypeParameter(Steinberg::Vst::ParameterContainer& params, const Steinberg::Vst::TChar* title, Steinberg::Vst::ParamID id, int defaultIdx) {
    auto* list = new Steinberg::Vst::StringListParameter(title, id);
    list->appendString(STR16("Lowpass"));
    list->appendString(STR16("Highpass"));
    list->appendString(STR16("Bandpass"));
    list->setNormalized(list->toNormalized(defaultIdx));
    params.addParameter(list);
}

Steinberg::tresult PLUGIN_API PluginController::initialize(Steinberg::FUnknown* context) {
    if (EditController::initialize(context) != Steinberg::kResultOk)
        return Steinberg::kResultFalse;

    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Master Vol"), kMasterVolId, STR16("dB"), -60.0, 6.0, -4.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Master Glide"), kMasterGlideId, STR16("ms"), 0.0, 2000.0, 450.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Poly Glide On"), kGlideModeId, STR16(""), 0, 1, 1, 1));

    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Osc 1 On"), kOsc1OnId, STR16(""), 0, 1, 1, 1));
    addWaveListParameter(parameters, STR16("Osc 1 Wave"), kOsc1WaveId, 1);
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Osc 1 Vol"), kOsc1VolId, STR16(""), 0.0, 1.0, 0.75));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Osc 1 Fine"), kOsc1TuneId, STR16("ct"), -100.0, 100.0, -6.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Osc 1 AIPS"), kOsc1AipsId, STR16(""), 0.0, 1.0, 0.15));

    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Osc 2 On"), kOsc2OnId, STR16(""), 0, 1, 1, 1));
    addWaveListParameter(parameters, STR16("Osc 2 Wave"), kOsc2WaveId, 1);
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Osc 2 Vol"), kOsc2VolId, STR16(""), 0.0, 1.0, 0.70));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Osc 2 Fine"), kOsc2TuneId, STR16("ct"), -100.0, 100.0, 6.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Osc 2 AIPS"), kOsc2AipsId, STR16(""), 0.0, 1.0, 0.10));

    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Ring On"), kRingOnId, STR16(""), 0, 1, 0, 1));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Ring Vol"), kRingVolId, STR16(""), 0.0, 1.0, 0.25));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Noise On"), kNoiseOnId, STR16(""), 0, 1, 1, 1));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Noise Vol"), kNoiseVolId, STR16(""), 0.0, 1.0, 0.04));

    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Pitch Env Amt"), kPitchEnvAmtId, STR16("st"), -24.0, 24.0, 0.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Pitch Env Dec"), kPitchEnvDecId, STR16("ms"), 10.0, 2000.0, 250.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Pitch LFO Rate"), kPitchLfoRateId, STR16("Hz"), 0.1, 20.0, 4.5));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Pitch LFO Amt"), kPitchLfoAmtId, STR16("ct"), 0.0, 100.0, 8.0));

    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("F1 On"), kF1OnId, STR16(""), 0, 1, 1, 1));
    addFilterTypeParameter(parameters, STR16("F1 Type"), kF1TypeId, 0);
    parameters.addParameter(new LogFreqParameter(STR16("F1 Cutoff"), kF1CutoffId, 1800.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("F1 Reso"), kF1ResoId, STR16("Q"), 0.5, 9.9, 2.1));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("F1 Env Amt"), kF1EnvAmtId, STR16(""), 0.0, 4.0, 1.6));

    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("F2 On"), kF2OnId, STR16(""), 0, 1, 1, 1));
    addFilterTypeParameter(parameters, STR16("F2 Type"), kF2TypeId, 2);
    parameters.addParameter(new LogFreqParameter(STR16("F2 Cutoff"), kF2CutoffId, 2600.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("F2 Reso"), kF2ResoId, STR16("Q"), 0.5, 9.9, 1.5));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("F2 Serial F1"), kF2RouteF1Id, STR16(""), 0, 1, 0, 1));

    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("F3 On"), kF3OnId, STR16(""), 0, 1, 0, 1));
    addFilterTypeParameter(parameters, STR16("F3 Type"), kF3TypeId, 1);
    parameters.addParameter(new LogFreqParameter(STR16("F3 Cutoff"), kF3CutoffId, 650.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("F3 Reso"), kF3ResoId, STR16("Q"), 0.5, 9.9, 1.2));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("F3 Serial F2"), kF3RouteF2Id, STR16(""), 0, 1, 0, 1));

    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Filt Attack"), kFiltAttackId, STR16("ms"), 1.0, 3000.0, 220.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Filt Decay"), kFiltDecayId, STR16("ms"), 1.0, 3000.0, 850.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Filt Sustain"), kFiltSustainId, STR16(""), 0.0, 1.0, 0.45));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Filt Release"), kFiltReleaseId, STR16("ms"), 1.0, 5000.0, 900.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Filt LFO Rate"), kFiltLfoRateId, STR16("Hz"), 0.1, 20.0, 1.2));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Filt LFO Amt"), kFiltLfoAmtId, STR16(""), 0.0, 1.0, 0.15));

    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Amp Attack"), kAmpAttackId, STR16("ms"), 1.0, 3000.0, 180.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Amp Decay"), kAmpDecayId, STR16("ms"), 1.0, 3000.0, 600.0));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Amp Sustain"), kAmpSustainId, STR16(""), 0.0, 1.0, 0.85));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Amp Release"), kAmpReleaseId, STR16("ms"), 1.0, 5000.0, 850.0));

    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Dist On"), kDistOnId, STR16(""), 0, 1, 0, 1));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("Dist Drive"), kDistDriveId, STR16(""), 0.0, 1.0, 0.25));
    parameters.addParameter(new Steinberg::Vst::RangeParameter(STR16("FX Delay"), kFxDelayId, STR16(""), 0.0, 1.0, 0.25));

    return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API PluginController::getParamStringByValue(Steinberg::Vst::ParamID tag, Steinberg::Vst::ParamValue valueNormalized, Steinberg::Vst::String128 string) {
    if (tag == kOsc1WaveId && std::round(valueNormalized * 11.0) >= 11 && hasCustomWave[0] && !customWaveName[0].empty()) {
        Steinberg::UString(string, 128).fromAscii(customWaveName[0].c_str());
        return Steinberg::kResultOk;
    }
    if (tag == kOsc2WaveId && std::round(valueNormalized * 11.0) >= 11 && hasCustomWave[1] && !customWaveName[1].empty()) {
        Steinberg::UString(string, 128).fromAscii(customWaveName[1].c_str());
        return Steinberg::kResultOk;
    }

    Steinberg::Vst::Parameter* param = getParameterObject(tag);
    if (param && param->getInfo().stepCount == 0) {
        double plain = param->toPlain(valueNormalized);
        char buf[32] = "";
        if (std::abs(plain) >= 100.0) {
            std::snprintf(buf, sizeof(buf), "%.0f", plain);
        } else if (std::abs(plain) >= 10.0) {
            std::snprintf(buf, sizeof(buf), "%.1f", plain);
        } else {
            std::snprintf(buf, sizeof(buf), "%.2f", plain);
        }
        Steinberg::UString(string, 128).fromAscii(buf);
        return Steinberg::kResultOk;
    }

    return EditController::getParamStringByValue(tag, valueNormalized, string);
}
bool PluginController::loadWavetableFromFile(int oscIndex, const std::string& filePath) {
    if (oscIndex < 0 || oscIndex > 1) return false;
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) return false;

    char riff[4];
    file.read(riff, 4);
    if (std::strncmp(riff, "RIFF", 4) != 0) return false;
    file.seekg(4, std::ios::cur);
    char wave[4];
    file.read(wave, 4);
    if (std::strncmp(wave, "WAVE", 4) != 0) return false;

    uint16_t audioFormat = 1, numChannels = 1, bitsPerSample = 16;
    std::vector<float> rawSamples;

    while (file.good() && !file.eof()) {
        char chunkId[4] = {};
        uint32_t chunkSize = 0;
        file.read(chunkId, 4);
        if (!file.read(reinterpret_cast<char*>(&chunkSize), 4)) break;

        if (std::strncmp(chunkId, "fmt ", 4) == 0) {
            uint32_t sampleRate = 0, byteRate = 0;
            uint16_t blockAlign = 0;
            file.read(reinterpret_cast<char*>(&audioFormat), 2);
            file.read(reinterpret_cast<char*>(&numChannels), 2);
            file.read(reinterpret_cast<char*>(&sampleRate), 4);
            file.read(reinterpret_cast<char*>(&byteRate), 4);
            file.read(reinterpret_cast<char*>(&blockAlign), 2);
            file.read(reinterpret_cast<char*>(&bitsPerSample), 2);
            if (chunkSize > 16) file.seekg(chunkSize - 16, std::ios::cur);
        } else if (std::strncmp(chunkId, "data", 4) == 0) {
            size_t bytesPerSample = bitsPerSample / 8;
            if (bytesPerSample == 0 || numChannels == 0) break;
            size_t totalFrames = chunkSize / (bytesPerSample * numChannels);
            rawSamples.reserve(totalFrames);

            for (size_t i = 0; i < totalFrames; ++i) {
                float sampleVal = 0.0f;
                for (uint16_t ch = 0; ch < numChannels; ++ch) {
                    float chVal = 0.0f;
                    if (audioFormat == 3 && bitsPerSample == 32) {
                        file.read(reinterpret_cast<char*>(&chVal), 4);
                    } else if (bitsPerSample == 16) {
                        int16_t s16 = 0;
                        file.read(reinterpret_cast<char*>(&s16), 2);
                        chVal = s16 / 32768.0f;
                    } else if (bitsPerSample == 24) {
                        uint8_t b[3] = {};
                        file.read(reinterpret_cast<char*>(b), 3);
                        int32_t s24 = (b[0] << 8) | (b[1] << 16) | (static_cast<int8_t>(b[2]) << 24);
                        chVal = s24 / 2147483648.0f;
                    } else if (bitsPerSample == 32) {
                        int32_t s32 = 0;
                        file.read(reinterpret_cast<char*>(&s32), 4);
                        chVal = s32 / 2147483648.0f;
                    } else {
                        uint8_t u8 = 128;
                        file.read(reinterpret_cast<char*>(&u8), 1);
                        chVal = (u8 - 128) / 128.0f;
                    }
                    if (ch == 0) sampleVal = chVal;
                }
                rawSamples.push_back(sampleVal);
            }
            break;
        } else {
            file.seekg(chunkSize, std::ios::cur);
        }
    }

    if (rawSamples.size() < 8) return false;

    float maxPeak = 0.0001f;
    for (float s : rawSamples) maxPeak = std::max(maxPeak, std::abs(s));

    for (size_t i = 0; i < kWavetableSize; ++i) {
        double pos = (static_cast<double>(i) / kWavetableSize) * rawSamples.size();
        size_t idx0 = static_cast<size_t>(pos) % rawSamples.size();
        size_t idx1 = (idx0 + 1) % rawSamples.size();
        float frac = static_cast<float>(pos - std::floor(pos));
        float interp = rawSamples[idx0] * (1.0f - frac) + rawSamples[idx1] * frac;
        customWaveData[oscIndex][i] = interp / maxPeak;
    }

    size_t slash = filePath.find_last_of("\\/");
    std::string base = (slash != std::string::npos) ? filePath.substr(slash + 1) : filePath;
    size_t dot = base.find_last_of('.');
    if (dot != std::string::npos) base = base.substr(0, dot);
    if (base.size() > 14) base = base.substr(0, 14);

    hasCustomWave[oscIndex] = true;
    customWaveName[oscIndex] = base;

    sendWavetableToProcessor(oscIndex);
    return true;
}

void PluginController::sendWavetableToProcessor(int oscIndex) {
    if (auto* msg = allocateMessage()) {
        msg->setMessageID(oscIndex == 0 ? "CustomWave1" : "CustomWave2");
        msg->getAttributes()->setBinary("data", customWaveData[oscIndex].data(), sizeof(float) * kWavetableSize);
        sendMessage(msg);
        msg->release();
    }
}

Steinberg::tresult PLUGIN_API PluginController::setComponentState(Steinberg::IBStream* state) {
    if (!state) return Steinberg::kResultFalse;
    float savedNormValues[kNumParams] = {};
    Steinberg::int32 numBytesRead = 0;
    if (state->read(savedNormValues, sizeof(savedNormValues), &numBytesRead) == Steinberg::kResultOk &&
        numBytesRead == sizeof(savedNormValues)) {
        for (int i = 0; i < kNumParams; ++i) {
            setParamNormalized(static_cast<Steinberg::Vst::ParamID>(i), savedNormValues[i]);
        }
        uint8_t flags[2] = {};
        if (state->read(flags, 2, &numBytesRead) == Steinberg::kResultOk && numBytesRead == 2) {
            for (int osc = 0; osc < 2; ++osc) {
                if (flags[osc] == 1) {
                    state->read(customWaveData[osc].data(), sizeof(float) * kWavetableSize, &numBytesRead);
                    hasCustomWave[osc] = true;
                    customWaveName[osc] = (osc == 0) ? "Loaded WAV 1" : "Loaded WAV 2";
                    sendWavetableToProcessor(osc);
                }
            }
        }
    }
    return Steinberg::kResultOk;
}

Steinberg::IPlugView* PLUGIN_API PluginController::createView(Steinberg::FIDString name) {
    if (Steinberg::FIDStringsEqual(name, Steinberg::Vst::ViewType::kEditor)) {
        return new PolyGlideEditor(this);
    }
    return nullptr;
}

} // namespace PolyGlide

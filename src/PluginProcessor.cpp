#include "PluginProcessor.h"
#include <cstring>
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"

namespace PolyGlide {

PluginProcessor::PluginProcessor() {
    setControllerClass(PluginControllerUID);
    delayBufferL.resize(96000, 0.0f);
    delayBufferR.resize(96000, 0.0f);
}

Steinberg::tresult PLUGIN_API PluginProcessor::initialize(Steinberg::FUnknown* context) {
    if (AudioEffect::initialize(context) != Steinberg::kResultOk)
        return Steinberg::kResultFalse;

    addAudioOutput(STR16("Stereo Out"), Steinberg::Vst::SpeakerArr::kStereo);
    addEventInput(STR16("MIDI In"), 1);

    return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API PluginProcessor::setBusArrangements(Steinberg::Vst::SpeakerArrangement* inputs, Steinberg::int32 numIns,
                                                                 Steinberg::Vst::SpeakerArrangement* outputs, Steinberg::int32 numOuts) {
    if (numIns == 0 && numOuts == 1 && outputs[0] == Steinberg::Vst::SpeakerArr::kStereo)
        return AudioEffect::setBusArrangements(inputs, numIns, outputs, numOuts);
    return Steinberg::kResultFalse;
}

Steinberg::tresult PLUGIN_API PluginProcessor::setupProcessing(Steinberg::Vst::ProcessSetup& setup) {
    for (auto& v : voices) {
        v.ampEnv.set(pAmpAttack, pAmpDecay, pAmpSustain, pAmpRelease);
        v.filtEnv.set(pFiltAttack, pFiltDecay, pFiltSustain, pFiltRelease);
        v.pitchEnv.set(1.0f, pPitchEnvDec, 0.0f, 50.0f);
    }
    return AudioEffect::setupProcessing(setup);
}

float PluginProcessor::nextNoise() {
    noiseSeed = noiseSeed * 196314165 + 907633515;
    return (static_cast<int32_t>(noiseSeed) / 2147483648.0f);
}

// PolyBLEP residual for anti-aliased sawtooth and pulse edges
float PluginProcessor::polyBlep(float t, float dt) {
    if (dt <= 0.0f) return 0.0f;
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    } else if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

float PluginProcessor::generateWave(float p, float dt, int type, float aips, int oscIndex) {
    if (aips > 0.001f) {
        p += std::sin(p * 6.2831853f) * (aips * 0.22f);
        p -= std::floor(p);
    }

    if (type == 11 && oscIndex >= 0 && oscIndex <= 1 && hasCustomTable[oscIndex]) {
        float pos = p * static_cast<float>(kWavetableSize);
        size_t idx0 = static_cast<size_t>(pos) % kWavetableSize;
        size_t idx1 = (idx0 + 1) % kWavetableSize;
        float frac = pos - std::floor(pos);
        return customWaveTable[oscIndex][idx0] * (1.0f - frac) + customWaveTable[oscIndex][idx1] * frac;
    }

    auto polyPulse = [&](float pw) {
        float val = (p < pw) ? 1.0f : -1.0f;
        val += polyBlep(p, dt);
        float p2 = p - pw;
        if (p2 < 0.0f) p2 += 1.0f;
        val -= polyBlep(p2, dt);
        return val * 0.85f;
    };

    switch (type) {
        case 0: {
            float saw = 2.0f * p - 1.0f;
            saw -= polyBlep(p, dt);
            return saw * 0.85f;
        }
        case 1: {
            float saw = (2.0f * p - 1.0f) - polyBlep(p, dt);
            return (saw * 0.78f) + std::sin(p * 12.56637f) * 0.18f;
        }
        case 2: return std::sin(p * 6.2831853f);
        case 3: return std::sin(p * 6.2831853f) * 0.72f + std::sin(p * 12.56637f) * 0.35f;
        case 4: return 4.0f * std::abs(p - 0.5f) - 1.0f;
        case 5: return std::tanh(std::sin(p * 6.2831853f) * 2.2f);
        case 6: return polyPulse(0.125f);
        case 7: return polyPulse(0.25f);
        case 8: return polyPulse(0.50f);
        case 9: return polyPulse(0.50f) * (1.0f - 0.6f * p);
        case 10: {
            return std::sin(p * 6.2831853f) * 0.55f + std::sin(p * 12.56637f) * 0.45f;
        }
        default: return std::sin(p * 6.2831853f);
    }
}

void PluginProcessor::applyNormalizedParam(Steinberg::Vst::ParamID id, double value) {
    if (id < kNumParams) normState[id] = static_cast<float>(value);
    float v = static_cast<float>(value);

    auto normToLogFreq = [](float n) {
        return 20.0f * std::pow(1000.0f, std::max(0.0f, std::min(1.0f, n)));
    };

    switch (id) {
        case kMasterVolId: {
            float dB = -60.0f + v * 66.0f;
            pMasterVol = (dB <= -59.9f) ? 0.0f : std::pow(10.0f, dB / 20.0f);
            break;
        }
        case kMasterGlideId:  pMasterGlide = v * 2000.0f; break;
        case kGlideModeId:    pPolyGlideOn = v >= 0.5f; break;
        case kOsc1OnId:       pOsc1On = v >= 0.5f; break;
        case kOsc1WaveId:     pOsc1Wave = static_cast<int>(std::round(v * 11.0f)); break;
        case kOsc1VolId:      pOsc1Vol = v; break;
        case kOsc1TuneId:     pOsc1Tune = -100.0f + v * 200.0f; break;
        case kOsc1AipsId:     pOsc1Aips = v; break;
        case kOsc2OnId:       pOsc2On = v >= 0.5f; break;
        case kOsc2WaveId:     pOsc2Wave = static_cast<int>(std::round(v * 11.0f)); break;
        case kOsc2VolId:      pOsc2Vol = v; break;
        case kOsc2TuneId:     pOsc2Tune = -100.0f + v * 200.0f; break;
        case kOsc2AipsId:     pOsc2Aips = v; break;
        case kRingOnId:       pRingOn = v >= 0.5f; break;
        case kRingVolId:      pRingVol = v; break;
        case kNoiseOnId:      pNoiseOn = v >= 0.5f; break;
        case kNoiseVolId:     pNoiseVol = v; break;
        case kPitchEnvAmtId:  pPitchEnvAmt = -24.0f + v * 48.0f; break;
        case kPitchEnvDecId:  pPitchEnvDec = 10.0f + v * 1990.0f; break;
        case kPitchLfoRateId: pPitchLfoRate = 0.1f + v * 19.9f; break;
        case kPitchLfoAmtId:  pPitchLfoAmt = v * 100.0f; break;
        case kF1OnId:         pF1On = v >= 0.5f; break;
        case kF1TypeId:       pF1Type = static_cast<int>(std::round(v * 2.0f)); break;
        case kF1CutoffId:     pF1Cutoff = normToLogFreq(v); break;
        case kF1ResoId:       pF1Reso = 0.5f + v * 9.4f; break;
        case kF1EnvAmtId:     pF1EnvAmt = v * 4.0f; break;
        case kF2OnId:         pF2On = v >= 0.5f; break;
        case kF2TypeId:       pF2Type = static_cast<int>(std::round(v * 2.0f)); break;
        case kF2CutoffId:     pF2Cutoff = normToLogFreq(v); break;
        case kF2ResoId:       pF2Reso = 0.5f + v * 9.4f; break;
        case kF2RouteF1Id:    pF2RouteF1 = v >= 0.5f; break;
        case kF3OnId:         pF3On = v >= 0.5f; break;
        case kF3TypeId:       pF3Type = static_cast<int>(std::round(v * 2.0f)); break;
        case kF3CutoffId:     pF3Cutoff = normToLogFreq(v); break;
        case kF3ResoId:       pF3Reso = 0.5f + v * 9.4f; break;
        case kF3RouteF2Id:    pF3RouteF2 = v >= 0.5f; break;
        case kFiltAttackId:   pFiltAttack = 1.0f + v * 2999.0f; break;
        case kFiltDecayId:    pFiltDecay = 1.0f + v * 2999.0f; break;
        case kFiltSustainId:  pFiltSustain = v; break;
        case kFiltReleaseId:  pFiltRelease = 1.0f + v * 4999.0f; break;
        case kFiltLfoRateId:  pFiltLfoRate = 0.1f + v * 19.9f; break;
        case kFiltLfoAmtId:   pFiltLfoAmt = v; break;
        case kAmpAttackId:    pAmpAttack = 1.0f + v * 2999.0f; break;
        case kAmpDecayId:     pAmpDecay = 1.0f + v * 2999.0f; break;
        case kAmpSustainId:   pAmpSustain = v; break;
        case kAmpReleaseId:   pAmpRelease = 1.0f + v * 4999.0f; break;
        case kDistOnId:       pDistOn = v >= 0.5f; break;
        case kDistDriveId:    pDistDrive = v; break;
        case kFxDelayId:      pFxDelay = v; break;
    }
}

Steinberg::tresult PLUGIN_API PluginProcessor::process(Steinberg::Vst::ProcessData& data) {
    if (data.inputParameterChanges) {
        Steinberg::int32 numParamsChanged = data.inputParameterChanges->getParameterCount();
        for (Steinberg::int32 i = 0; i < numParamsChanged; ++i) {
            Steinberg::Vst::IParamValueQueue* paramQueue = data.inputParameterChanges->getParameterData(i);
            if (paramQueue) {
                Steinberg::Vst::ParamValue value;
                Steinberg::int32 sampleOffset;
                Steinberg::int32 numPoints = paramQueue->getPointCount();
                if (paramQueue->getPoint(numPoints - 1, sampleOffset, value) == Steinberg::kResultTrue) {
                    applyNormalizedParam(paramQueue->getParameterId(), value);
                }
            }
        }
    }

    if (data.inputEvents) {
        Steinberg::int32 numEvents = data.inputEvents->getEventCount();
        for (Steinberg::int32 e = 0; e < numEvents; ++e) {
            Steinberg::Vst::Event event;
            if (data.inputEvents->getEvent(e, event) == Steinberg::kResultOk) {
                if (event.type == Steinberg::Vst::Event::kNoteOnEvent && event.noteOn.velocity > 0.0f) {
                    int heldCount = 0;
                    for (const auto& v : voices) {
                        if (v.active && v.held) heldCount++;
                    }
                    if (heldCount == 0) {
                        prevChordPool.clear();
                        for (const auto& v : voices) {
                            if (v.active) prevChordPool.push_back({v.curFreq, false});
                        }
                    }

                    Voice* chosenVoice = nullptr;
                    for (auto& v : voices) {
                        if (!v.active) { chosenVoice = &v; break; }
                    }
                    if (!chosenVoice) {
                        for (auto& v : voices) {
                            if (!v.held) { chosenVoice = &v; break; }
                        }
                    }

                    if (chosenVoice) {
                        chosenVoice->active = true;
                        chosenVoice->held = true;
                        chosenVoice->note = event.noteOn.pitch;
                        chosenVoice->velocity = event.noteOn.velocity;
                        chosenVoice->baseFreq = 440.0f * std::pow(2.0f, (chosenVoice->note - 69.0f) / 12.0f);
                        chosenVoice->targetFreq = chosenVoice->baseFreq;

                        float startFreq = chosenVoice->baseFreq;
                        if (pPolyGlideOn && pMasterGlide > 1.0f && !prevChordPool.empty()) {
                            int bestIdx = -1;
                            float minDiff = 1e9f;
                            for (size_t idx = 0; idx < prevChordPool.size(); ++idx) {
                                if (!prevChordPool[idx].claimed) {
                                    float diff = std::abs(std::log2(prevChordPool[idx].freq / chosenVoice->baseFreq));
                                    if (diff < minDiff) {
                                        minDiff = diff;
                                        bestIdx = static_cast<int>(idx);
                                    }
                                }
                            }
                            if (bestIdx >= 0) {
                                prevChordPool[bestIdx].claimed = true;
                                startFreq = prevChordPool[bestIdx].freq;
                            } else {
                                for (const auto& p : prevChordPool) {
                                    float diff = std::abs(std::log2(p.freq / chosenVoice->baseFreq));
                                    if (diff < minDiff) {
                                        minDiff = diff;
                                        startFreq = p.freq;
                                    }
                                }
                            }
                        }

                        chosenVoice->curFreq = startFreq;
                        chosenVoice->phase1 = 0.0f;
                        chosenVoice->phase2 = 0.0f;
                        chosenVoice->f1.reset();
                        chosenVoice->f2.reset();
                        chosenVoice->f3.reset();
                        chosenVoice->ampEnv.set(pAmpAttack, pAmpDecay, pAmpSustain, pAmpRelease);
                        chosenVoice->filtEnv.set(pFiltAttack, pFiltDecay, pFiltSustain, pFiltRelease);
                        chosenVoice->pitchEnv.set(1.0f, pPitchEnvDec, 0.0f, 50.0f);
                        chosenVoice->ampEnv.gate(true);
                        chosenVoice->filtEnv.gate(true);
                        chosenVoice->pitchEnv.gate(true);
                    }
                } else if (event.type == Steinberg::Vst::Event::kNoteOffEvent ||
                          (event.type == Steinberg::Vst::Event::kNoteOnEvent && event.noteOn.velocity == 0.0f)) {
                    int offPitch = (event.type == Steinberg::Vst::Event::kNoteOffEvent) ? event.noteOff.pitch : event.noteOn.pitch;
                    for (auto& v : voices) {
                        if (v.note == offPitch && v.held) {
                            v.held = false;
                            v.ampEnv.gate(false);
                            v.filtEnv.gate(false);
                            v.pitchEnv.gate(false);
                        }
                    }
                }
            }
        }
    }
    if (data.numOutputs == 0 || data.numSamples == 0)
        return Steinberg::kResultOk;

    float* outL = data.outputs[0].channelBuffers32[0];
    float* outR = data.outputs[0].channelBuffers32[1];
    float sr = static_cast<float>(processSetup.sampleRate);
    if (sr <= 0.0f) sr = 44100.0f;

    float glideCoeff = (pPolyGlideOn && pMasterGlide > 1.0f) ? std::exp(-1.0f / (pMasterGlide * 0.001f * sr)) : 0.0f;
    float osc1DetuneRatio = std::pow(2.0f, pOsc1Tune / 1200.0f);
    float osc2DetuneRatio = std::pow(2.0f, pOsc2Tune / 1200.0f);

    size_t dSamples = static_cast<size_t>(0.35f * sr);
    if (dSamples >= delayBufferL.size()) dSamples = delayBufferL.size() - 1;

    for (Steinberg::int32 s = 0; s < data.numSamples; ++s) {
        pitchLfoPhase += pPitchLfoRate / sr;
        if (pitchLfoPhase >= 1.0f) pitchLfoPhase -= 1.0f;
        float pitchLfoVal = std::sin(pitchLfoPhase * 6.2831853f) * pPitchLfoAmt;

        filtLfoPhase += pFiltLfoRate / sr;
        if (filtLfoPhase >= 1.0f) filtLfoPhase -= 1.0f;
        float filtLfoVal = std::sin(filtLfoPhase * 6.2831853f) * pFiltLfoAmt;

        float lfoPitchRatio = std::pow(2.0f, pitchLfoVal / 1200.0f);
        float voiceSum = 0.0f;

        for (auto& v : voices) {
            if (!v.active) continue;

            float ampVal = v.ampEnv.tick(sr);
            if (!v.ampEnv.isActive()) {
                v.active = false;
                continue;
            }
            float fEnv = v.filtEnv.tick(sr);
            float pEnv = v.pitchEnv.tick(sr);

            if (glideCoeff > 0.0f) {
                v.curFreq = v.curFreq * glideCoeff + v.targetFreq * (1.0f - glideCoeff);
            } else {
                v.curFreq = v.targetFreq;
            }

            float pitchEnvRatio = (std::abs(pPitchEnvAmt) > 0.01f) ? std::pow(2.0f, (pEnv * pPitchEnvAmt) / 12.0f) : 1.0f;
            float instFreq = v.curFreq * pitchEnvRatio * lfoPitchRatio;

            float dt1 = (instFreq * osc1DetuneRatio) / sr;
            float dt2 = (instFreq * osc2DetuneRatio) / sr;
            v.phase1 += dt1;
            if (v.phase1 >= 1.0f) v.phase1 -= 1.0f;
            v.phase2 += dt2;
            if (v.phase2 >= 1.0f) v.phase2 -= 1.0f;

            float s1 = generateWave(v.phase1, dt1, pOsc1Wave, pOsc1Aips, 0);
            float s2 = generateWave(v.phase2, dt2, pOsc2Wave, pOsc2Aips, 1);

            float osc1Out = pOsc1On ? (s1 * pOsc1Vol * 0.55f) : 0.0f;
            float osc2Out = pOsc2On ? (s2 * pOsc2Vol * 0.55f) : 0.0f;
            float ringOut = pRingOn ? ((s1 * s2) * pRingVol * 0.45f) : 0.0f;
            float noiseOut = pNoiseOn ? (nextNoise() * pNoiseVol * 0.35f) : 0.0f;

            float raw = osc1Out + osc2Out + ringOut + noiseOut;

            float envOctaves = fEnv * pF1EnvAmt * 1.5f;
            float lfoOctaves = filtLfoVal * 1.5f;
            float f1Mod = std::pow(2.0f, envOctaves + lfoOctaves);
            float f23Mod = std::pow(2.0f, lfoOctaves);

            float signal = raw;
            float f1Out = 0.0f;
            if (pF1On) {
                v.f1.process(raw, pF1Cutoff * f1Mod, pF1Reso, sr);
                f1Out = v.f1.getOutput(pF1Type);
            }

            float f2Out = 0.0f;
            if (pF2On) {
                float f2In = (pF2RouteF1 && pF1On) ? f1Out : raw;
                v.f2.process(f2In, pF2Cutoff * f23Mod, pF2Reso, sr);
                f2Out = v.f2.getOutput(pF2Type);
            }

            float f3Out = 0.0f;
            if (pF3On) {
                float f3In = (pF3RouteF2 && pF2On) ? f2Out : raw;
                v.f3.process(f3In, pF3Cutoff * f23Mod, pF3Reso, sr);
                f3Out = v.f3.getOutput(pF3Type);
            }

            int activeFilters = (pF1On ? 1 : 0) + (pF2On ? 1 : 0) + (pF3On ? 1 : 0);
            if (activeFilters == 0) {
                signal = raw;
            } else if (pF3On && pF3RouteF2 && pF2On) {
                signal = f3Out;
            } else if (pF2On && pF2RouteF1 && pF1On && !pF3On) {
                signal = f2Out;
            } else {
                signal = (f1Out + f2Out + f3Out) / static_cast<float>(activeFilters);
            }

            voiceSum += signal * ampVal * v.velocity * 0.55f;
        }

        if (pDistOn) {
            float drive = 1.0f + pDistDrive * 4.5f;
            voiceSum = std::tanh(voiceSum * drive) * 0.85f;
        }

        size_t rIdxL = (delayWriteIdx + delayBufferL.size() - dSamples) % delayBufferL.size();
        size_t rIdxR = (delayWriteIdx + delayBufferR.size() - static_cast<size_t>(dSamples * 1.33f)) % delayBufferR.size();
        float delL = delayBufferL[rIdxL];
        float delR = delayBufferR[rIdxR];

        delayBufferL[delayWriteIdx] = voiceSum + delR * 0.35f;
        delayBufferR[delayWriteIdx] = voiceSum + delL * 0.35f;
        delayWriteIdx = (delayWriteIdx + 1) % delayBufferL.size();

        float left = voiceSum * pMasterVol + delL * pFxDelay * 0.65f;
        float right = voiceSum * pMasterVol + delR * pFxDelay * 0.65f;

        outL[s] = std::tanh(left);
        outR[s] = std::tanh(right);
    }

    return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API PluginProcessor::notify(Steinberg::Vst::IMessage* message) {
    if (!message) return Steinberg::kInvalidArgument;
    const char* id = message->getMessageID();
    if (id && (std::strcmp(id, "CustomWave1") == 0 || std::strcmp(id, "CustomWave2") == 0)) {
        int osc = (std::strcmp(id, "CustomWave1") == 0) ? 0 : 1;
        const void* data = nullptr;
        Steinberg::uint32 size = 0;
        if (message->getAttributes()->getBinary("data", data, size) == Steinberg::kResultOk &&
            size == sizeof(float) * kWavetableSize) {
            std::memcpy(customWaveTable[osc].data(), data, size);
            hasCustomTable[osc] = true;
            return Steinberg::kResultOk;
        }
    }
    return AudioEffect::notify(message);
}

Steinberg::tresult PLUGIN_API PluginProcessor::setState(Steinberg::IBStream* state) {
    if (!state) return Steinberg::kResultFalse;
    float savedNormValues[kNumParams] = {};
    Steinberg::int32 numBytesRead = 0;
    if (state->read(savedNormValues, sizeof(savedNormValues), &numBytesRead) == Steinberg::kResultOk &&
        numBytesRead == sizeof(savedNormValues)) {
        for (int i = 0; i < kNumParams; ++i) {
            applyNormalizedParam(static_cast<Steinberg::Vst::ParamID>(i), savedNormValues[i]);
        }
        uint8_t flags[2] = {};
        if (state->read(flags, 2, &numBytesRead) == Steinberg::kResultOk && numBytesRead == 2) {
            for (int osc = 0; osc < 2; ++osc) {
                if (flags[osc] == 1) {
                    state->read(customWaveTable[osc].data(), sizeof(float) * kWavetableSize, &numBytesRead);
                    hasCustomTable[osc] = true;
                }
            }
        }
    }
    return Steinberg::kResultOk;
}

Steinberg::tresult PLUGIN_API PluginProcessor::getState(Steinberg::IBStream* state) {
    if (!state) return Steinberg::kResultFalse;
    Steinberg::int32 numBytesWritten = 0;
    state->write(normState.data(), sizeof(float) * kNumParams, &numBytesWritten);
    uint8_t flags[2] = { static_cast<uint8_t>(hasCustomTable[0] ? 1 : 0), static_cast<uint8_t>(hasCustomTable[1] ? 1 : 0) };
    state->write(flags, 2, &numBytesWritten);
    for (int osc = 0; osc < 2; ++osc) {
        if (hasCustomTable[osc]) {
            state->write(customWaveTable[osc].data(), sizeof(float) * kWavetableSize, &numBytesWritten);
        }
    }
    return Steinberg::kResultOk;
}

} // namespace PolyGlide

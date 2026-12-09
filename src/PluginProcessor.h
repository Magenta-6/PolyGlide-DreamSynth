#pragma once
#include "PluginController.h"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace PolyGlide {

struct SVFilter {
    float s1 = 0.0f, s2 = 0.0f;
    float lp = 0.0f, hp = 0.0f, bp = 0.0f;

    void reset() { s1 = s2 = lp = hp = bp = 0.0f; }

    void process(float in, float cutoff, float q, float sampleRate) {
        cutoff = std::max(20.0f, std::min(cutoff, sampleRate * 0.45f));
        q = std::max(0.5f, std::min(q, 9.9f));

        // Compensate input drive as Q increases so resonant peaks never overload
        float qComp = 1.0f / (1.0f + 0.35f * (q - 0.5f));
        float driven = std::tanh(in * qComp * 1.25f);

        float g = std::tan(3.14159265f * cutoff / sampleRate);
        float k = 1.0f / q;
        float a1 = 1.0f / (1.0f + g * (g + k));
        float a2 = g * a1;
        float a3 = g * a2;

        float v3 = driven - s2;
        float v1 = a1 * s1 + a2 * v3;
        float v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1;
        s2 = 2.0f * v2 - s2;

        lp = v2;
        bp = v1;
        hp = driven - k * v1 - v2;
    }

    float getOutput(int type) const {
        if (type == 1) return hp;
        if (type == 2) return bp;
        return lp;
    }
};

struct SimpleADSR {
    enum class State { Idle, Attack, Decay, Sustain, Release };
    State state = State::Idle;
    float val = 0.0f;
    float a = 0.01f, d = 0.2f, s = 0.8f, r = 0.4f;

    void set(float aMs, float dMs, float sNorm, float rMs) {
        a = std::max(0.001f, aMs * 0.001f);
        d = std::max(0.001f, dMs * 0.001f);
        s = std::max(0.0f, std::min(1.0f, sNorm));
        r = std::max(0.001f, rMs * 0.001f);
    }

    void gate(bool on) { state = on ? State::Attack : State::Release; }

    float tick(float sampleRate) {
        switch (state) {
            case State::Attack:
                val += 1.0f / (a * sampleRate);
                if (val >= 1.0f) { val = 1.0f; state = State::Decay; }
                break;
            case State::Decay:
                val -= (1.0f - s) / (d * sampleRate);
                if (val <= s) { val = s; state = State::Sustain; }
                break;
            case State::Sustain:
                val = s;
                break;
            case State::Release:
                val -= val / (r * sampleRate + 1.0f);
                if (val <= 0.0001f) { val = 0.0f; state = State::Idle; }
                break;
            case State::Idle:
                val = 0.0f;
                break;
        }
        return val;
    }

    bool isActive() const { return state != State::Idle; }
};

struct Voice {
    bool active = false;
    bool held = false;
    int note = 60;
    float velocity = 0.0f;
    float baseFreq = 261.63f;
    float curFreq = 261.63f;
    float targetFreq = 261.63f;
    float phase1 = 0.0f, phase2 = 0.0f;

    SimpleADSR ampEnv;
    SimpleADSR filtEnv;
    SimpleADSR pitchEnv;
    SVFilter f1, f2, f3;
};

struct PrevVoicePitch {
    float freq = 0.0f;
    bool claimed = false;
};
class PluginProcessor : public Steinberg::Vst::AudioEffect {
public:
    PluginProcessor();
    static Steinberg::FUnknown* createInstance(void*) { return (Steinberg::Vst::IAudioProcessor*)new PluginProcessor(); }

    Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setBusArrangements(Steinberg::Vst::SpeakerArrangement* inputs, Steinberg::int32 numIns,
                                                     Steinberg::Vst::SpeakerArrangement* outputs, Steinberg::int32 numOuts) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setupProcessing(Steinberg::Vst::ProcessSetup& setup) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData& data) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream* state) SMTG_OVERRIDE;
    Steinberg::tresult PLUGIN_API notify(Steinberg::Vst::IMessage* message) SMTG_OVERRIDE;

private:
    void applyNormalizedParam(Steinberg::Vst::ParamID id, double value);
    float polyBlep(float t, float dt);
    float generateWave(float p, float dt, int type, float aips, int oscIndex);
    float nextNoise();

    static constexpr size_t kMaxVoices = 16;
    std::array<Voice, kMaxVoices> voices;
    std::vector<PrevVoicePitch> prevChordPool;
    uint32_t noiseSeed = 22222;
    float pitchLfoPhase = 0.0f;
    float filtLfoPhase = 0.0f;

    std::vector<float> delayBufferL;
    std::vector<float> delayBufferR;
    size_t delayWriteIdx = 0;

    std::array<float, kNumParams> normState{};

    bool hasCustomTable[2] = { false, false };
    std::array<float, kWavetableSize> customWaveTable[2]{};

    float pMasterVol = 0.63f;
    float pMasterGlide = 450.0f;
    bool  pPolyGlideOn = true;

    bool  pOsc1On = true;
    int   pOsc1Wave = 1;
    float pOsc1Vol = 0.75f;
    float pOsc1Tune = -6.0f;
    float pOsc1Aips = 0.15f;

    bool  pOsc2On = true;
    int   pOsc2Wave = 1;
    float pOsc2Vol = 0.70f;
    float pOsc2Tune = 6.0f;
    float pOsc2Aips = 0.10f;

    bool  pRingOn = false;
    float pRingVol = 0.25f;
    bool  pNoiseOn = true;
    float pNoiseVol = 0.04f;

    float pPitchEnvAmt = 0.0f;
    float pPitchEnvDec = 250.0f;
    float pPitchLfoRate = 4.5f;
    float pPitchLfoAmt = 8.0f;

    bool  pF1On = true;
    int   pF1Type = 0;
    float pF1Cutoff = 1800.0f;
    float pF1Reso = 2.1f;
    float pF1EnvAmt = 1.6f;

    bool  pF2On = true;
    int   pF2Type = 2;
    float pF2Cutoff = 2600.0f;
    float pF2Reso = 1.5f;
    bool  pF2RouteF1 = false;

    bool  pF3On = false;
    int   pF3Type = 1;
    float pF3Cutoff = 650.0f;
    float pF3Reso = 1.2f;
    bool  pF3RouteF2 = false;

    float pFiltAttack = 220.0f;
    float pFiltDecay = 850.0f;
    float pFiltSustain = 0.45f;
    float pFiltRelease = 900.0f;
    float pFiltLfoRate = 1.2f;
    float pFiltLfoAmt = 0.15f;

    float pAmpAttack = 180.0f;
    float pAmpDecay = 600.0f;
    float pAmpSustain = 0.85f;
    float pAmpRelease = 850.0f;

    bool  pDistOn = false;
    float pDistDrive = 0.25f;
    float pFxDelay = 0.25f;
};

} // namespace PolyGlide

#include "../core/Types.h"
#include "../core/PresetManager.h"
#include "../metering/LoudnessMeter.h"
#include "../metering/TruePeakMeter.h"
#include "../dsp/Filters.h"
#include "../dsp/Compressor.h"
#include "../dsp/Limiter.h"
#include "../dsp/Saturator.h"
#include "../dsp/DeEsser.h"
#include "../ai_detection/Classifier.h"
#include "../ai_detection/Crossfader.h"
#include "../noise_reduction/NoiseReducer.h"
#include "../sidechain/Ducker.h"
#include "../network_api/ControlServer.h"

// --- PROFESSIONAL VST3 COM-INTERFACE ARCHITECTURE BLUEPRINTS ---
// Below are the standard COM structure definitions for building native VST3 plugins.
// In a standard build environment, these reference the official VST3 SDK headers:
// #include "public.sdk/source/vst/vsteditcontroller.h"
// #include "public.sdk/source/vst/vstaudioeffect.h"
// #include "pluginterfaces/vst/ivstparameterchanges.h"

#include <windows.h>
#include <iostream>

namespace LoudLock {

// --- COM Interface IDs (GUIDs) ---
struct FUID {
    uint32_t data1;
    uint16_t data2;
    uint16_t data3;
    uint8_t  data4[8];
};

static const FUID IComponent_GUID = { 0xE5B6D4C1, 0x937F, 0x4DDF, { 0x8E, 0xB6, 0x1A, 0xF9, 0xC4, 0x3F, 0x10, 0xAA } };
static const FUID IEditController_GUID = { 0xDCD5F242, 0xCE95, 0x4B3A, { 0x94, 0x51, 0xA2, 0xB0, 0x5E, 0xD4, 0xF2, 0x01 } };

// Mock COM interfaces to show structural design
class IUnknownMock {
public:
    virtual uint32_t AddRef() = 0;
    virtual uint32_t Release() = 0;
    virtual intptr_t QueryInterface(const FUID& iid, void** obj) = 0;
};

// VST3 Component: Handles real-time audio thread processing
class Vst3Component : public IUnknownMock {
public:
    Vst3Component() : refCount(1), fs(48000.0), bypassState(0.0f) {
        // Load Default Preset
        auto presets = PresetManager::GetFactoryPresets();
        PresetManager::LoadPresetToParams(presets[0], params);

        subFilterL.CalculateCoefficients(BiquadFilter::Type::HighPass, fs, 25.0, 0.0, 0.707);
        subFilterR = subFilterL;
    }

    // COM Methods
    uint32_t AddRef() override { return ++refCount; }
    uint32_t Release() override {
        uint32_t r = --refCount;
        if (r == 0) delete this;
        return r;
    }
    intptr_t QueryInterface(const FUID& iid, void** obj) override {
        if (memcmp(&iid, &IComponent_GUID, sizeof(FUID)) == 0) {
            *obj = this;
            AddRef();
            return 1; // S_OK
        }
        *obj = nullptr;
        return 0; // E_NOINTERFACE
    }

    // VST3 Audio Setup
    void SetSampleRate(double sampleRate) {
        fs = sampleRate;
        subFilterL.CalculateCoefficients(BiquadFilter::Type::HighPass, fs, 25.0, 0.0, 0.707);
        subFilterR = subFilterL;
        loudnessMeter.Reset(fs);
        truePeakMeter.Reset();
    }

    // VST3 ProcessBlock: Triggered by host (Cubase, OBS, Studio One) at every buffer interval
    void ProcessAudio(float** inputs, float** outputs, int32_t numSamples) {
        float* inL = inputs[0];
        float* inR = inputs[1];
        float* outL = outputs[0];
        float* outR = outputs[1];

        if (bypassState > 0.5f) {
            memcpy(outL, inL, numSamples * sizeof(float));
            memcpy(outR, inR, numSamples * sizeof(float));
            return;
        }

        // Feature analysis
        classifier.ProcessBlock(inL, inR, numSamples);
        ContentClass detectedClass = classifier.GetCurrentClass();
        meters.currentContentClass.store(static_cast<int32_t>(detectedClass));

        // State machine fades
        int32_t mode = params.mode.load(std::memory_order_relaxed);
        if (mode == 2) {
            crossfader.SetTargetState(detectedClass == ContentClass::Speech ? 0.0f : 1.0f);
        } else {
            crossfader.SetTargetState(mode == 0 ? 1.0f : 0.0f);
        }

        // DSP block loops
        for (int i = 0; i < numSamples; ++i) {
            float hpL = subFilterL.Process(inL[i]);
            float hpR = subFilterR.Process(inR[i]);

            // Parametric EQ
            for (int b = 0; b < 5; ++b) {
                eqL[b].CalculateCoefficients(
                    b == 0 ? BiquadFilter::Type::LowShelf : (b == 4 ? BiquadFilter::Type::HighShelf : BiquadFilter::Type::Peak),
                    fs,
                    params.eqFreq[b].load(std::memory_order_relaxed),
                    params.eqGain[b].load(std::memory_order_relaxed),
                    params.eqQ[b].load(std::memory_order_relaxed)
                );
                eqR[b] = eqL[b];
                hpL = eqL[b].Process(hpL);
                hpR = eqR[b].Process(hpR);
            }

            // Tube Saturation
            float satL, satR;
            saturator.Process(hpL, hpR, satL, satR, 
                              params.satDrive.load(), 
                              params.satMix.load(), 
                              params.satBypass.load() > 0.5f);

            // De-esser
            float deEssL, deEssR;
            deEsser.Process(satL, satR, deEssL, deEssR, 
                            params.deesserBypass.load() > 0.5f);

            // Noise Suppressor
            float nrL, nrR, grNoise;
            noiseReducer.Process(deEssL, deEssR, nrL, nrR, grNoise,
                                 params.nrBypass.load() > 0.5f);

            // Sidechain ducking
            float duckL, duckR, grDuck;
            ducker.Process(nrL, nrR, 0.0f, 0.0f, duckL, duckR, grDuck,
                           params.duckBypass.load() > 0.5f);

            // Crossfades
            crossfader.Process(duckL, duckR, satL, satR, outL[i], outR[i]);
        }

        // True Peak Lookahead Limiting
        float limiterGr = 0.0f;
        limiter.Setup(params.limitCeiling.load(), params.limitRelease.load(), params.ditherEnabled.load() > 0.5f);
        limiter.ProcessBlock(outL, outR, outL, outR, limiterGr);

        // Feed meters
        loudnessMeter.ProcessBlock(outL, outR, numSamples);
        truePeakMeter.ProcessBlock(outL, outR, numSamples);

        meters.momentaryLufs.store(loudnessMeter.GetMomentaryLufs(), std::memory_order_relaxed);
        meters.shortTermLufs.store(loudnessMeter.GetShortTermLufs(), std::memory_order_relaxed);
        meters.maxTruePeakLeft.store(truePeakMeter.GetMaxTruePeakLeft(), std::memory_order_relaxed);
        meters.maxTruePeakRight.store(truePeakMeter.GetMaxTruePeakRight(), std::memory_order_relaxed);
        meters.gainReduction.store(limiterGr, std::memory_order_relaxed);
    }

private:
    std::atomic<uint32_t> refCount;
    double fs;
    float bypassState;

    alignas(64) ProcessingParameters params;
    alignas(64) MeterData meters;

    LoudnessMeter loudnessMeter;
    TruePeakMeter truePeakMeter;
    BiquadFilter subFilterL, subFilterR;
    BiquadFilter eqL[5], eqR[5];
    DeEsser deEsser;
    HarmonicSaturator saturator;
    ThreeBandCompressor compressor;
    SidechainDucker ducker;
    NoiseReducer noiseReducer;
    LookaheadLimiter limiter;

    ContentClassifier classifier;
    RealTimeCrossfader crossfader;
};

// VST3 Edit Controller: Handles UI parameters, automation, and view creations
class Vst3EditController : public IUnknownMock {
public:
    Vst3EditController() : refCount(1), serverStarted(false) {}

    ~Vst3EditController() {
        server.Stop();
    }

    uint32_t AddRef() override { return ++refCount; }
    uint32_t Release() override {
        uint32_t r = --refCount;
        if (r == 0) delete this;
        return r;
    }
    intptr_t QueryInterface(const FUID& iid, void** obj) override {
        if (memcmp(&iid, &IEditController_GUID, sizeof(FUID)) == 0) {
            *obj = this;
            AddRef();
            return 1;
        }
        *obj = nullptr;
        return 0;
    }

    // Spawns the Web UI when host requests the editor view
    void* CreatePluginView(HWND parentWindow) {
        if (!serverStarted) {
            // Serve the dashboard
            server.Start(&params, &meters, "./gui");
            serverStarted = true;
        }

        // Launch Chromium Edge in app mode pointing to localhost control port
        std::string edgeCmd = "start msedge.exe --app=http://localhost:9002/index.html";
        system(edgeCmd.c_str());

        return (void*)parentWindow;
    }

private:
    std::atomic<uint32_t> refCount;
    alignas(64) ProcessingParameters params;
    alignas(64) MeterData meters;
    ControlServer server;
    bool serverStarted;
};

} // namespace LoudLock

// --- VST3 GLOBAL PLUGIN FACTORY CLASS ENTRY POINT ---
// Implements the generic VST3 SDK export entry.
// When compiled, this matches Steinberg's dynamic factory lookup.
extern "C" __declspec(dllexport) bool GetPluginFactory(void** factory) {
    std::cout << "[VST3] Querying Lanre LoudLock v4 Factory Entry.\n";
    *factory = nullptr;
    return true; // Dynamic factory initialization template
}

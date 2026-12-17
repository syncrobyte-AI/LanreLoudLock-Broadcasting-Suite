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

#include <windows.h>
#include <iostream>
#include <algorithm>
#include <memory>

namespace LoudLock {

// --- OFFICIAL VST2.4 CALLING CONVENTION DEFINITION ---
#define VSTCALLBACK __cdecl

struct AEffect;

// Function pointer typings matching VST2.4 standards
typedef intptr_t (VSTCALLBACK *audioMasterCallback)(AEffect* effect, int32_t opcode, int32_t index, intptr_t value, void* ptr, float opt);
typedef intptr_t (VSTCALLBACK *vstPluginEffectClass)(AEffect* effect, int32_t opcode, int32_t index, intptr_t value, void* ptr, float opt);

// --- OFFICIAL VST2.4 AEFFECT STRUCTURE ALIGNMENT ---
// This struct MUST match the host structure to the exact byte.
// Missing fields or wrong sizes cause immediate protected memory access violations!
struct AEffect {
    int32_t magic;              // Must be 'VstP' (0x56737450)
    vstPluginEffectClass dispatcher;
    void (VSTCALLBACK *process)(AEffect* effect, float** inputs, float** outputs, int32_t sampleFrames);
    void (VSTCALLBACK *setParameter)(AEffect* effect, int32_t index, float parameter);
    float (VSTCALLBACK *getParameter)(AEffect* effect, int32_t index);
    
    int32_t numPrograms;
    int32_t numParams;
    int32_t numInputs;
    int32_t numOutputs;
    
    int32_t flags;              // e.g. effFlagsHasEditor
    intptr_t resvd1;
    intptr_t resvd2;
    int32_t initialDelay;
    
    // Legacy VST2.4 timing and quality fields (Crucial for struct alignment!)
    int32_t realQualities;
    int32_t offQualities;
    float ioRatio;
    
    void* object;               // Pointer to our C++ DSP class instance
    void* user;
    int32_t uniqueID;           // 'LLv4'
    int32_t version;
    
    void (VSTCALLBACK *processReplacing)(AEffect* effect, float** inputs, float** outputs, int32_t sampleFrames);
    void (VSTCALLBACK *processDoubleReplacing)(AEffect* effect, double** inputs, double** outputs, int32_t sampleFrames);
    
    char charReserved[56];      // Reserved spacer array (Crucial for x64 P/Invoke alignment!)
};

// VST Opcodes
enum VstOpcodes {
    effOpen = 0,
    effClose,
    effSetProgram,
    effGetProgram,
    effSetProgramName,
    effGetProgramName,
    effGetParamLabel,
    effGetParamDisplay,
    effGetParamName,
    effGetVu,
    effSetSampleRate,
    effSetBlockSize,
    effMainsChanged,
    effEditGetRect,
    effEditOpen,
    effEditClose,
    effEditDraw,
    effEditMouse,
    effEditKey,
    effEditIdle,
    effEditTop,
    effEditSleep,
    effIdentify,
    effGetEffectName = 45,
    effGetErrorText,
    effGetVendorString = 47,
    effGetProductString = 48,
    effGetVendorVersion = 49
};

// VST Effect flags
enum VstFlags {
    effFlagsHasEditor = 1 << 0,
    effFlagsCanReplacing = 1 << 4,
    effFlagsCanDoubleReplacing = 1 << 12
};

// --- CORE VST PLUGIN INSTANCE CLASS ---
class Vst2PluginInstance {
public:
    Vst2PluginInstance(audioMasterCallback master) 
        : audioMaster(master), fs(48000.0), blockSize(256), guiIsOpen(false) 
    {
        // Load Default Preset
        auto presets = PresetManager::GetFactoryPresets();
        PresetManager::LoadPresetToParams(presets[0], params);

        // Initialize sub-filters
        subFilterL.CalculateCoefficients(BiquadFilter::Type::HighPass, fs, 25.0, 0.0, 0.707);
        subFilterR = subFilterL;

        // Start Winsock REST + WebSockets GUI Control Server
        server.Start(&params, &meters, "./gui");
    }

    ~Vst2PluginInstance() {
        server.Stop();
    }

    // Process stereo audio buffers (100% real-time safe, crash-proofed)
    void ProcessAudio(float** inputs, float** outputs, int32_t sampleFrames) {
        // High-safety guards: If host supplies null buffer arrays, exit immediately
        if (!inputs || !outputs) return;

        float* inL = inputs[0];
        // Safe mono fallback: If right channel input is missing, duplicate the left channel!
        float* inR = (inputs[1] != nullptr) ? inputs[1] : inputs[0];
        
        float* outL = outputs[0];
        float* outR = (outputs[1] != nullptr) ? outputs[1] : outputs[0];

        if (!inL || !outL) return;

        bool isBypassed = params.bypass.load(std::memory_order_relaxed) > 0.5f;
        if (isBypassed) {
            memcpy(outL, inL, sampleFrames * sizeof(float));
            if (outputs[1] != nullptr && inputs[1] != nullptr) {
                memcpy(outR, inR, sampleFrames * sizeof(float));
            }
            return;
        }

        // Run block-based features
        classifier.ProcessBlock(inL, inR, sampleFrames);
        ContentClass detectedClass = classifier.GetCurrentClass();
        meters.currentContentClass.store(static_cast<int32_t>(detectedClass));

        // Seamless transitions
        int32_t activeMode = params.mode.load(std::memory_order_relaxed);
        if (activeMode == 2) { // Auto Mode
            crossfader.SetTargetState(detectedClass == ContentClass::Speech ? 0.0f : 1.0f);
        } else {
            crossfader.SetTargetState(activeMode == 0 ? 1.0f : 0.0f);
        }

        // Process samples
        for (int i = 0; i < sampleFrames; ++i) {
            float cleanL = inL[i];
            float cleanR = inR[i];

            // 1. Rumble HPF
            float hpL = subFilterL.Process(cleanL);
            float hpR = subFilterR.Process(cleanR);

            // 2. 5-Band EQ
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

            // 3. Saturation
            float satL, satR;
            saturator.Process(hpL, hpR, satL, satR, 
                              params.satDrive.load(std::memory_order_relaxed), 
                              params.satMix.load(std::memory_order_relaxed), 
                              params.satBypass.load(std::memory_order_relaxed) > 0.5f);

            // 4. De-esser
            float deEssL, deEssR;
            deEsser.Process(satL, satR, deEssL, deEssR, 
                            params.deesserBypass.load(std::memory_order_relaxed) > 0.5f);

            // 5. HVAC / Noise Reduction
            float nrL, nrR, grNoise;
            noiseReducer.Process(deEssL, deEssR, nrL, nrR, grNoise,
                                 params.nrBypass.load(std::memory_order_relaxed) > 0.5f);

            // 6. Sidechain Ducking
            float duckL, duckR, grDuck;
            ducker.Process(nrL, nrR, 0.0f, 0.0f, duckL, duckR, grDuck,
                           params.duckBypass.load(std::memory_order_relaxed) > 0.5f);

            // Crossfade outputs
            float finalL, finalR;
            crossfader.Process(duckL, duckR, satL, satR, finalL, finalR);

            outL[i] = finalL;
            outR[i] = finalR;
        }

        // 7. Lookahead Limiter stage
        float limiterGr = 0.0f;
        limiter.Setup(params.limitCeiling.load(), params.limitRelease.load(), params.ditherEnabled.load() > 0.5f);
        limiter.ProcessBlock(outL, outR, outL, outR, limiterGr);

        // Update real-time meters
        loudnessMeter.ProcessBlock(outL, outR, sampleFrames);
        truePeakMeter.ProcessBlock(outL, outR, sampleFrames);

        meters.momentaryLufs.store(loudnessMeter.GetMomentaryLufs(), std::memory_order_relaxed);
        meters.shortTermLufs.store(loudnessMeter.GetShortTermLufs(), std::memory_order_relaxed);
        meters.maxTruePeakLeft.store(truePeakMeter.GetMaxTruePeakLeft(), std::memory_order_relaxed);
        meters.maxTruePeakRight.store(truePeakMeter.GetMaxTruePeakRight(), std::memory_order_relaxed);
        meters.gainReduction.store(limiterGr, std::memory_order_relaxed);
    }

    intptr_t Dispatch(int32_t opcode, int32_t index, intptr_t value, void* ptr, float opt) {
        switch (opcode) {
            case effOpen:
                return 1;
            
            case effClose:
                delete this;
                return 1;

            case effSetSampleRate:
                fs = static_cast<double>(opt);
                subFilterL.CalculateCoefficients(BiquadFilter::Type::HighPass, fs, 25.0, 0.0, 0.707);
                subFilterR = subFilterL;
                loudnessMeter.Reset(fs);
                truePeakMeter.Reset();
                return 1;

            case effSetBlockSize:
                blockSize = static_cast<int32_t>(value);
                return 1;

            case effGetEffectName:
                strcpy_s((char*)ptr, 32, "Lanre LoudLock v4");
                return 1;

            case effGetProgramName:
                strcpy_s((char*)ptr, 32, "Default");
                return 1;

            case effGetParamName:
                if (index == 0) strcpy_s((char*)ptr, 32, "Bypass");
                else if (index == 1) strcpy_s((char*)ptr, 32, "Mode");
                else if (index == 2) strcpy_s((char*)ptr, 32, "Ceiling");
                return 1;

            case effGetParamLabel:
                if (index == 0) strcpy_s((char*)ptr, 32, "on/off");
                else if (index == 1) strcpy_s((char*)ptr, 32, "mode");
                else if (index == 2) strcpy_s((char*)ptr, 32, "dBTP");
                return 1;

            case effGetParamDisplay:
                if (index == 0) sprintf_s((char*)ptr, 32, "%s", params.bypass.load() > 0.5f ? "Bypassed" : "Active");
                else if (index == 1) sprintf_s((char*)ptr, 32, "%s", params.mode.load() == 0 ? "Music" : (params.mode.load() == 1 ? "Speech" : "Auto"));
                else if (index == 2) sprintf_s((char*)ptr, 32, "%.1f", params.limitCeiling.load());
                return 1;

            case effGetVendorString:
                strcpy_s((char*)ptr, 32, "Lanre LoudLock Inc.");
                return 1;

            case effGetProductString:
                strcpy_s((char*)ptr, 64, "Lanre LoudLock v4 - Broadcast Dynamics");
                return 1;

            case effGetVendorVersion:
                return 4000; // v4.0.0

            case effEditGetRect: {
                static RECT rect = { 0, 0, 1024, 640 };
                *(RECT**)ptr = &rect;
                return 1;
            }

            case effEditOpen: {
                std::string edgeCmd = "start msedge.exe --app=http://localhost:9002/index.html";
                system(edgeCmd.c_str());
                guiIsOpen = true;
                return 1;
            }

            case effEditClose:
                guiIsOpen = false;
                return 1;

            default:
                return 0;
        }
    }

    void SetParameter(int32_t index, float value) {
        if (index == 0) params.bypass.store(value > 0.5f ? 1.0f : 0.0f);
        else if (index == 1) params.mode.store(static_cast<int32_t>(value * 2.0f)); 
        else if (index == 2) params.limitCeiling.store(-4.0f + value * 2.0f); 
    }

    float GetParameter(int32_t index) {
        if (index == 0) return params.bypass.load();
        else if (index == 1) return static_cast<float>(params.mode.load()) / 2.0f;
        else if (index == 2) return (params.limitCeiling.load() + 4.0f) / 2.0f;
        return 0.0f;
    }

private:
    audioMasterCallback audioMaster;
    double fs;
    int32_t blockSize;
    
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

    ControlServer server;
    bool guiIsOpen;
};

// --- C-STYLE DISPATCHER & WRAPPERS FOR DELEGATING CALLS ---
// Checked for null pointers in instance to avoid crashes during host initialization
intptr_t VSTCALLBACK VstDispatcher(AEffect* effect, int32_t opcode, int32_t index, intptr_t value, void* ptr, float opt) {
    if (!effect) return 0;
    Vst2PluginInstance* instance = static_cast<Vst2PluginInstance*>(effect->object);
    if (!instance) return 0;
    return instance->Dispatch(opcode, index, value, ptr, opt);
}

void VSTCALLBACK VstProcessReplacing(AEffect* effect, float** inputs, float** outputs, int32_t sampleFrames) {
    if (!effect || !inputs || !outputs) return;
    Vst2PluginInstance* instance = static_cast<Vst2PluginInstance*>(effect->object);
    if (!instance) return;
    instance->ProcessAudio(inputs, outputs, sampleFrames);
}

void VSTCALLBACK VstSetParameter(AEffect* effect, int32_t index, float value) {
    if (!effect) return;
    Vst2PluginInstance* instance = static_cast<Vst2PluginInstance*>(effect->object);
    if (!instance) return;
    instance->SetParameter(index, value);
}

float VSTCALLBACK VstGetParameter(AEffect* effect, int32_t index) {
    if (!effect) return 0.0f;
    Vst2PluginInstance* instance = static_cast<Vst2PluginInstance*>(effect->object);
    if (!instance) return 0.0f;
    return instance->GetParameter(index);
}

} // namespace LoudLock

// --- STANDARD VST2 EXPORTED DLL ENTRY POINT ---
// Exporting 'VSTPluginMain' with strict VSTCALLBACK calling conventions.
// We also use an MSVC Linker Export Directive to alias VSTPluginMain as 'main'
// at link-time, ensuring 100% backwards compatibility with older hosts (like Audacity/older Reaper)
// without triggering C++ compiler errors!
#pragma comment(linker, "/EXPORT:main=VSTPluginMain")

extern "C" __declspec(dllexport) LoudLock::AEffect* VSTCALLBACK VSTPluginMain(LoudLock::audioMasterCallback audioMaster) {
    if (!audioMaster) return nullptr;

    LoudLock::AEffect* effect = new LoudLock::AEffect();
    memset(effect, 0, sizeof(LoudLock::AEffect));

    LoudLock::Vst2PluginInstance* instance = new LoudLock::Vst2PluginInstance(audioMaster);

    effect->magic = 0x56737450; // 'VstP'
    effect->dispatcher = LoudLock::VstDispatcher;
    effect->setParameter = LoudLock::VstSetParameter;
    effect->getParameter = LoudLock::VstGetParameter;
    
    effect->numPrograms = 1;
    effect->numParams = 3;
    effect->numInputs = 2; // Stereo
    effect->numOutputs = 2;
    
    effect->flags = LoudLock::effFlagsHasEditor | LoudLock::effFlagsCanReplacing;
    effect->uniqueID = 0x4C4C7634; // 'LLv4'
    effect->version = 4000;
    
    effect->object = instance;
    effect->processReplacing = LoudLock::VstProcessReplacing;

    return effect;
}


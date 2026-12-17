#pragma once
#include <atomic>
#include <cstdint>
#include <string>

namespace LoudLock {

// Core audio processing modes
enum class ProcessingMode : int32_t {
    Music = 0,
    Speech = 1,
    Auto = 2
};

// AI Detected Content Classification
enum class ContentClass : int32_t {
    Silence = 0,
    Speech = 1,
    Music = 2,
    CrowdApplause = 3,
    AmbientNoise = 4,
    Hybrid = 5
};

// Safe struct for real-time metering exchange
struct alignas(64) MeterData {
    std::atomic<float> momentaryLufs{ -80.0f };
    std::atomic<float> shortTermLufs{ -80.0f };
    std::atomic<float> integratedLufs{ -80.0f };
    std::atomic<float> loudnessRange{ 0.0f };
    std::atomic<float> maxTruePeakLeft{ -80.0f };
    std::atomic<float> maxTruePeakRight{ -80.0f };
    std::atomic<float> gainReduction{ 0.0f };
    std::atomic<float> noiseReductionGr{ 0.0f };
    std::atomic<float> sidechainDuckGr{ 0.0f };
    std::atomic<int32_t> currentContentClass{ static_cast<int32_t>(ContentClass::Silence) };
    std::atomic<float> cpuUsage{ 0.0f };
    std::atomic<float> latencyMs{ 0.0f };
};

// Parameter block for all processing modules
struct alignas(64) ProcessingParameters {
    // Mode parameters
    std::atomic<int32_t> mode{ static_cast<int32_t>(ProcessingMode::Auto) };
    std::atomic<float> bypass{ 0.0f }; // 0.0 = off, 1.0 = bypassed
    std::atomic<float> lowLatencyMode{ 0.0f }; // 0.0 = high quality, 1.0 = low latency (<5ms)
    
    // Equalizer Band Parameters (5 bands)
    // Low Cut (High Pass), Low Shelf, Mid Bell, High Mid Bell, High Shelf
    std::atomic<float> eqBypass{ 0.0f };
    std::atomic<float> eqFreq[5]{ 80.0f, 250.0f, 1000.0f, 3500.0f, 8000.0f };
    std::atomic<float> eqGain[5]{ 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }; // In dB (-12 to +12)
    std::atomic<float> eqQ[5]{ 0.707f, 0.707f, 1.0f, 1.0f, 0.707f };
    
    // Compressor parameters (3-band)
    std::atomic<float> compBypass{ 0.0f };
    std::atomic<float> compThreshold[3]{ -24.0f, -20.0f, -18.0f }; // dB (Low, Mid, High)
    std::atomic<float> compRatio[3]{ 2.0f, 2.5f, 3.0f }; // 1.0 to 10.0
    std::atomic<float> compAttack[3]{ 20.0f, 10.0f, 5.0f }; // ms
    std::atomic<float> compRelease[3]{ 150.0f, 100.0f, 50.0f }; // ms
    std::atomic<float> compMakeup[3]{ 0.0f, 0.0f, 0.0f }; // dB
    
    // De-esser
    std::atomic<float> deesserBypass{ 0.0f };
    std::atomic<float> deesserThreshold{ -20.0f }; // dB
    std::atomic<float> deesserAmount{ 0.5f }; // 0.0 to 1.0
    
    // Adaptive Noise Gate
    std::atomic<float> gateBypass{ 0.0f };
    std::atomic<float> gateThreshold{ -45.0f }; // dB
    std::atomic<float> gateDepth{ -20.0f }; // dB reduction
    std::atomic<float> gateAttack{ 2.0f }; // ms
    std::atomic<float> gateRelease{ 150.0f }; // ms
    
    // Adaptive Noise Reduction
    std::atomic<float> nrBypass{ 0.0f };
    std::atomic<float> nrAmount{ 0.5f }; // 0.0 to 1.0
    std::atomic<float> nrProfileType{ 0.0f }; // 0.0 = Auto-adaptive, 1.0 = Room, 2.0 = HVAC
    
    // Sidechain Ducking
    std::atomic<float> duckBypass{ 1.0f }; // Default ducking is off (1.0 = bypassed)
    std::atomic<float> duckThreshold{ -30.0f }; // dB
    std::atomic<float> duckDepth{ -12.0f }; // dB reduction
    std::atomic<float> duckAttack{ 10.0f }; // ms
    std::atomic<float> duckRelease{ 300.0f }; // ms
    
    // Harmonic Saturation
    std::atomic<float> satBypass{ 0.0f };
    std::atomic<float> satDrive{ 2.0f }; // dB boost (0 to 12)
    std::atomic<float> satMix{ 0.2f }; // Dry/Wet (0 to 1)
    
    // Stereo Width (M/S Widener)
    std::atomic<float> stereoWidth{ 1.0f }; // 0.0 (Mono) to 2.0 (Double Side)
    
    // Lookahead True Peak Limiter
    std::atomic<float> limitThreshold{ -1.0f }; // Input threshold in dB
    std::atomic<float> limitCeiling{ -2.0f }; // Output ceiling (-2.0 to -4.0 dBTP)
    std::atomic<float> limitRelease{ 80.0f }; // ms
    std::atomic<float> oversampling{ 4.0f }; // 1.0x, 2.0x, 4.0x
    std::atomic<float> ditherEnabled{ 1.0f }; // 0.0 = off, 1.0 = on
};

// Thread-safe copy utility for parameters
inline void CopyParameters(const ProcessingParameters& src, ProcessingParameters& dest) {
    dest.mode.store(src.mode.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.bypass.store(src.bypass.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.lowLatencyMode.store(src.lowLatencyMode.load(std::memory_order_relaxed), std::memory_order_relaxed);
    
    dest.eqBypass.store(src.eqBypass.load(std::memory_order_relaxed), std::memory_order_relaxed);
    for (int i = 0; i < 5; ++i) {
        dest.eqFreq[i].store(src.eqFreq[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
        dest.eqGain[i].store(src.eqGain[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
        dest.eqQ[i].store(src.eqQ[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
    }
    
    dest.compBypass.store(src.compBypass.load(std::memory_order_relaxed), std::memory_order_relaxed);
    for (int i = 0; i < 3; ++i) {
        dest.compThreshold[i].store(src.compThreshold[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
        dest.compRatio[i].store(src.compRatio[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
        dest.compAttack[i].store(src.compAttack[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
        dest.compRelease[i].store(src.compRelease[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
        dest.compMakeup[i].store(src.compMakeup[i].load(std::memory_order_relaxed), std::memory_order_relaxed);
    }
    
    dest.deesserBypass.store(src.deesserBypass.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.deesserThreshold.store(src.deesserThreshold.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.deesserAmount.store(src.deesserAmount.load(std::memory_order_relaxed), std::memory_order_relaxed);
    
    dest.gateBypass.store(src.gateBypass.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.gateThreshold.store(src.gateThreshold.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.gateDepth.store(src.gateDepth.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.gateAttack.store(src.gateAttack.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.gateRelease.store(src.gateRelease.load(std::memory_order_relaxed), std::memory_order_relaxed);
    
    dest.nrBypass.store(src.nrBypass.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.nrAmount.store(src.nrAmount.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.nrProfileType.store(src.nrProfileType.load(std::memory_order_relaxed), std::memory_order_relaxed);
    
    dest.duckBypass.store(src.duckBypass.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.duckThreshold.store(src.duckThreshold.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.duckDepth.store(src.duckDepth.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.duckAttack.store(src.duckAttack.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.duckRelease.store(src.duckRelease.load(std::memory_order_relaxed), std::memory_order_relaxed);
    
    dest.satBypass.store(src.satBypass.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.satDrive.store(src.satDrive.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.satMix.store(src.satMix.load(std::memory_order_relaxed), std::memory_order_relaxed);
    
    dest.stereoWidth.store(src.stereoWidth.load(std::memory_order_relaxed), std::memory_order_relaxed);
    
    dest.limitThreshold.store(src.limitThreshold.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.limitCeiling.store(src.limitCeiling.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.limitRelease.store(src.limitRelease.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.oversampling.store(src.oversampling.load(std::memory_order_relaxed), std::memory_order_relaxed);
    dest.ditherEnabled.store(src.ditherEnabled.load(std::memory_order_relaxed), std::memory_order_relaxed);
}

} // namespace LoudLock

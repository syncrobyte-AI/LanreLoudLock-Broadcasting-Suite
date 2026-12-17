#pragma once
#include "../core/Types.h"
#include <cmath>
#include <vector>
#include <algorithm>
#include <numeric>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace LoudLock {

class Biquad {
public:
    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double z1 = 0.0, z2 = 0.0;

    void Reset() {
        z1 = 0.0;
        z2 = 0.0;
    }

    inline float Process(float input) {
        double out = b0 * input + z1;
        z1 = b1 * input - a1 * out + z2;
        z2 = b2 * input - a2 * out;
        return static_cast<float>(out);
    }
};

class LoudnessMeter {
public:
    LoudnessMeter() {
        Reset(48000.0);
    }

    void Reset(double sampleRate) {
        fs = sampleRate;
        
        // Calculate K-Weighting Filter Coefficients (BS.1770-4)
        // Stage 1: High Shelf Filter (RLB weighting)
        // db = 3.99986725698889, f0 = 1681.974450955533, Q = 0.7071752369554193
        double V = std::pow(10.0, 3.99986725698889 / 20.0);
        double K = std::tan(M_PI * 1681.974450955533 / fs);
        double K2 = K * K;
        double sqrt2V = std::sqrt(2.0 * V);
        double denom = 1.0 + sqrt2V * K + V * K2;
        
        filter1L.b0 = (V + std::sqrt(2.0) * K + K2) / denom;
        filter1L.b1 = 2.0 * (K2 - V) / denom;
        filter1L.b2 = (V - std::sqrt(2.0) * K + K2) / denom;
        filter1L.a1 = 2.0 * (V * K2 - 1.0) / denom;
        filter1L.a2 = (1.0 - sqrt2V * K + V * K2) / denom;
        
        filter1R = filter1L;

        // Stage 2: High Pass Filter (38 Hz cutoff)
        // f0 = 38.13547087613982, Q = 0.5
        double Qh = 0.5;
        double Kh = std::tan(M_PI * 38.13547087613982 / fs);
        double Kh2 = Kh * Kh;
        double denomH = 1.0 + Kh / Qh + Kh2;
        
        filter2L.b0 = 1.0 / denomH;
        filter2L.b1 = -2.0 / denomH;
        filter2L.b2 = 1.0 / denomH;
        filter2L.a1 = 2.0 * (Kh2 - 1.0) / denomH;
        filter2L.a2 = (1.0 - Kh / Qh + Kh2) / denomH;

        filter2R = filter2L;

        filter1L.Reset(); filter1R.Reset();
        filter2L.Reset(); filter2R.Reset();

        // 400ms momentary buffer = 0.4 * fs
        momentaryBufferSize = static_cast<size_t>(0.4 * fs);
        momentaryBufferL.assign(momentaryBufferSize, 0.0f);
        momentaryBufferR.assign(momentaryBufferSize, 0.0f);
        momentaryIndex = 0;

        // Reset accumulation arrays
        integratedBlocks.clear();
        lraShortTermBlocks.clear();
        integratedBlocks.reserve(36000); // 10 hours at 100ms interval
        lraShortTermBlocks.reserve(36000);

        blocksCounter = 0;
        accumulatedSumL = 0.0;
        accumulatedSumR = 0.0;
    }

    // Process a block of stereo samples (real-time safe)
    void ProcessBlock(const float* left, const float* right, size_t numSamples) {
        for (size_t i = 0; i < numSamples; ++i) {
            // Apply K-weighting filters
            float kL = filter2L.Process(filter1L.Process(left[i]));
            float kR = filter2R.Process(filter1R.Process(right[i]));

            // Store squared values in 400ms ring buffer
            float sqL = kL * kL;
            float sqR = kR * kR;

            // Subtract old value and add new value to accumulated sum for fast O(1) sliding sum
            accumulatedSumL += sqL - momentaryBufferL[momentaryIndex];
            accumulatedSumR += sqR - momentaryBufferR[momentaryIndex];

            momentaryBufferL[momentaryIndex] = sqL;
            momentaryBufferR[momentaryIndex] = sqR;

            momentaryIndex = (momentaryIndex + 1) % momentaryBufferSize;
        }

        // Calculate Momentary Loudness (400ms average)
        double meanSqL = accumulatedSumL / momentaryBufferSize;
        double meanSqR = accumulatedSumR / momentaryBufferSize;
        
        // BS.1770 channel weighting: Left (1.0), Right (1.0)
        double sumMeanSq = meanSqL + meanSqR;
        if (sumMeanSq < 1e-12) sumMeanSq = 1e-12; // Prevent log10(0)
        
        float mB = -0.691f + 10.0f * std::log10(sumMeanSq);
        currentMomentaryLufs.store(std::max(-80.0f, mB), std::memory_order_relaxed);

        // Periodically record statistics (every 100ms = 4800 samples at 48kHz)
        blocksCounter += numSamples;
        const size_t intervalSamples = static_cast<size_t>(0.1 * fs); // 100ms
        if (blocksCounter >= intervalSamples) {
            blocksCounter -= intervalSamples;

            // Record momentary block for Integrated and LRA calculations
            double currentSum = sumMeanSq;
            integratedBlocks.push_back(currentSum);

            // Record Short-Term blocks (last 3 seconds = 30 intervals of 100ms)
            if (integratedBlocks.size() >= 30) {
                double stSum = 0.0;
                size_t stStart = integratedBlocks.size() - 30;
                for (size_t j = stStart; j < integratedBlocks.size(); ++j) {
                    stSum += integratedBlocks[j];
                }
                stSum /= 30.0;
                
                float stB = -0.691f + 10.0f * std::log10(stSum);
                currentShortTermLufs.store(std::max(-80.0f, stB), std::memory_order_relaxed);

                lraShortTermBlocks.push_back(stSum);
            } else {
                currentShortTermLufs.store(std::max(-80.0f, mB), std::memory_order_relaxed);
            }
        }
    }

    // Call periodically from non-audio control thread to perform heavy gating and LRA math
    void CalculateGatedLoudness(float& outIntegratedLufs, float& outLra) {
        if (integratedBlocks.empty()) {
            outIntegratedLufs = -70.0f;
            outLra = 0.0f;
            return;
        }

        // --- Integrated Loudness Gating (BS.1770-4 Section 4) ---
        // Step 1: Absolute threshold gate (-70 LUFS)
        const double absGateLimit = std::pow(10.0, (-70.0 + 0.691) / 10.0);
        double absGatedSum = 0.0;
        size_t absGatedCount = 0;

        for (double val : integratedBlocks) {
            if (val >= absGateLimit) {
                absGatedSum += val;
                absGatedCount++;
            }
        }

        if (absGatedCount == 0) {
            outIntegratedLufs = -70.0f;
            outLra = 0.0f;
            return;
        }

        // Step 2: Relative threshold gate (-10 dB below mean of absolute gated blocks)
        double absMean = absGatedSum / absGatedCount;
        double relGateLimit = absMean * 0.1; // -10 dB is exactly 1/10th scale in linear power

        double finalSum = 0.0;
        size_t finalCount = 0;

        for (double val : integratedBlocks) {
            if (val >= absGateLimit && val >= relGateLimit) {
                finalSum += val;
                finalCount++;
            }
        }

        if (finalCount == 0) {
            outIntegratedLufs = -70.0f;
        } else {
            double finalMean = finalSum / finalCount;
            float intL = -0.691f + 10.0f * std::log10(finalMean);
            outIntegratedLufs = std::max(-70.0f, intL);
        }

        // --- Loudness Range (LRA) calculation (EBU Tech 3342) ---
        if (lraShortTermBlocks.size() < 30) { // Require at least 3 seconds of short-term data
            outLra = 0.0f;
            return;
        }

        // Step 1: Apply absolute threshold gate (-70 LUFS) to short-term blocks
        std::vector<double> lraGated;
        lraGated.reserve(lraShortTermBlocks.size());
        for (double val : lraShortTermBlocks) {
            if (val >= absGateLimit) {
                lraGated.push_back(val);
            }
        }

        if (lraGated.size() < 10) {
            outLra = 0.0f;
            return;
        }

        // Step 2: Apply relative threshold gate (-20 dB below mean of absolute gated ST blocks)
        double lraAbsSum = std::accumulate(lraGated.begin(), lraGated.end(), 0.0);
        double lraAbsMean = lraAbsSum / lraGated.size();
        double lraRelGateLimit = lraAbsMean * 0.01; // -20 dB is exactly 1/100th scale in linear power

        std::vector<float> lraLoudnesses;
        lraLoudnesses.reserve(lraGated.size());

        for (double val : lraGated) {
            if (val >= lraRelGateLimit) {
                lraLoudnesses.push_back(-0.691f + 10.0f * std::log10(val));
            }
        }

        if (lraLoudnesses.size() < 10) {
            outLra = 0.0f;
            return;
        }

        // Step 3: Find 10th and 95th percentiles of gated loudnesses
        std::sort(lraLoudnesses.begin(), lraLoudnesses.end());
        
        size_t idx10 = static_cast<size_t>(0.10 * (lraLoudnesses.size() - 1));
        size_t idx95 = static_cast<size_t>(0.95 * (lraLoudnesses.size() - 1));
        
        outLra = lraLoudnesses[idx95] - lraLoudnesses[idx10];
    }

    float GetMomentaryLufs() const { return currentMomentaryLufs.load(std::memory_order_relaxed); }
    float GetShortTermLufs() const { return currentShortTermLufs.load(std::memory_order_relaxed); }

private:
    double fs = 48000.0;
    
    // K-weighting filters
    Biquad filter1L, filter1R;
    Biquad filter2L, filter2R;

    // Sliding window buffer for Momentary (400ms)
    size_t momentaryBufferSize = 0;
    std::vector<float> momentaryBufferL;
    std::vector<float> momentaryBufferR;
    size_t momentaryIndex = 0;
    double accumulatedSumL = 0.0;
    double accumulatedSumR = 0.0;

    // History for Integrated Gated Loudness & LRA
    std::vector<double> integratedBlocks; // 100ms interval blocks
    std::vector<double> lraShortTermBlocks; // 3-second average blocks recorded every 100ms
    size_t blocksCounter = 0;

    // Atomic meters
    std::atomic<float> currentMomentaryLufs{ -80.0f };
    std::atomic<float> currentShortTermLufs{ -80.0f };
};

} // namespace LoudLock

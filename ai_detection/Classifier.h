#pragma once
#include "../core/Types.h"
#include "../dsp/Filters.h"
#include <cmath>
#include <algorithm>

namespace LoudLock {

class ContentClassifier {
public:
    ContentClassifier() {
        Reset(48000.0);
    }

    void Reset(double sampleRate) {
        fs = sampleRate;
        
        // Setup filters for spectral centroid approximation (HF/LF ratio)
        // LF Filter: Low-pass at 400 Hz (captures voice fundamentals and bass)
        lpFilter.CalculateCoefficients(BiquadFilter::Type::LowPass, fs, 400.0, 0.0, 0.707);
        // HF Filter: High-pass at 4000 Hz (captures sibilance, air, cymbals, noise)
        hpFilter.CalculateCoefficients(BiquadFilter::Type::HighPass, fs, 4000.0, 0.0, 0.707);

        lpFilter.Reset();
        hpFilter.Reset();

        // Statistical accumulation
        zcrAccumulator = 0;
        lfEnergyAccumulator = 0.0f;
        hfEnergyAccumulator = 0.0f;
        rmsAccumulator = 0.0f;
        peakAccumulator = 0.0f;
        samplesProcessed = 0;

        // Long-term history for classification smoothing
        currentClass = ContentClass::Silence;
        historyIdx = 0;
        for (int i = 0; i < HistorySize; ++i) {
            classHistory[i] = ContentClass::Silence;
        }
    }

    // Process a block of stereo samples and compile statistical features (real-time safe)
    void ProcessBlock(const float* left, const float* right, size_t numSamples) {
        for (size_t i = 0; i < numSamples; ++i) {
            float mono = 0.5f * (left[i] + right[i]);
            float absMono = std::abs(mono);

            // 1. ZCR (Zero-Crossing Rate) tracking
            if (samplesProcessed > 0) {
                // Check if sign has changed relative to previous sample
                if ((mono >= 0.0f && prevSample < 0.0f) || (mono < 0.0f && prevSample >= 0.0f)) {
                    zcrAccumulator++;
                }
            }
            prevSample = mono;

            // 2. Spectral centroid filter tracking
            float lf = lpFilter.Process(mono);
            float hf = hpFilter.Process(mono);

            lfEnergyAccumulator += lf * lf;
            hfEnergyAccumulator += hf * hf;

            // 3. Peak and RMS tracking
            rmsAccumulator += mono * mono;
            if (absMono > peakAccumulator) {
                peakAccumulator = absMono;
            }

            samplesProcessed++;
        }

        // Periodically run classification decision tree (every 256 samples = ~5.3ms at 48kHz)
        if (samplesProcessed >= 256) {
            RunClassifier();
        }
    }

    ContentClass GetCurrentClass() const { return currentClass; }

private:
    double fs = 48000.0;
    
    // Filters for spectral features
    BiquadFilter lpFilter;
    BiquadFilter hpFilter;

    // Feature accumulators
    float prevSample = 0.0f;
    uint32_t zcrAccumulator = 0;
    float lfEnergyAccumulator = 0.0f;
    float hfEnergyAccumulator = 0.0f;
    float rmsAccumulator = 0.0f;
    float peakAccumulator = 0.0f;
    uint32_t samplesProcessed = 0;

    // Classification states
    ContentClass currentClass = ContentClass::Silence;
    static constexpr int HistorySize = 10; // Smoothing window (10 blocks of 256 samples = ~50ms)
    ContentClass classHistory[HistorySize]{};
    int historyIdx = 0;

    void RunClassifier() {
        // Compute finalized block features
        float normZcr = static_cast<float>(zcrAccumulator) / samplesProcessed; // 0.0 to 1.0
        float meanRms = std::sqrt(rmsAccumulator / samplesProcessed);
        
        float crestFactor = 1.0f;
        if (meanRms > 1e-5f) {
            crestFactor = peakAccumulator / meanRms;
        }

        float hfLfRatio = 0.0f;
        if (lfEnergyAccumulator > 1e-8f) {
            hfLfRatio = hfEnergyAccumulator / lfEnergyAccumulator;
        }

        // Reset accumulators immediately
        zcrAccumulator = 0;
        lfEnergyAccumulator = 0.0f;
        hfEnergyAccumulator = 0.0f;
        rmsAccumulator = 0.0f;
        peakAccumulator = 0.0f;
        samplesProcessed = 0;

        // --- Decision Tree Classification Logic ---
        ContentClass blockClass = ContentClass::Silence;

        if (meanRms < 0.001f) { // Below -60 dBFS
            blockClass = ContentClass::Silence;
        } else {
            if (normZcr > 0.35f && hfLfRatio > 1.8f) {
                // High zero-crossings and high-frequency dominance indicate crowd applause or heavy ambient noise
                if (crestFactor < 2.0f) {
                    blockClass = ContentClass::CrowdApplause;
                } else {
                    blockClass = ContentClass::AmbientNoise;
                }
            } else if (crestFactor > 3.5f) {
                // High dynamic range is characteristic of music transients
                blockClass = ContentClass::Music;
            } else if (crestFactor < 2.2f && hfLfRatio < 0.2f) {
                // Flat, steady signal with mostly low frequencies points to ambient HVAC / room rumble
                blockClass = ContentClass::AmbientNoise;
            } else {
                // Moderate crest factor, high vocal-range coherence indicates speech
                blockClass = ContentClass::Speech;
            }
        }

        // Smooth classification using a majority vote over our history buffer
        // This prevents high-frequency switching or "fluttering" between states
        classHistory[historyIdx] = blockClass;
        historyIdx = (historyIdx + 1) % HistorySize;

        int votes[6]{0};
        for (int i = 0; i < HistorySize; ++i) {
            votes[static_cast<int>(classHistory[i])]++;
        }

        int maxVotes = 0;
        int winner = 0;
        for (int i = 0; i < 6; ++i) {
            if (votes[i] > maxVotes) {
                maxVotes = votes[i];
                winner = i;
            }
        }

        currentClass = static_cast<ContentClass>(winner);
    }
};

} // namespace LoudLock

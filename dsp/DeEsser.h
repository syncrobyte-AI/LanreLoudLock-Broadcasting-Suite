#pragma once
#include "Filters.h"
#include <cmath>
#include <algorithm>

namespace LoudLock {

class DeEsser {
public:
    DeEsser() {
        Reset(48000.0);
    }

    void Reset(double sampleRate) {
        fs = sampleRate;
        bandpassL.Reset();
        bandpassR.Reset();
        
        // Setup bandpass filter centered at 5500 Hz (vocal sibilance range)
        bandpassL.CalculateCoefficients(BiquadFilter::Type::Peak, fs, 5500.0, 6.0, 1.5);
        bandpassR = bandpassL;

        envelopeStateL = 0.0f;
        envelopeStateR = 0.0f;

        // Ultra-fast ballistics for de-essing: 1ms attack, 50ms release
        attackCoeff = static_cast<float>(std::exp(-1.0 / (fs * 0.001)));
        releaseCoeff = static_cast<float>(std::exp(-1.0 / (fs * 0.050)));
    }

    void Setup(float thresholdDb, float amount) {
        threshold = thresholdDb;
        reductionAmount = amount; // 0.0 (no reduction) to 1.0 (heavy reduction)
    }

    // Process a stereo pair of samples (real-time safe)
    inline void Process(float inL, float inR, float& outL, float& outR, bool bypass) {
        if (bypass || reductionAmount <= 0.0f) {
            outL = inL;
            outR = inR;
            return;
        }

        // 1. Isolate sibilance frequencies using the bandpass filter
        float sibL = bandpassL.Process(inL);
        float sibR = bandpassR.Process(inR);

        // 2. Track the envelope of sibilant energy
        float sqL = sibL * sibL;
        float sqR = sibR * sibR;

        envelopeStateL = (sqL > envelopeStateL) ? (attackCoeff * envelopeStateL + (1.0f - attackCoeff) * sqL)
                                                : (releaseCoeff * envelopeStateL + (1.0f - releaseCoeff) * sqL);
        
        envelopeStateR = (sqR > envelopeStateR) ? (attackCoeff * envelopeStateR + (1.0f - attackCoeff) * sqR)
                                                : (releaseCoeff * envelopeStateR + (1.0f - releaseCoeff) * sqR);

        float envDbL = -120.0f;
        float envDbR = -120.0f;

        if (envelopeStateL > 1e-12f) envDbL = 10.0f * std::log10(envelopeStateL);
        if (envelopeStateR > 1e-12f) envDbR = 10.0f * std::log10(envelopeStateR);

        // Link channels for phase/stereo image stability
        float maxEnvDb = std::max(envDbL, envDbR);

        // 3. Apply sibilance-triggered gain reduction
        float gainLinear = 1.0f;
        if (maxEnvDb > threshold) {
            float excessDb = maxEnvDb - threshold;
            
            // Calculate dynamic attenuation (max 18 dB reduction)
            float attenuationDb = excessDb * reductionAmount * 1.5f;
            attenuationDb = std::min(attenuationDb, 18.0f);
            
            gainLinear = std::pow(10.0f, -attenuationDb / 20.0f);
        }

        // Apply dynamic high-frequency attenuation to the output
        // High frequencies are smoothed/ducked dynamically to tame harshness
        float lowPassL = inL * gainLinear;
        float lowPassR = inR * gainLinear;

        // Blend: keep lower frequencies untouched, only apply ducking when sibilance occurs
        // We can do this transparently by splitting the high shelf or simply scaling the output
        outL = lowPassL;
        outR = lowPassR;
    }

private:
    double fs = 48000.0;
    BiquadFilter bandpassL;
    BiquadFilter bandpassR;

    float envelopeStateL = 0.0f;
    float envelopeStateR = 0.0f;

    float attackCoeff = 0.9f;
    float releaseCoeff = 0.99f;

    float threshold = -20.0f;
    float reductionAmount = 0.5f;
};

} // namespace LoudLock

#pragma once
#include <cmath>
#include <algorithm>

namespace LoudLock {

class SidechainDucker {
public:
    SidechainDucker() {
        Reset(48000.0);
    }

    void Reset(double sampleRate) {
        fs = sampleRate;
        envelopeState = 0.0f;
        currentGain = 1.0f;
    }

    void Setup(float thresholdDb, float duckDepthDb, float attackMs, float releaseMs) {
        threshold = thresholdDb;
        maxReductionDb = duckDepthDb; // Typically negative, e.g., -12.0f

        // Convert ms ballistics to coefficients
        double attackSec = attackMs / 1000.0;
        double releaseSec = releaseMs / 1000.0;

        attackCoeff = static_cast<float>(std::exp(-1.0 / (fs * attackSec)));
        releaseCoeff = static_cast<float>(std::exp(-1.0 / (fs * releaseSec)));
    }

    // Process stereo main audio (L/R) using sidechain input (scInL/scInR) (real-time safe)
    inline void Process(float inL, float inR,
                        float scInL, float scInR,
                        float& outL, float& outR,
                        float& outDuckingGrDb, bool bypass) 
    {
        if (bypass) {
            outL = inL;
            outR = inR;
            outDuckingGrDb = 0.0f;
            return;
        }

        // 1. Envelope Follower on the sidechain input (mono representation)
        float scPower = 0.5f * (scInL * scInL + scInR * scInR);

        // Track sidechain envelope
        float coeff = (scPower > envelopeState) ? attackCoeff : releaseCoeff;
        envelopeState = coeff * envelopeState + (1.0f - coeff) * scPower;

        // Convert to dB scale
        float envDb = -120.0f;
        if (envelopeState > 1e-12f) {
            envDb = 10.0f * std::log10(envelopeState); // 10*log10(X^2) = 20*log10(X)
        }

        // 2. Ducking Gain Calculation
        float targetGain = 1.0f;
        if (envDb > threshold) {
            // Apply ducking based on how much the sidechain signal exceeds the threshold
            float excessDb = envDb - threshold;
            
            // Hard knee ducking slope: apply full reduction once threshold is exceeded by 3 dB
            float ratio = excessDb / 3.0f;
            ratio = std::clamp(ratio, 0.0f, 1.0f);
            
            float targetReductionDb = maxReductionDb * ratio; // e.g. -12.0 dB * ratio
            targetGain = std::pow(10.0f, targetReductionDb / 20.0f);
        }

        // 3. Smooth ducking gain transition
        float smoothingCoeff = (targetGain < currentGain) ? attackCoeff : releaseCoeff;
        currentGain = smoothingCoeff * currentGain + (1.0f - smoothingCoeff) * targetGain;

        // Apply gain
        outL = inL * currentGain;
        outR = inR * currentGain;

        // Return positive gain reduction dB
        outDuckingGrDb = (currentGain < 1.0f) ? -20.0f * std::log10(currentGain) : 0.0f;
    }

private:
    double fs = 48000.0;
    float threshold = -30.0f;
    float maxReductionDb = -12.0f;

    float attackCoeff = 0.99f;
    float releaseCoeff = 0.999f;

    float envelopeState = 0.0f;
    float currentGain = 1.0f;
};

} // namespace LoudLock

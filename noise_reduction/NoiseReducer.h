#pragma once
#include "../dsp/Filters.h"
#include <cmath>
#include <algorithm>

namespace LoudLock {

class NoiseReducer {
public:
    NoiseReducer() {
        Reset(48000.0);
    }

    void Reset(double sampleRate) {
        fs = sampleRate;

        // Crossover filters to split into 4 bands:
        // Band 0 (Bass): HP 20Hz, LP 150Hz
        // Band 1 (Low-Mid): HP 150Hz, LP 1200Hz
        // Band 2 (High-Mid): HP 1200Hz, LP 6000Hz
        // Band 3 (Treble): HP 6000Hz
        lp1L.CalculateCoefficients(BiquadFilter::Type::LowPass, fs, 150.0, 0.0, 0.707);
        lp1R = lp1L;
        hp1L.CalculateCoefficients(BiquadFilter::Type::HighPass, fs, 150.0, 0.0, 0.707);
        hp1R = hp1L;

        lp2L.CalculateCoefficients(BiquadFilter::Type::LowPass, fs, 1200.0, 0.0, 0.707);
        lp2R = lp2L;
        hp2L.CalculateCoefficients(BiquadFilter::Type::HighPass, fs, 1200.0, 0.0, 0.707);
        hp2R = hp2L;

        lp3L.CalculateCoefficients(BiquadFilter::Type::LowPass, fs, 6000.0, 0.0, 0.707);
        lp3R = lp3L;
        hp3L.CalculateCoefficients(BiquadFilter::Type::HighPass, fs, 6000.0, 0.0, 0.707);
        hp3R = hp3L;

        lp1L.Reset(); lp1R.Reset(); hp1L.Reset(); hp1R.Reset();
        lp2L.Reset(); lp2R.Reset(); hp2L.Reset(); hp2R.Reset();
        lp3L.Reset(); lp3R.Reset(); hp3L.Reset(); hp3R.Reset();

        // Ballistics & trackers
        for (int b = 0; b < 4; ++b) {
            envelope[b] = 0.0f;
            noiseFloor[b] = 0.0001f; // Initialize with a low estimate
            noiseFloorTimer[b] = 0;
            currentGain[b] = 1.0f;
        }

        // Fast tracking ballistics: 5ms attack, 40ms release
        attackCoeff = static_cast<float>(std::exp(-1.0 / (fs * 0.005)));
        releaseCoeff = static_cast<float>(std::exp(-1.0 / (fs * 0.040)));

        // Noise floor tracker: release slow drift upward, fast track downward
        noiseDecayCoeff = static_cast<float>(std::exp(-1.0 / (fs * 4.0))); // 4-second minimum statistics window
    }

    void Setup(float amount, float nrProfileType) {
        nrAmount = amount; // 0.0 to 1.0
        profileType = nrProfileType; // 0 = Auto-adaptive, 1 = Bass focus, 2 = High focus
    }

    // Process stereo sample (real-time safe)
    inline void Process(float inL, float inR, float& outL, float& outR, float& outNoiseGrDb, bool bypass) {
        if (bypass || nrAmount <= 0.0f) {
            outL = inL;
            outR = inR;
            outNoiseGrDb = 0.0f;
            return;
        }

        // 1. Split into 4 bands using 2nd-order Linkwitz-Riley crossovers
        float lowHighL = hp1L.Process(inL);
        float lowHighR = hp1R.Process(inR);
        float b0L = lp1L.Process(inL); // Bass band (0-150Hz)
        float b0R = lp1R.Process(inR);

        float midTrebleL = hp2L.Process(lowHighL);
        float midTrebleR = hp2R.Process(lowHighR);
        float b1L = lp2L.Process(lowHighL); // Low-Mid band (150-1200Hz)
        float b1R = lp2R.Process(lowHighR);

        float b3L = hp3L.Process(midTrebleL); // Treble band (6000Hz+)
        float b3R = hp3R.Process(midTrebleR);
        float b2L = lp3L.Process(midTrebleL); // High-Mid band (1200-6000Hz)
        float b2R = lp3R.Process(midTrebleR);

        float bandsL[4] = { b0L, b1L, b2L, b3L };
        float bandsR[4] = { b0R, b1R, b2R, b3R };

        float maxGr = 0.0f;

        // 2. Apply Adaptive Expansion on each band
        for (int b = 0; b < 4; ++b) {
            float rectL = bandsL[b] * bandsL[b];
            float rectR = bandsR[b] * bandsR[b];
            float power = 0.5f * (rectL + rectR);

            // Envelope follower
            envelope[b] = (power > envelope[b]) ? (attackCoeff * envelope[b] + (1.0f - attackCoeff) * power)
                                                : (releaseCoeff * envelope[b] + (1.0f - releaseCoeff) * power);

            // Adaptive minimum tracking (Minimum Statistics noise floor estimator)
            if (envelope[b] < noiseFloor[b]) {
                // Instantly track downward (we found a quieter point, likely silence)
                noiseFloor[b] = envelope[b];
            } else {
                // Slowly drift noise floor upward in case background noise levels change
                noiseFloor[b] = noiseDecayCoeff * noiseFloor[b] + (1.0f - noiseDecayCoeff) * envelope[b];
            }

            // Guard against zero noisefloor
            if (noiseFloor[b] < 1e-10f) noiseFloor[b] = 1e-10f;

            // Compute expansion gain
            float gain = 1.0f;
            float snr = envelope[b] / noiseFloor[b];

            // If signal is close to or below the noise floor, apply expansion
            if (snr < 4.0f) { // Threshold: Signal-to-noise ratio < 6 dB
                // Heavy expansion if signal is fully in the noise floor
                float expansionFactor = snr / 4.0f; // 0.0 to 1.0
                expansionFactor = std::clamp(expansionFactor, 0.0f, 1.0f);

                // Target nr depth (default max -15 dB)
                float maxNR = -15.0f * nrAmount;
                
                // Adjust profile focus (Bass/HVAC vs. Hiss)
                if (profileType == 1.0f && b == 0) maxNR *= 1.3f; // Heavy Bass rumble cut
                if (profileType == 2.0f && b == 3) maxNR *= 1.3f; // Heavy Hiss cut

                float nrLinear = std::pow(10.0f, maxNR / 20.0f);
                
                // Interpolate between full reduction and unity gain
                float targetGain = nrLinear + (1.0f - nrLinear) * expansionFactor;
                
                // Smooth gain transition
                currentGain[b] = 0.995f * currentGain[b] + 0.005f * targetGain;
            } else {
                currentGain[b] = 0.995f * currentGain[b] + 0.005f * 1.0f;
            }

            // Track max gain reduction
            float grDb = -20.0f * std::log10(currentGain[b]);
            if (grDb > maxGr) maxGr = grDb;

            // Apply gain to bands
            bandsL[b] *= currentGain[b];
            bandsR[b] *= currentGain[b];
        }

        // 3. Sum the bands back together (perfect flat phase due to zero crossovers)
        outL = bandsL[0] + bandsL[1] + bandsL[2] + bandsL[3];
        outR = bandsR[0] + bandsR[1] + bandsR[2] + bandsR[3];
        outNoiseGrDb = maxGr;
    }

private:
    double fs = 48000.0;

    // Zero-phase crossovers
    BiquadFilter lp1L, lp1R, hp1L, hp1R;
    BiquadFilter lp2L, lp2R, hp2L, hp2R;
    BiquadFilter lp3L, lp3R, hp3L, hp3R;

    // Dynamics states
    float envelope[4]{};
    float noiseFloor[4]{};
    uint32_t noiseFloorTimer[4]{};
    float currentGain[4]{};

    float attackCoeff = 0.99f;
    float releaseCoeff = 0.999f;
    float noiseDecayCoeff = 0.99999f;

    float nrAmount = 0.5f;
    float profileType = 0.0f; // 0 = Auto, 1 = Bass, 2 = Hiss
};

} // namespace LoudLock

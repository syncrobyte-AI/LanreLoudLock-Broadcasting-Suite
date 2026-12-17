#pragma once
#include "Filters.h"
#include <cmath>
#include <algorithm>

namespace LoudLock {

class SingleBandCompressor {
public:
    SingleBandCompressor() {
        Reset(48000.0);
    }

    void Reset(double sampleRate) {
        fs = sampleRate;
        envelopeState = 0.0;
        gainReductionStateDb = 0.0;
    }

    void Setup(float thresholdDb, float ratio, float attackMs, float releaseMs, float makeupGainDb, float kneeWidthDb = 6.0f) {
        threshold = thresholdDb;
        this->ratio = ratio;
        makeup = makeupGainDb;
        kneeWidth = kneeWidthDb;

        // Convert ms to time constants in samples
        // alpha = exp(-1.0 / (fs * (ms / 1000.0)))
        double attackSec = attackMs / 1000.0;
        double releaseSec = releaseMs / 1000.0;

        attackCoeff = static_cast<float>(std::exp(-1.0 / (fs * attackSec)));
        releaseCoeff = static_cast<float>(std::exp(-1.0 / (fs * releaseSec)));
    }

    // Process a stereo pair of samples (feedforward RMS compression)
    inline void Process(float inL, float inR, float& outL, float& outR, float& outGainReductionDb) {
        // 1. Level Detection: compute RMS input power
        float inputPower = 0.5f * (inL * inL + inR * inR);
        
        // Dynamic envelope follower with attack/release
        float coeff = (inputPower > envelopeState) ? attackCoeff : releaseCoeff;
        envelopeState = coeff * envelopeState + (1.0f - coeff) * inputPower;

        // Convert to dB scale
        float inputDb = -120.0f;
        if (envelopeState > 1e-12f) {
            inputDb = 10.0f * std::log10(envelopeState); // 10*log10(RMS^2) = 20*log10(RMS)
        }

        // 2. Static Compression Curve with Soft Knee
        float targetDb = inputDb;
        if (kneeWidth > 0.0f && inputDb > (threshold - kneeWidth / 2.0f) && inputDb < (threshold + kneeWidth / 2.0f)) {
            // Soft-knee interpolation
            float diff = inputDb - threshold + kneeWidth / 2.0f;
            targetDb = inputDb + ((1.0f / ratio - 1.0f) * diff * diff) / (2.0f * kneeWidth);
        } else if (inputDb > threshold) {
            // Full compression above threshold
            targetDb = threshold + (inputDb - threshold) / ratio;
        }

        // Gain reduction needed
        float grDb = targetDb - inputDb; // Negative value

        // 3. Dynamic Smoothing of Gain Reduction (Ballistics)
        float smoothingCoeff = (grDb < gainReductionStateDb) ? attackCoeff : releaseCoeff;
        gainReductionStateDb = smoothingCoeff * gainReductionStateDb + (1.0f - smoothingCoeff) * grDb;

        // 4. Apply Gain (Linear Conversion)
        float totalGainDb = gainReductionStateDb + makeup;
        float gainLinear = std::pow(10.0f, totalGainDb / 20.0f);

        outL = inL * gainLinear;
        outR = inR * gainLinear;
        outGainReductionDb = -gainReductionStateDb; // Return positive reduction value
    }

private:
    double fs = 48000.0;
    float threshold = -20.0f;
    float ratio = 2.0f;
    float makeup = 0.0f;
    float kneeWidth = 6.0f;

    float attackCoeff = 0.99f;
    float releaseCoeff = 0.999f;

    float envelopeState = 0.0f;
    float gainReductionStateDb = 0.0f;
};

// 3-Band Compressor Engine using Linkwitz-Riley Crossover
class ThreeBandCompressor {
public:
    ThreeBandCompressor() {
        Reset(48000.0);
    }

    void Reset(double sampleRate) {
        fs = sampleRate;
        crossover.Reset();
        crossover.Setup(fs, 120.0, 3200.0); // Crossover frequencies: 120Hz and 3.2kHz
        compLow.Reset(fs);
        compMid.Reset(fs);
        compHigh.Reset(fs);
    }

    void SetupBand(int bandIdx, float thresholdDb, float ratio, float attackMs, float releaseMs, float makeupGainDb) {
        if (bandIdx == 0) {
            compLow.Setup(thresholdDb, ratio, attackMs, releaseMs, makeupGainDb, 8.0f); // Softer knee on bass
        } else if (bandIdx == 1) {
            compMid.Setup(thresholdDb, ratio, attackMs, releaseMs, makeupGainDb, 4.0f);
        } else if (bandIdx == 2) {
            compHigh.Setup(thresholdDb, ratio, attackMs, releaseMs, makeupGainDb, 4.0f);
        }
    }

    // Process a block of stereo audio (real-time safe)
    void ProcessBlock(const float* left, const float* right, float* outLeft, float* outRight, float& outMaxGainReductionDb, bool bypass) {
        if (bypass) {
            for (size_t i = 0; i < 256; ++i) { // Just direct copy
                outLeft[i] = left[i];
                outRight[i] = right[i];
            }
            outMaxGainReductionDb = 0.0f;
            return;
        }

        float maxGr = 0.0f;

        // Process sample-by-sample for real-time safety
        // In practice, this loop is highly optimized for pipelined execution
        for (size_t i = 0; i < 256; ++i) {
            float lowL, lowR, midL, midR, highL, highR;
            
            // 1. Crossover split
            crossover.Process(left[i], right[i], lowL, lowR, midL, midR, highL, highR);

            // 2. Compress each band
            float compLowL, compLowR, grLow;
            float compMidL, compMidR, grMid;
            float compHighL, compHighR, grHigh;

            compLow.Process(lowL, lowR, compLowL, compLowR, grLow);
            compMid.Process(midL, midR, compMidL, compMidR, grMid);
            compHigh.Process(highL, highR, compHighL, compHighR, grHigh);

            // 3. Sum the bands back together (Flat phase preservation due to LR4)
            outLeft[i] = compLowL + compMidL + compHighL;
            outRight[i] = compLowR + compMidR + compHighR;

            // Track max gain reduction
            float sampleMaxGr = std::max({grLow, grMid, grHigh});
            if (sampleMaxGr > maxGr) {
                maxGr = sampleMaxGr;
            }
        }

        outMaxGainReductionDb = maxGr;
    }

private:
    double fs = 48000.0;
    ThreeBandCrossover crossover;
    SingleBandCompressor compLow;
    SingleBandCompressor compMid;
    SingleBandCompressor compHigh;
};

} // namespace LoudLock

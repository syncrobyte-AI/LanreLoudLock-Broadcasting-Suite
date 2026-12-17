#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include <random>

namespace LoudLock {

class LookaheadLimiter {
public:
    static constexpr size_t DelaySize = 512; // Must accommodate 256-sample lookahead

    LookaheadLimiter() {
        Reset(48000.0);
    }

    void Reset(double sampleRate) {
        fs = sampleRate;
        lookaheadSamples = 256;
        
        // Initialize delay line
        for (int c = 0; c < 2; ++c) {
            delayBuffer[c].assign(DelaySize, 0.0f);
        }
        writeIdx = 0;

        // Initialize envelope buffer
        envelopeBuffer.assign(DelaySize, 0.0f);

        // Reset state
        currentGain = 1.0f;
        releaseCoeff = static_cast<float>(std::exp(-1.0 / (fs * 0.080))); // Default 80ms release

        // Setup oversamplers (taps and history) for envelope detection
        for (int c = 0; c < 2; ++c) {
            oversampleHistory[c].assign(12, 0.0f);
            oversampleWriteIdx[c] = 0;
        }

        // Setup Dither noise generator & filter states
        ditherGen.seed(1337);
        for (int c = 0; c < 2; ++c) {
            ditherError1[c] = 0.0f;
            ditherError2[c] = 0.0f;
        }
    }

    void Setup(float ceilingDb, float releaseMs, bool ditherEnabled) {
        ceilingLinear = std::pow(10.0f, ceilingDb / 20.0f);
        double releaseSec = releaseMs / 1000.0;
        releaseCoeff = static_cast<float>(std::exp(-1.0 / (fs * releaseSec)));
        enableDither = ditherEnabled;
    }

    // Process a block of stereo samples (256 samples per block, real-time safe)
    void ProcessBlock(const float* left, const float* right, float* outLeft, float* outRight, float& outMaxGainReductionDb) {
        float maxGr = 0.0f;

        // FIR interpolation coefficients for 4x oversampling (envelope path only)
        static constexpr float PolyCoeffs[4][12] = {
            { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f },
            { -0.015f, 0.026f, -0.048f, 0.088f, -0.170f, 0.852f, 0.354f, -0.125f, 0.062f, -0.034f, 0.019f, -0.009f },
            { -0.018f, 0.032f, -0.058f, 0.108f, -0.236f, 0.672f, 0.672f, -0.236f, 0.108f, -0.058f, 0.032f, -0.018f },
            { -0.009f, 0.019f, -0.034f, 0.062f, -0.125f, 0.354f, 0.852f, -0.170f, 0.088f, -0.048f, 0.026f, -0.015f }
        };

        for (size_t i = 0; i < 256; ++i) {
            // 1. Calculate K-weighted peak envelope using 4x oversampling
            // Feed sample to oversampling histories
            oversampleHistory[0][oversampleWriteIdx[0]] = left[i];
            oversampleHistory[1][oversampleWriteIdx[1]] = right[i];

            float maxSampleEnvelope = 0.0f;

            // Run 4x polyphase oversampler to check inter-sample peaks
            for (int phase = 0; phase < 4; ++phase) {
                float sumL = 0.0f;
                float sumR = 0.0f;
                int idxL = oversampleWriteIdx[0];
                int idxR = oversampleWriteIdx[1];

                for (int tap = 0; tap < 12; ++tap) {
                    sumL += oversampleHistory[0][idxL] * PolyCoeffs[phase][tap];
                    sumR += oversampleHistory[1][idxR] * PolyCoeffs[phase][tap];
                    
                    idxL = (idxL - 1 + 12) % 12;
                    idxR = (idxR - 1 + 12) % 12;
                }

                // Standard stereophonic linking (maximum of Left/Right True Peak)
                float absL = std::abs(sumL);
                float absR = std::abs(sumR);
                float peak = std::max(absL, absR);
                if (peak > maxSampleEnvelope) {
                    maxSampleEnvelope = peak;
                }
            }

            oversampleWriteIdx[0] = (oversampleWriteIdx[0] + 1) % 12;
            oversampleWriteIdx[1] = (oversampleWriteIdx[1] + 1) % 12;

            // 2. Put original sample in delay buffer, and peak envelope in envelope buffer
            size_t wIdx = (writeIdx + i) % DelaySize;
            delayBuffer[0][wIdx] = left[i];
            delayBuffer[1][wIdx] = right[i];
            envelopeBuffer[wIdx] = maxSampleEnvelope;
        }

        // 3. Lookahead envelope extraction and gain calculation
        for (size_t i = 0; i < 256; ++i) {
            size_t currIdx = (writeIdx + i) % DelaySize;
            
            // Scan lookahead window (256 samples in future) to find maximum peak
            float maxPeakInWindow = 0.0f;
            for (size_t k = 0; k < lookaheadSamples; ++k) {
                size_t scanIdx = (currIdx + k) % DelaySize;
                float peak = envelopeBuffer[scanIdx];
                if (peak > maxPeakInWindow) {
                    maxPeakInWindow = peak;
                }
            }

            // Calculate gain reduction factor needed for this peak
            float targetGain = 1.0f;
            if (maxPeakInWindow > ceilingLinear) {
                targetGain = ceilingLinear / maxPeakInWindow;
            }

            // Apply exponential decay release (attack is instantaneous by lookahead design)
            if (targetGain < currentGain) {
                currentGain = targetGain; // Zero-attack clamp
            } else {
                currentGain = releaseCoeff * currentGain + (1.0f - releaseCoeff) * targetGain;
            }

            // Retrieve delayed sample (exactly 256 samples in the past relative to the lookahead scan)
            size_t delayedIdx = currIdx;
            float rawOutL = delayBuffer[0][delayedIdx] * currentGain;
            float rawOutR = delayBuffer[1][delayedIdx] * currentGain;

            // Apply Noise-Shaped TPDF Dither if enabled (for CD/16-bit or streaming export resolution)
            if (enableDither) {
                outLeft[i] = ApplyDither(0, rawOutL);
                outRight[i] = ApplyDither(1, rawOutR);
            } else {
                outLeft[i] = rawOutL;
                outRight[i] = rawOutR;
            }

            // Calculate Gain Reduction in dB
            float grDb = 0.0f;
            if (currentGain < 1.0f) {
                grDb = -20.0f * std::log10(currentGain);
            }
            if (grDb > maxGr) {
                maxGr = grDb;
            }
        }

        // Advance write pointer for next block
        writeIdx = (writeIdx + 256) % DelaySize;
        outMaxGainReductionDb = maxGr;
    }

private:
    double fs = 48000.0;
    size_t lookaheadSamples = 256;

    // Delay buffers
    std::vector<float> delayBuffer[2];
    std::vector<float> envelopeBuffer;
    size_t writeIdx = 0;

    // Oversampling buffers for envelope lookahead
    std::vector<float> oversampleHistory[2];
    int oversampleWriteIdx[2]{};

    // Compressor parameters
    float ceilingLinear = 0.794f; // Default -2 dBFS ceiling
    float releaseCoeff = 0.999f;
    float currentGain = 1.0f;
    bool enableDither = true;

    // Dither PRNG & Filter States
    std::mt19937 ditherGen;
    float ditherError1[2]{};
    float ditherError2[2]{};

    // Apply TPDF dither and 2nd-order high-pass noise shaping
    inline float ApplyDither(int channel, float sample) {
        // Generate uniform random floats in [-1, 1]
        // Summing two independent uniform distributions yields triangular dither
        std::uniform_real_distribution<float> dist(-0.5f, 0.5f);
        float r1 = dist(ditherGen);
        float r2 = dist(ditherGen);
        float tpdfNoise = (r1 + r2) / 32768.0f; // Scale to 16-bit LSB (approx -96 dBFS)

        // Noise shaping feedback filter (High-pass 2nd-order)
        // Error = sample_in - sample_out
        float shapedNoise = tpdfNoise + 1.62f * ditherError1[channel] - 0.78f * ditherError2[channel];
        float ditheredSample = sample + shapedNoise;

        // Perform virtual 16-bit quantization (simulating output transmission resolution)
        float quantized = std::round(ditheredSample * 32768.0f) / 32768.0f;

        // Record errors
        ditherError2[channel] = ditherError1[channel];
        ditherError1[channel] = ditheredSample - quantized;

        return quantized;
    }
};

} // namespace LoudLock

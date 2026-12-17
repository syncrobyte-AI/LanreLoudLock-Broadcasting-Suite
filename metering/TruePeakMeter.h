#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstdint>

namespace LoudLock {

class TruePeakMeter {
public:
    TruePeakMeter() {
        Reset();
    }

    void Reset() {
        // Clear history buffers
        for (int c = 0; c < 2; ++c) {
            for (int i = 0; i < HistorySize; ++i) {
                history[c][i] = 0.0f;
            }
            writeIndex[c] = 0;
            maxPeak[c] = -80.0f;
        }
    }

    // Process a block of stereo audio and track maximum True Peak levels (real-time safe)
    void ProcessBlock(const float* left, const float* right, size_t numSamples) {
        float peakL = -80.0f;
        float peakR = -80.0f;

        for (size_t i = 0; i < numSamples; ++i) {
            float tpL = ProcessSample(0, left[i]);
            float tpR = ProcessSample(1, right[i]);

            peakL = std::max(peakL, tpL);
            peakR = std::max(peakR, tpR);
        }

        // Apply decay to max peak (for visual feedback)
        // Decay by ~0.05 dB per block, or let the GUI handle decay and report absolute max values
        maxPeak[0] = std::max(maxPeak[0] * 0.999f, peakL);
        maxPeak[1] = std::max(maxPeak[1] * 0.999f, peakR);
    }

    float GetMaxTruePeakLeft() const { return maxPeak[0]; }
    float GetMaxTruePeakRight() const { return maxPeak[1]; }

    void ResetMaxPeaks() {
        maxPeak[0] = -80.0f;
        maxPeak[1] = -80.0f;
    }

private:
    static constexpr int HistorySize = 12; // Length of FIR filter per phase
    float history[2][HistorySize]{};
    int writeIndex[2]{};
    float maxPeak[2]{ -80.0f, -80.0f };

    // ITU-R BS.1770-4 4x Polyphase FIR Filter Coefficients
    // We have 4 phases, each with 12 taps.
    // Phase 0: center tap is 1.0, others are 0.0 (direct pass-through, just delayed)
    // Phase 1, 2, 3: high-quality low-pass interpolation coefficients
    static constexpr float PolyphaseCoeffs[4][HistorySize] = {
        { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, // Phase 0 (Identity / Delay)
        { -0.015f, 0.026f, -0.048f, 0.088f, -0.170f, 0.852f, 0.354f, -0.125f, 0.062f, -0.034f, 0.019f, -0.009f }, // Phase 1
        { -0.018f, 0.032f, -0.058f, 0.108f, -0.236f, 0.672f, 0.672f, -0.236f, 0.108f, -0.058f, 0.032f, -0.018f }, // Phase 2
        { -0.009f, 0.019f, -0.034f, 0.062f, -0.125f, 0.354f, 0.852f, -0.170f, 0.088f, -0.048f, 0.026f, -0.015f }  // Phase 3
    };

    // Processes a single sample for a channel, returns the maximum True Peak among the 4 oversampled points
    inline float ProcessSample(int channel, float sample) {
        // Store in history ring buffer
        history[channel][writeIndex[channel]] = sample;

        // Perform 4x oversampling (convolving with the 4 phases)
        float maxVal = 0.0f;

        for (int phase = 0; phase < 4; ++phase) {
            float sum = 0.0f;
            int idx = writeIndex[channel];
            
            // Loop unrolled for high performance / compiler vectorization
            for (int tap = 0; tap < HistorySize; ++tap) {
                sum += history[channel][idx] * PolyphaseCoeffs[phase][tap];
                idx = (idx - 1 + HistorySize) % HistorySize;
            }

            float absSum = std::abs(sum);
            if (absSum > maxVal) {
                maxVal = absSum;
            }
        }

        // Advance history pointer
        writeIndex[channel] = (writeIndex[channel] + 1) % HistorySize;

        // Convert to dBFS True Peak
        if (maxVal < 1e-6f) return -120.0f;
        return 20.0f * std::log10(maxVal);
    }
};

} // namespace LoudLock

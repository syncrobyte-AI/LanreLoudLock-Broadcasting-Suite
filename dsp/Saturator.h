#pragma once
#include <cmath>
#include <algorithm>

namespace LoudLock {

class HarmonicSaturator {
public:
    HarmonicSaturator() = default;

    // Apply soft saturation to a stereo pair of samples (real-time safe)
    inline void Process(float inL, float inR, float& outL, float& outR, float driveDb, float mix, bool bypass) {
        if (bypass || mix <= 0.0f) {
            outL = inL;
            outR = inR;
            return;
        }

        // Convert drive dB to linear gain scaling factor
        float driveGain = std::pow(10.0f, driveDb / 20.0f);

        // Apply scaling
        float xL = inL * driveGain;
        float xR = inR * driveGain;

        // Hyperbolic tangent (tanh) soft clipping wave-shaper
        // tanh(x) is highly musical as it creates smooth, odd-harmonic excitation
        float satL = std::tanh(xL);
        float satR = std::tanh(xR);

        // Rescale output to match the signal density and avoid huge volume boosts
        // Scale back by dividing by tanh(driveGain) to ensure peak unity gain is preserved
        float normalizationScale = std::tanh(driveGain);
        if (normalizationScale > 1e-4f) {
            satL /= normalizationScale;
            satR /= normalizationScale;
        }

        // Dry / Wet crossfade
        outL = (1.0f - mix) * inL + mix * satL;
        outR = (1.0f - mix) * inR + mix * satR;
    }
};

} // namespace LoudLock

#pragma once
#include <cmath>
#include <algorithm>

namespace LoudLock {

class RealTimeCrossfader {
public:
    RealTimeCrossfader() {
        Reset(48000.0);
    }

    void Reset(double sampleRate) {
        fs = sampleRate;
        crossfadeSamples = static_cast<size_t>(0.050 * fs); // 50ms transition
        currentSampleIdx = 0;
        inTransition = false;
        
        targetMode = 0.0f; // 0 = Speech, 1 = Music
        currentModeVal = 0.0f;
    }

    // Set target state: 0.0 = Speech Mode processing, 1.0 = Music Mode processing
    void SetTargetState(float targetState) {
        if (targetState != targetMode) {
            targetMode = targetState;
            inTransition = true;
            currentSampleIdx = 0;
        }
    }

    // Process a single sample pair, crossfading between speechChain and musicChain outputs
    inline void Process(float speechL, float speechR,
                        float musicL, float musicR,
                        float& outL, float& outR) 
    {
        if (!inTransition) {
            if (targetMode == 1.0f) { // Fully Music
                outL = musicL;
                outR = musicR;
                currentModeVal = 1.0f;
            } else { // Fully Speech
                outL = speechL;
                outR = speechR;
                currentModeVal = 0.0f;
            }
            return;
        }

        // Calculate progress parameter t in [0.0, 1.0]
        float t = static_cast<float>(currentSampleIdx) / crossfadeSamples;
        t = std::clamp(t, 0.0f, 1.0f);

        // If target is Speech, we are fading from 1.0 down to 0.0
        // If target is Music, we are fading from 0.0 up to 1.0
        float currentT = (targetMode == 1.0f) ? t : (1.0f - t);

        // Equal-Power Sine / Cosine Crossfade
        // sum(gains^2) = sin^2(x) + cos^2(x) = 1.0 (Maintains 100% constant power)
        float angle = currentT * static_cast<float>(M_PI / 2.0);
        float gainMusic = std::sin(angle);
        float gainSpeech = std::cos(angle);

        outL = speechL * gainSpeech + musicL * gainMusic;
        outR = speechR * gainSpeech + musicR * gainMusic;

        currentModeVal = currentT;

        // Advance sample index
        currentSampleIdx++;
        if (currentSampleIdx >= crossfadeSamples) {
            inTransition = false;
            currentModeVal = targetMode;
        }
    }

    bool IsInTransition() const { return inTransition; }
    float GetCurrentModeValue() const { return currentModeVal; }

private:
    double fs = 48000.0;
    size_t crossfadeSamples = 2400;
    size_t currentSampleIdx = 0;
    bool inTransition = false;

    float targetMode = 0.0f; // 0 = Speech, 1 = Music
    float currentModeVal = 0.0f; // Tracks current crossfade state [0, 1]
};

} // namespace LoudLock

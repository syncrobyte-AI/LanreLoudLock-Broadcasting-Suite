#pragma once
#include <cmath>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace LoudLock {

class BiquadFilter {
public:
    enum class Type {
        LowPass,
        HighPass,
        LowShelf,
        HighShelf,
        Peak
    };

    BiquadFilter() {
        Reset();
    }

    void Reset() {
        z1 = 0.0f;
        z2 = 0.0f;
    }

    inline float Process(float input) {
        // Direct Form II Transposed structure
        double out = b0 * input + z1;
        z1 = b1 * input - a1 * out + z2;
        z2 = b2 * input - a2 * out;
        return static_cast<float>(out);
    }

    void CalculateCoefficients(Type type, double sampleRate, double freq, double gainDb, double q) {
        double w0 = 2.0 * M_PI * freq / sampleRate;
        double cosW0 = std::cos(w0);
        double sinW0 = std::sin(w0);
        double alpha = sinW0 / (2.0 * q);
        double A = std::pow(10.0, gainDb / 40.0); // For shelf/peak EQ

        double a0_raw = 1.0;

        switch (type) {
            case Type::LowPass:
                b0 = (1.0 - cosW0) / 2.0;
                b1 = 1.0 - cosW0;
                b2 = (1.0 - cosW0) / 2.0;
                a0_raw = 1.0 + alpha;
                a1 = -2.0 * cosW0;
                a2 = 1.0 - alpha;
                break;

            case Type::HighPass:
                b0 = (1.0 + cosW0) / 2.0;
                b1 = -(1.0 + cosW0);
                b2 = (1.0 + cosW0) / 2.0;
                a0_raw = 1.0 + alpha;
                a1 = -2.0 * cosW0;
                a2 = 1.0 - alpha;
                break;

            case Type::Peak:
                b0 = 1.0 + alpha * A;
                b1 = -2.0 * cosW0;
                b2 = 1.0 - alpha * A;
                a0_raw = 1.0 + alpha / A;
                a1 = -2.0 * cosW0;
                a2 = 1.0 - alpha / A;
                break;

            case Type::LowShelf: {
                double sqrtA = std::sqrt(A);
                double shelfAlpha = sinW0 / 2.0 * std::sqrt((A + 1.0 / A) * (1.0 / q - 1.0) + 2.0);
                b0 = A * ((A + 1.0) - (A - 1.0) * cosW0 + 2.0 * sqrtA * shelfAlpha);
                b1 = 2.0 * A * ((A - 1.0) - (A + 1.0) * cosW0);
                b2 = A * ((A + 1.0) - (A - 1.0) * cosW0 - 2.0 * sqrtA * shelfAlpha);
                a0_raw = (A + 1.0) + (A - 1.0) * cosW0 + 2.0 * sqrtA * shelfAlpha;
                a1 = -2.0 * ((A - 1.0) + (A + 1.0) * cosW0);
                a2 = (A + 1.0) + (A - 1.0) * cosW0 - 2.0 * sqrtA * shelfAlpha;
                break;
            }

            case Type::HighShelf: {
                double sqrtA = std::sqrt(A);
                double shelfAlpha = sinW0 / 2.0 * std::sqrt((A + 1.0 / A) * (1.0 / q - 1.0) + 2.0);
                b0 = A * ((A + 1.0) + (A - 1.0) * cosW0 + 2.0 * sqrtA * shelfAlpha);
                b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cosW0);
                b2 = A * ((A + 1.0) + (A - 1.0) * cosW0 - 2.0 * sqrtA * shelfAlpha);
                a0_raw = (A + 1.0) - (A - 1.0) * cosW0 + 2.0 * sqrtA * shelfAlpha;
                a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cosW0);
                a2 = (A + 1.0) - (A - 1.0) * cosW0 - 2.0 * sqrtA * shelfAlpha;
                break;
            }
        }

        // Normalize by a0
        b0 /= a0_raw;
        b1 /= a0_raw;
        b2 /= a0_raw;
        a1 /= a0_raw;
        a2 /= a0_raw;
    }

private:
    double b0 = 1.0, b1 = 0.0, b2 = 0.0;
    double a1 = 0.0, a2 = 0.0;
    double z1 = 0.0f, z2 = 0.0f;
};

// 4th-Order Linkwitz-Riley Filter stage (LP or HP)
// Formed by cascading two identical 2nd-order Butterworth filters in series
class LinkwitzRiley4 {
public:
    void Reset() {
        stage1.Reset();
        stage2.Reset();
    }

    void Setup(BiquadFilter::Type type, double sampleRate, double freq) {
        // For a 4th-order Linkwitz-Riley, the cascaded 2nd-order Butterworth filters
        // must have a Q of exactly 0.7071 (1/sqrt(2))
        stage1.CalculateCoefficients(type, sampleRate, freq, 0.0, 0.7071067811865476);
        stage2 = stage1;
    }

    inline float Process(float input) {
        return stage2.Process(stage1.Process(input));
    }

private:
    BiquadFilter stage1;
    BiquadFilter stage2;
};

// 3-Band Linkwitz-Riley Crossover (Low, Mid, High)
class ThreeBandCrossover {
public:
    void Reset() {
        lpLow1L.Reset(); lpLow1R.Reset();
        hpLow1L.Reset(); hpLow1R.Reset();
        lpHigh1L.Reset(); lpHigh1R.Reset();
        hpHigh1L.Reset(); hpHigh1R.Reset();
    }

    void Setup(double sampleRate, double lowCutoff, double highCutoff) {
        fs = sampleRate;
        fcLow = lowCutoff;
        fcHigh = highCutoff;

        // Splitting Low / Mid+High
        lpLow1L.Setup(BiquadFilter::Type::LowPass, fs, fcLow);
        lpLow1R.Setup(BiquadFilter::Type::LowPass, fs, fcLow);
        hpLow1L.Setup(BiquadFilter::Type::HighPass, fs, fcLow);
        hpLow1R.Setup(BiquadFilter::Type::HighPass, fs, fcLow);

        // Splitting Mid / High
        lpHigh1L.Setup(BiquadFilter::Type::LowPass, fs, fcHigh);
        lpHigh1R.Setup(BiquadFilter::Type::LowPass, fs, fcHigh);
        hpHigh1L.Setup(BiquadFilter::Type::HighPass, fs, fcHigh);
        hpHigh1R.Setup(BiquadFilter::Type::HighPass, fs, fcHigh);
    }

    // Split input stereo samples into 3 stereo bands (real-time safe)
    void Process(float inL, float inR,
                 float& outLowL, float& outLowR,
                 float& outMidL, float& outMidR,
                 float& outHighL, float& outHighR) 
    {
        // 1. Split into Low and MidHigh
        float lowL = lpLow1L.Process(inL);
        float lowR = lpLow1R.Process(inR);
        
        float midHighL = hpLow1L.Process(inL);
        float midHighR = hpLow1R.Process(inR);

        // 2. Split MidHigh into Mid and High
        float midL = lpHigh1L.Process(midHighL);
        float midR = lpHigh1R.Process(midHighR);

        float highL = hpHigh1L.Process(midHighL);
        float highR = hpHigh1R.Process(midHighR);

        // Assign to outputs
        outLowL = lowL;
        outLowR = lowR;
        outMidL = midL;
        outMidR = midR;
        outHighL = highL;
        outHighR = highR;
    }

private:
    double fs = 48000.0;
    double fcLow = 120.0;
    double fcHigh = 3200.0;

    // Filters for Low/Mid split
    LinkwitzRiley4 lpLow1L, lpLow1R;
    LinkwitzRiley4 hpLow1L, hpLow1R;

    // Filters for Mid/High split
    LinkwitzRiley4 lpHigh1L, lpHigh1R;
    LinkwitzRiley4 hpHigh1L, hpHigh1R;
};

} // namespace LoudLock

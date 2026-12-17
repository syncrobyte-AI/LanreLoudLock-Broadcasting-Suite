#include "../core/Types.h"
#include "../core/LockFreeQueue.h"
#include "../metering/TruePeakMeter.h"
#include "../dsp/Limiter.h"
#include <iostream>
#include <cassert>
#include <cmath>

using namespace LoudLock;

// Test 1: Lock-Free SPSC Queue
void TestLockFreeQueue() {
    std::cout << "[TEST] Running LockFreeQueue validation...";
    LockFreeQueue<int, 8> queue;
    
    assert(queue.IsEmpty());
    assert(queue.Size() == 0);

    // Push 4 elements
    assert(queue.Push(10));
    assert(queue.Push(20));
    assert(queue.Push(30));
    assert(queue.Push(40));

    assert(!queue.IsEmpty());
    assert(queue.Size() == 4);

    int val = 0;
    assert(queue.Pop(val) && val == 10);
    assert(queue.Pop(val) && val == 20);
    assert(queue.Pop(val) && val == 30);
    assert(queue.Pop(val) && val == 40);

    assert(queue.IsEmpty());
    std::cout << " PASSED!\n";
}

// Test 2: 4x Oversampling True Peak Detector
void TestTruePeakOversampling() {
    std::cout << "[TEST] Running 4x Polyphase True Peak Filter validation...";
    TruePeakMeter meter;
    meter.Reset();

    // Generate an Inter-Sample Peak (ISP) signal.
    // A sine wave sampled exactly at the Nyquist limit where sample peaks occur at 0, 
    // but the analog wave has its absolute peak exactly in-between the samples!
    // Samples: [0.0, 1.0, 0.0, -1.0, 0.0, 1.0, ...]
    // The True Peak value of this is +3 dBFS (approx 1.414 linear amplitude).
    float sampleBlockL[64]{};
    float sampleBlockR[64]{};

    for (int i = 0; i < 64; ++i) {
        if (i % 4 == 0) {
            sampleBlockL[i] = 0.0f;
        } else if (i % 4 == 1) {
            sampleBlockL[i] = 1.0f;
        } else if (i % 4 == 2) {
            sampleBlockL[i] = 0.0f;
        } else {
            sampleBlockL[i] = -1.0f;
        }
        sampleBlockR[i] = sampleBlockL[i];
    }

    meter.ProcessBlock(sampleBlockL, sampleBlockR, 64);
    
    float peakL = meter.GetMaxTruePeakLeft();
    
    // Assert that we detected an inter-sample peak well above the sample peak of 0.0 dB (1.0)
    // 1.414 (which is +3.01 dB) should be detected perfectly
    assert(peakL > 2.5f); // Must be close to +3 dBTP
    std::cout << " PASSED! (Detected ISP at " << peakL << " dBTP)\n";
}

// Test 3: Brickwall Limiter Enforcement
void TestLimiterCeiling() {
    std::cout << "[TEST] Running Lookahead Limiter Brickwall Enforcement validation...";
    LookaheadLimiter limiter;
    limiter.Reset(48000.0);
    
    // Setup brickwall ceiling at -2.0 dBTP
    float ceilingDb = -2.0f;
    limiter.Setup(ceilingDb, 80.0f, false);

    // Generate a hot signal (amplitude 4.0, which is approx +12 dBFS)
    float inputL[256]{};
    float inputR[256]{};
    for (int i = 0; i < 256; ++i) {
        inputL[i] = 4.0f * std::sin(2.0f * 3.14159f * 440.0f * i / 48000.0f);
        inputR[i] = inputL[i];
    }

    float outputL[256]{};
    float outputR[256]{};
    float maxGr = 0.0f;

    // Run limiting
    limiter.ProcessBlock(inputL, inputR, outputL, outputR, maxGr);

    // Verify output amplitudes
    float ceilingLinear = std::pow(10.0f, ceilingDb / 20.0f); // -2dB is ~0.794
    for (int i = 0; i < 256; ++i) {
        // Assert that no output sample exceeds the linear ceiling
        assert(std::abs(outputL[i]) <= (ceilingLinear + 0.01f));
        assert(std::abs(outputR[i]) <= (ceilingLinear + 0.01f));
    }

    std::cout << " PASSED! (Enforced ceiling, Peak: " << 20.0f * std::log10(std::abs(outputL[100])) << " dB)\n";
}

int main() {
    std::cout << "========================================================\n";
    std::cout << "  LANRE LOUDLOCK V4 - Automated DSP QA Test Suite \n";
    std::cout << "========================================================\n";
    
    TestLockFreeQueue();
    TestTruePeakOversampling();
    TestLimiterCeiling();

    std::cout << "\nALL DSP VERIFICATION TESTS PASSED SUCCESSFULLY!\n";
    return 0;
}

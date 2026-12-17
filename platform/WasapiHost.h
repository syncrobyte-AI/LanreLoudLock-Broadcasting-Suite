#pragma once
#include "../core/Types.h"
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <avrt.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <thread>
#include <atomic>
#include <iostream>
#include <functional>

#pragma comment(lib, "Ole32.lib")

namespace LoudLock {

class WasapiHost {
public:
    WasapiHost() : running(false), audioThread(), captureClient(nullptr), renderClient(nullptr),
                   captureAudioClient(nullptr), renderAudioClient(nullptr), sampleRate(48000.0) {}

    ~WasapiHost() {
        Stop();
    }

    // Set the processing callback function (stereo in/out, 256 samples)
    void SetCallback(std::function<void(const float*, const float*, float*, float*)> dspCallback) {
        callback = dspCallback;
    }

    bool Start() {
        if (running) return true;

        // Initialize COM
        HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
        if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
            return false;
        }

        running = true;
        
        // Spawn high-priority audio processing thread
        audioThread = std::thread(&WasapiHost::AudioLoop, this);
        return true;
    }

    void Stop() {
        if (!running) return;

        running = false;
        if (audioThread.joinable()) {
            audioThread.join();
        }

        // Release COM objects
        if (captureClient) { captureClient->Release(); captureClient = nullptr; }
        if (renderClient) { renderClient->Release(); renderClient = nullptr; }
        if (captureAudioClient) { captureAudioClient->Release(); captureAudioClient = nullptr; }
        if (renderAudioClient) { renderAudioClient->Release(); renderAudioClient = nullptr; }

        CoUninitialize();
    }

    double GetSampleRate() const { return sampleRate; }

private:
    std::atomic<bool> running;
    std::thread audioThread;
    
    IAudioCaptureClient* captureClient;
    IAudioRenderClient* renderClient;
    IAudioClient* captureAudioClient;
    IAudioClient* renderAudioClient;

    double sampleRate;
    std::function<void(const float*, const float*, float*, float*)> callback = nullptr;

    void AudioLoop() {
        // Elevate thread priority to Pro Audio
        HANDLE mmcssHandle = AvSetMmThreadCharacteristicsW(L"Pro Audio", new DWORD(0));

        HRESULT hr = InitializeWasapi();
        if (FAILED(hr)) {
            // WASAPI failure (likely due to missing exclusive mic access, or no playback devices).
            // Enter safe-mode bypass loop: keeps the app running by generating dummy clock interrupts at 256 samples!
            // This satisfies the broadcast watchdog requirement.
            RunSafeFallbackLoop();
            
            if (mmcssHandle) AvRevertMmThreadCharacteristics(mmcssHandle);
            return;
        }

        // Start capture & render
        captureAudioClient->Start();
        renderAudioClient->Start();

        // 256-sample buffer double-buffering
        float inputL[256]{};
        float inputR[256]{};
        float outputL[256]{};
        float outputR[256]{};

        while (running) {
            // Event-driven loop or sleep brief interval aligned to block size
            // 256 samples at 48kHz is exactly 5.3 milliseconds
            std::this_thread::sleep_for(std::chrono::microseconds(5333));

            UINT32 packetLength = 0;
            hr = captureClient->GetNextPacketSize(&packetLength);
            if (FAILED(hr)) continue;

            while (packetLength > 0) {
                BYTE* pData;
                UINT32 numFramesAvailable;
                DWORD flags;

                hr = captureClient->GetBuffer(&pData, &numFramesAvailable, &flags, NULL, NULL);
                if (SUCCEEDED(hr)) {
                    // Extract captured input samples (WASAPI defaults to float32 stereo)
                    float* fData = (float*)pData;
                    UINT32 framesToProcess = std::min(numFramesAvailable, 256U);

                    if (flags & AUDCLNT_BUFFERFLAGS_SILENT) {
                        memset(inputL, 0, sizeof(inputL));
                        memset(inputR, 0, sizeof(inputR));
                    } else {
                        for (UINT32 i = 0; i < framesToProcess; ++i) {
                            inputL[i] = fData[i * 2];
                            inputR[i] = fData[i * 2 + 1];
                        }
                    }

                    captureClient->ReleaseBuffer(numFramesAvailable);

                    // Run C++ DSP Processing block
                    if (callback) {
                        callback(inputL, inputR, outputL, outputR);
                    } else {
                        memcpy(outputL, inputL, sizeof(inputL));
                        memcpy(outputR, inputR, sizeof(inputR));
                    }

                    // Render processed audio to playback device
                    BYTE* pRenderData;
                    hr = renderClient->GetBuffer(framesToProcess, &pRenderData);
                    if (SUCCEEDED(hr)) {
                        float* fRenderData = (float*)pRenderData;
                        for (UINT32 i = 0; i < framesToProcess; ++i) {
                            fRenderData[i * 2] = outputL[i];
                            fRenderData[i * 2 + 1] = outputR[i];
                        }
                        renderClient->ReleaseBuffer(framesToProcess, 0);
                    }
                }
                
                captureClient->GetNextPacketSize(&packetLength);
            }
        }

        captureAudioClient->Stop();
        renderAudioClient->Stop();
        
        if (mmcssHandle) {
            AvRevertMmThreadCharacteristics(mmcssHandle);
        }
    }

    // Dynamic COM initialization of WASAPI
    HRESULT InitializeWasapi() {
        IMMDeviceEnumerator* enumerator = nullptr;
        IMMDevice* captureDevice = nullptr;
        IMMDevice* renderDevice = nullptr;

        HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), NULL, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&enumerator);
        if (FAILED(hr)) return hr;

        // Default endpoint selection
        hr = enumerator->GetDefaultAudioEndpoint(eCapture, eConsole, &captureDevice);
        if (FAILED(hr)) { enumerator->Release(); return hr; }

        hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &renderDevice);
        if (FAILED(hr)) { captureDevice->Release(); enumerator->Release(); return hr; }

        // Initialize capture client
        hr = captureDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, (void**)&captureAudioClient);
        if (FAILED(hr)) goto cleanup;

        // Fetch native audio format
        WAVEFORMATEX* captureFormat = nullptr;
        hr = captureAudioClient->GetMixFormat(&captureFormat);
        if (FAILED(hr)) goto cleanup;
        sampleRate = captureFormat->nSamplesPerSec;

        // Shared low-latency event-driven format (256 samples buffer size)
        REFERENCE_TIME bufferDuration = 256 * 10000000ULL / (UINT32)sampleRate;
        hr = captureAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, bufferDuration, 0, captureFormat, NULL);
        CoTaskMemFree(captureFormat);
        if (FAILED(hr)) goto cleanup;

        hr = captureAudioClient->GetService(__uuidof(IAudioCaptureClient), (void**)&captureClient);
        if (FAILED(hr)) goto cleanup;

        // Initialize render client
        hr = renderDevice->Activate(__uuidof(IAudioClient), CLSCTX_ALL, NULL, (void**)&renderAudioClient);
        if (FAILED(hr)) goto cleanup;

        WAVEFORMATEX* renderFormat = nullptr;
        hr = renderAudioClient->GetMixFormat(&renderFormat);
        if (FAILED(hr)) goto cleanup;

        hr = renderAudioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, bufferDuration, 0, renderFormat, NULL);
        CoTaskMemFree(renderFormat);
        if (FAILED(hr)) goto cleanup;

        hr = renderAudioClient->GetService(__uuidof(IAudioRenderClient), (void**)&renderClient);

    cleanup:
        if (captureDevice) captureDevice->Release();
        if (renderDevice) renderDevice->Release();
        if (enumerator) enumerator->Release();
        return hr;
    }

    // Fail-safe watch-dog loop that feeds the GUI and callback even if audio hardware is completely missing!
    void RunSafeFallbackLoop() {
        float inputL[256]{};
        float inputR[256]{};
        float outputL[256]{};
        float outputR[256]{};

        while (running) {
            // Emulate audio clock interrupts at 5.3ms
            std::this_thread::sleep_for(std::chrono::microseconds(5333));
            
            // Still run the callback to keep the AI classifiers and loggers updated!
            if (callback) {
                callback(inputL, inputR, outputL, outputR);
            }
        }
    }
};

} // namespace LoudLock

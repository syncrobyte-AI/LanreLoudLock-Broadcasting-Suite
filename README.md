# Lanre LoudLock v4 — Broadcasting Suite

**Lanre LoudLock v4** is a real-time C++17 broadcast loudness compliance and intelligent live audio protection suite for broadcast engineers, streaming operators, live sound engineers, house-of-worship media teams, and content creators.

---

## ✨ Key Features

- **Music Mode (`-14 LUFS`):** EQ, 3-band dynamics, and lookahead limiting tuned for live music and worship mixes.
- **Speech Mode (`-16 LUFS`):** Adaptive noise gate, EQ, de-esser, and fast leveling for spoken word and preaching.
- **Auto Mode (AI Detection):** Lightweight real-time content classification (`ai_detection/Classifier.h`) with smooth crossfades (`Crossfader.h`) between speech and music profiles.
- **Adaptive Noise Reduction:** Real-time HVAC, hum, rumble, and hiss reduction (`noise_reduction/NoiseReducer.h`).
- **Low-Latency Mode (`<5ms`):** Fast-path DSP monitoring for live engineers.
- **Broadcast Metering & Compliance Logging:** ITU-R BS.1770-4 / EBU R128 loudness and True Peak metering (`metering/`) with audit-ready **CSV** and **JSON** session compliance reports (`logging/ComplianceLogger.h`).
- **OSC + REST Remote Control:** Built-in Winsock control server (`network_api/ControlServer.h`) for Elgato Stream Deck and Bitfocus Companion automation.
- **Multi-Format Delivery:** Compiles as a Standalone Windows WASAPI app (`.exe`), VST2 plugin (`.dll`), and VST3 plugin (`.vst3`) with a GPU-accelerated HTML5/CSS/JS console UI (`gui/`).

---

## 📦 Build Targets

| Target | Output | Description |
| :--- | :--- | :--- |
| `LoudLockStandalone` | `Lanre LoudLock v4.exe` | Standalone Windows WASAPI host with embedded GUI console |
| `LoudLockVst2` | `Lanre LoudLock v4.dll` | Zero-dependency C++ VST2 plugin for OBS Studio & vMix |
| `LoudLockVst3` | `Lanre LoudLock v4.vst3` | Modular C++ VST3 plugin for DAWs (REAPER, Cubase, Studio One) & vMix |
| `LoudLockTests` | `Lanre LoudLock v4 Tests.exe` | Automated DSP verification test suite (`tests/DspTests.cpp`) |

---

## 🔨 Building from Source

### Prerequisites
- Windows 10 / 11 (64-bit, AVX2-capable CPU)
- Visual Studio (MSVC) with C++17 support
- CMake 3.15+

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

Built binaries are placed in `build/bin/`.

### Running DSP Verification Tests
```powershell
.\build\bin\Release\"Lanre LoudLock v4 Tests.exe"
```

---

## 🎛️ Broadcast Routing & Plugin Installation

- **Standalone + OBS/vMix:** Route Windows audio via a virtual cable (e.g., VB-Cable) from the WASAPI host into OBS Studio or vMix.
- **VST2 (`.dll`):** Copy `Lanre LoudLock v4.dll` to `C:\Program Files\VSTPlugins` (OBS) or `C:\Program Files\Steinberg\VSTPlugins` (vMix).
- **VST3 (`.vst3`):** Copy `Lanre LoudLock v4.vst3` to `C:\Program Files\Common Files\VST3`.

---

## 🌐 OSC & REST Control API

- **REST HTTP API (Port `9002`):**
  - `GET http://localhost:9002/api/meters` — Real-time LUFS, True Peak, and Gain Reduction telemetry
  - `POST http://localhost:9002/api/preset` — Switch active preset (body `0`–`9`)
- **OSC UDP Receiver (Port `9000`):**
  - `/loudlock/bypass` (float `0.0` or `1.0`)
  - `/loudlock/preset` (int `0`–`9`)

---

## 📖 Documentation

See [`Readme.txt`](Readme.txt) for the full portable package user guide and [`installer/installer.iss`](installer/installer.iss) for the Inno Setup installer script.

---

## 📫 Author & Contact

- **Author:** Lanre Adagba (SYNCROBYTE AI)
- **GitHub:** [@syncrobyte-AI](https://github.com/syncrobyte-AI)
- **Email:** [syncrobyte@outlook.com](mailto:syncrobyte@outlook.com)

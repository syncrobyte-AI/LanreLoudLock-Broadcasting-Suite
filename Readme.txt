================================================================================
  LANRE LOUDLOCK v4.0 - BROADCAST LOUDNESS & INTELLIGENT AUDIO SUITE
================================================================================
Copyright (c) 2026 Lanre LoudLock Inc. All rights reserved.
Official Web: https://www.lanreloudlock.com
Contact: support@lanreloudlock.com

Thank you for choosing Lanre LoudLock v4 - the definitive real-time broadcast
loudness management and intelligent live audio protection toolkit for 
broadcast engineers, streaming operators, live sound engineers, house of worship 
media teams, and content creators.

This suite is fully operational, real-time safe, and highly optimized, featuring:
- Music Mode (-14 LUFS target with EQ, 3-band dynamics, and lookahead limiting)
- Speech Mode (-16 LUFS target with adaptive gate, EQ, de-esser, and fast leveling)
- Auto Mode (Lightweight Real-time AI content classification & crossfades)
- Adaptive Noise Reduction (HVAC, hum, rumble, and hiss expander)
- Low Latency Mode (<5ms fast-path DSP monitoring)
- OSC + REST Control API for StreamDeck & Companion automation
- Audit-Ready CSV/JSON compliance session logging

================================================================================
1. PACKAGE CONTENTS
================================================================================
This Portable Package contains:
- [Lanre LoudLock v4.exe] : Standalone C++ WASAPI application with built-in GUI host.
- [Lanre LoudLock v4.dll] : Custom zero-dependency C++ VST2 plugin for OBS & vMix.
- [Lanre LoudLock v4.vst3] : Modular C++ VST3 plugin for DAWs and vMix.
- [/gui] : High-performance GPU-accelerated HTML5/CSS/JS visual console assets.
- [/presets] : Standard JSON factory presets.
- [Readme.txt] : This comprehensive user guide.

================================================================================
2. STANDALONE APPLICATION SETUP
================================================================================
The standalone application utilizes the native, low-latency Windows WASAPI audio 
driver to capture microphone/line input, process it through the DSP engine in
real-time, and playback the broadcast-safe signal to your output speakers/virtual cables.

How to run:
1. Double-click "Lanre LoudLock v4.exe".
2. The application will initialize the C++ DSP engine and automatically launch
   a gorgeous, borderless, hardware-accelerated broadcast dashboard.
3. If no hardware microphone is connected, it enters a fail-safe dry audio loop
   with simulated signals so you can explore the meters and parameters in real-time.
4. Open the console window running in the background to view live diagnostics
   and press ENTER to gracefully shut down the servers and logging systems.

================================================================================
3. BROADCAST ROUTING (OBS STUDIO, VMIX, VIRTUAL CABLES)
================================================================================
To route audio out of the standalone application into OBS Studio or vMix:
1. Install a virtual audio routing cable (such as VB-Cable or Virtual Audio Cable).
2. Configure the Windows Default Playback Device to "CABLE Input (VB-Audio Virtual Cable)".
3. In the Lanre LoudLock Standalone application, the WASAPI host will capture
   your microphone input and render the processed, compliant output to the
   "CABLE Input" virtual cable.
4. In OBS Studio or vMix, add an Audio Input Capture device and select 
   "CABLE Output (VB-Audio Virtual Cable)" as the source. 
   Your stream is now perfectly protected, leveling speech and music automatically!

To load the plugins directly inside OBS Studio or vMix:
- VST2 (.dll): Copy "Lanre LoudLock v4.dll" into your host VST scan folder:
  - For OBS Studio: Copy to "C:\Program Files\VSTPlugins"
  - For vMix: Copy to "C:\Program Files\Steinberg\VSTPlugins"
  Open your audio source's Filters panel, add a VST2.x Plug-in, and select
  "Lanre LoudLock v4" from the dropdown. Open the Plug-in Interface to load the GUI!

- VST3 (.vst3): Copy "Lanre LoudLock v4.vst3" to the official path:
  - "C:\Program Files\Common Files\VST3"
  All modern DAWs (Reaper, Cubase, Studio One) will scan and load the plugin instantly.

================================================================================
4. OSC + REST API REMOTE CONTROL
================================================================================
An embedded Winsock server runs in a dedicated background thread, exposing:
- REST HTTP API (Port 9002):
  - GET http://localhost:9002/api/meters : Fetches real-time LUFS, True Peak, and GR.
  - POST http://localhost:9002/api/preset : Passes body (0 to 9) to switch presets.
- OSC UDP Receiver (Port 9000):
  - Address "/loudlock/bypass", Type Tag ",f", Val (0.0 or 1.0)
  - Address "/loudlock/preset", Type Tag ",i", Val (0 to 9)
  Perfect for mapping Elgato StreamDeck buttons or Bitfocus Companion commands!

================================================================================
5. AUDIT-READY COMPLIANCE LOGGING
================================================================================
Every session generates comprehensive reports containing statistical gating and True 
Peak history, located in the local "/logs" folder or standard Windows AppData:
- session_compliance_report.csv : Standard spreadsheet format for broadcast audits.
- session_compliance_report.json : Structured database format for network archiving.

Meters gate blocks below -70 LUFS (absolute) and -10 dB below average (relative) 
to strictly comply with ITU-R BS.1770-4 EBU R128 logging requirements.
================================================================================

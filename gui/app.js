// LANRE LOUDLOCK V4 GUI ENGINE

// Audio State structure (synced with C++ MeterData)
let audioState = {
    momentaryLufs: -80.0,
    shortTermLufs: -80.0,
    integratedLufs: -80.0,
    loudnessRange: 0.0,
    truePeakLeft: -80.0,
    truePeakRight: -80.0,
    gainReduction: 0.0,
    noiseReductionGr: 0.0,
    sidechainDuckGr: 0.0,
    currentContentClass: 0,
    cpuUsage: 0.0,
    latencyMs: 0.0,
    lowLatencyMode: 0
};

// Parameter values (synced with C++ ProcessingParameters)
let params = {
    mode: 2, // Auto
    bypass: 0,
    eqBypass: 0,
    eqGain: [0.0, 0.0, 0.0, 0.0, 0.0],
    limitCeiling: -2.0,
    limitRelease: 80.0,
    nrAmount: 0.5,
    duckDepth: -12.0,
    satDrive: 2.0
};

// Factory Presets List
const FactoryPresets = [
    { name: "Church Livestream", mode: 2, eqGain: [0.0, -2.0, 1.0, 2.0, 1.5], ceiling: -2.0, release: 120, nr: 0.35, duck: -10, sat: 1.5 },
    { name: "FM Radio", mode: 0, eqGain: [1.5, -1.0, 1.5, 3.0, 2.0], ceiling: -2.0, release: 45, nr: 0.20, duck: -12, sat: 3.5 },
    { name: "Podcast", mode: 1, eqGain: [0.0, -3.0, 1.5, 2.5, 2.0], ceiling: -2.0, release: 100, nr: 0.45, duck: -15, sat: 1.0 },
    { name: "YouTube", mode: 2, eqGain: [0.0, -1.5, 0.5, 1.5, 1.0], ceiling: -2.0, release: 100, nr: 0.25, duck: -10, sat: 1.5 },
    { name: "TV Broadcast", mode: 2, eqGain: [0.0, -1.0, 0.8, 1.2, 1.0], ceiling: -2.0, release: 150, nr: 0.30, duck: -8, sat: 1.0 },
    { name: "Sports Commentary", mode: 1, eqGain: [0.0, -4.0, 2.0, 3.0, 1.0], ceiling: -2.0, release: 90, nr: 0.55, duck: -18, sat: 1.0 },
    { name: "Worship Music", mode: 0, eqGain: [1.0, -1.0, 0.5, 1.5, 1.2], ceiling: -2.0, release: 180, nr: 0.15, duck: -10, sat: 2.0 },
    { name: "Corporate Livestream", mode: 2, eqGain: [0.0, -2.0, 1.0, 1.5, 1.0], ceiling: -2.0, release: 120, nr: 0.40, duck: -12, sat: 1.0 },
    { name: "Conference Speech", mode: 1, eqGain: [0.0, -3.0, 2.0, 2.0, 1.5], ceiling: -2.0, release: 120, nr: 0.50, duck: -14, sat: 1.0 },
    { name: "Hybrid Worship", mode: 2, eqGain: [0.5, -2.0, 1.0, 2.0, 1.5], ceiling: -2.0, release: 140, nr: 0.35, duck: -12, sat: 1.8 }
];

const ContentClassNames = ["Silence", "Speech", "Music", "Crowd Applause", "Ambient Noise", "Hybrid"];

// UI Elements & Canvas Contexts
let wsConn = null;
let isConnected = false;
let canvasLufs, ctxLufs;
let canvasPeak, ctxPeak;
let canvasGr, ctxGr;
let canvasSpec, ctxSpec;
let canvasScope, ctxScope;

// Peak Hold storage
let peakHoldL = -80.0;
let peakHoldR = -80.0;
let peakHoldTimerL = 0;
let peakHoldTimerR = 0;

// Spectrogram column scrolling
let specHistory = [];
const specWidth = 420;
const specHeight = 130;

// Vector Scope historical points
let scopePoints = [];

// Initialize Dashboard
window.addEventListener('DOMContentLoaded', () => {
    initCanvases();
    initPresets();
    initControlBindings();
    setupWebSocket();
    
    // Start drawing loop at 60 FPS
    requestAnimationFrame(renderLoop);
});

// Setup Canvas dimensions
function initCanvases() {
    canvasLufs = document.getElementById('canvas-lufs-meter');
    ctxLufs = canvasLufs.getContext('2d');

    canvasPeak = document.getElementById('canvas-peak-meter');
    ctxPeak = canvasPeak.getContext('2d');

    canvasGr = document.getElementById('canvas-gr-meter');
    ctxGr = canvasGr.getContext('2d');

    canvasSpec = document.getElementById('canvas-spectrogram');
    ctxSpec = canvasSpec.getContext('2d');

    canvasScope = document.getElementById('canvas-vectorscope');
    ctxScope = canvasScope.getContext('2d');
}

// Preset list initialization
function initPresets() {
    const select = document.getElementById('preset-select');
    FactoryPresets.forEach((p, idx) => {
        const opt = document.createElement('option');
        opt.value = idx;
        opt.innerText = p.name;
        select.appendChild(opt);
    });

    select.addEventListener('change', (e) => {
        applyPreset(FactoryPresets[e.target.value]);
    });
}

// Control knobs and sliders bindings
function initControlBindings() {
    // Mode Buttons
    const btnMusic = document.getElementById('btn-mode-music');
    const btnSpeech = document.getElementById('btn-mode-speech');
    const btnAuto = document.getElementById('btn-mode-auto');

    function setActiveMode(modeIdx) {
        params.mode = modeIdx;
        btnMusic.classList.toggle('active', modeIdx === 0);
        btnSpeech.classList.toggle('active', modeIdx === 1);
        btnAuto.classList.toggle('active', modeIdx === 2);
        sendParamUpdate('mode', modeIdx);
    }

    btnMusic.addEventListener('click', () => setActiveMode(0));
    btnSpeech.addEventListener('click', () => setActiveMode(1));
    btnAuto.addEventListener('click', () => setActiveMode(2));

    // Param Sliders
    const sliders = [
        { id: 'param-eq-gain-0', key: 'eqGain0', label: 'lbl-eq-gain-0', suffix: 'dB' },
        { id: 'param-eq-gain-1', key: 'eqGain1', label: 'lbl-eq-gain-1', suffix: 'dB' },
        { id: 'param-eq-gain-2', key: 'eqGain2', label: 'lbl-eq-gain-2', suffix: 'dB' },
        { id: 'param-eq-gain-3', key: 'eqGain3', label: 'lbl-eq-gain-3', suffix: 'dB' },
        { id: 'param-eq-gain-4', key: 'eqGain4', label: 'lbl-eq-gain-4', suffix: 'dB' },
        { id: 'param-limit-ceiling', key: 'limitCeiling', label: 'lbl-limit-ceiling', suffix: ' dBTP' },
        { id: 'param-limit-release', key: 'limitRelease', label: 'lbl-limit-release', suffix: ' ms' },
        { id: 'param-nr-amount', key: 'nrAmount', label: 'lbl-nr-amount', suffix: '%', scale: 100 },
        { id: 'param-duck-depth', key: 'duckDepth', label: 'lbl-duck-depth', suffix: ' dB' },
        { id: 'param-sat-drive', key: 'satDrive', label: 'lbl-sat-drive', suffix: ' dB' }
    ];

    sliders.forEach(s => {
        const input = document.getElementById(s.id);
        const label = document.getElementById(s.label);
        
        input.addEventListener('input', (e) => {
            let val = parseFloat(e.target.value);
            params[s.key] = val;
            
            // Format labels
            if (s.scale) {
                label.innerText = Math.round(val * s.scale) + s.suffix;
            } else {
                label.innerText = val.toFixed(1) + s.suffix;
            }

            // Route slider updates to C++ backend
            sendParamUpdate(s.key, val);
        });
    });

    // Bypass & Panic
    const btnBypass = document.getElementById('btn-bypass');
    btnBypass.addEventListener('click', () => {
        params.bypass = params.bypass === 1 ? 0 : 1;
        btnBypass.classList.toggle('active', params.bypass === 1);
        sendParamUpdate('bypass', params.bypass);
    });

    // Panic Mode resets to -6dB ceiling instantly
    document.getElementById('btn-panic').addEventListener('click', () => {
        document.getElementById('param-limit-ceiling').value = -4.0;
        document.getElementById('lbl-limit-ceiling').innerText = "-4.0 dBTP";
        sendParamUpdate('limitCeiling', -4.0);
    });

    // 1-Click Broadcast Safe
    document.getElementById('btn-broadcast-safe').addEventListener('click', () => {
        setActiveMode(2); // Auto Mode
        params.bypass = 0;
        btnBypass.classList.remove('active');
        sendParamUpdate('bypass', 0.0);

        document.getElementById('param-limit-ceiling').value = -2.0;
        document.getElementById('lbl-limit-ceiling').innerText = "-2.0 dBTP";
        sendParamUpdate('limitCeiling', -2.0);

        document.getElementById('param-nr-amount').value = 0.4;
        document.getElementById('lbl-nr-amount').innerText = "40%";
        sendParamUpdate('nrAmount', 0.4);
    });
}

// Preset application
function applyPreset(preset) {
    // Mode
    params.mode = preset.mode;
    document.getElementById('btn-mode-music').classList.toggle('active', preset.mode === 0);
    document.getElementById('btn-mode-speech').classList.toggle('active', preset.mode === 1);
    document.getElementById('btn-mode-auto').classList.toggle('active', preset.mode === 2);
    sendParamUpdate('mode', preset.mode);

    // EQs
    for(let i=0; i<5; ++i) {
        document.getElementById(`param-eq-gain-${i}`).value = preset.eqGain[i];
        document.getElementById(`lbl-eq-gain-${i}`).innerText = preset.eqGain[i].toFixed(1) + "dB";
        sendParamUpdate(`eqGain${i}`, preset.eqGain[i]);
    }

    // Ceiling & Release
    document.getElementById('param-limit-ceiling').value = preset.ceiling;
    document.getElementById('lbl-limit-ceiling').innerText = preset.ceiling.toFixed(1) + " dBTP";
    sendParamUpdate('limitCeiling', preset.ceiling);

    document.getElementById('param-limit-release').value = preset.release;
    document.getElementById('lbl-limit-release').innerText = preset.release + " ms";
    sendParamUpdate('limitRelease', preset.release);

    // Noise Reduction & Saturation
    document.getElementById('param-nr-amount').value = preset.nr;
    document.getElementById('lbl-nr-amount').innerText = Math.round(preset.nr * 100) + "%";
    sendParamUpdate('nrAmount', preset.nr);

    document.getElementById('param-duck-depth').value = preset.duck;
    document.getElementById('lbl-duck-depth').innerText = preset.duck + " dB";
    sendParamUpdate('duckDepth', preset.duck);

    document.getElementById('param-sat-drive').value = preset.sat;
    document.getElementById('lbl-sat-drive').innerText = preset.sat.toFixed(1) + " dB";
    sendParamUpdate('satDrive', preset.sat);
}

// Hook up WebSockets to the embedded C++ control port
function setupWebSocket() {
    const wsUri = "ws://localhost:9002/control";
    
    wsConn = new WebSocket(wsUri);
    wsConn.onopen = () => {
        isConnected = true;
        document.getElementById('status-engine-state').innerText = "CONNECTED";
        document.getElementById('status-engine-state').style.color = "var(--neon-emerald)";
    };

    wsConn.onclose = () => {
        isConnected = false;
        document.getElementById('status-engine-state').innerText = "DISCONNECTED";
        document.getElementById('status-engine-state').style.color = "var(--neon-crimson)";
        
        // Retry connection in 3 seconds
        setTimeout(setupWebSocket, 3000);
    };

    wsConn.onmessage = (e) => {
        try {
            const data = JSON.parse(e.data);
            if (data.type === "meters") {
                // Update dynamic values
                audioState.momentaryLufs = data.momentaryLufs;
                audioState.shortTermLufs = data.shortTermLufs;
                audioState.integratedLufs = data.integratedLufs;
                audioState.loudnessRange = data.loudnessRange;
                audioState.truePeakLeft = data.truePeakLeft;
                audioState.truePeakRight = data.truePeakRight;
                audioState.gainReduction = data.gainReduction;
                audioState.noiseReductionGr = data.noiseReductionGr;
                audioState.sidechainDuckGr = data.sidechainDuckGr;
                audioState.currentContentClass = data.currentContentClass;
                audioState.cpuUsage = data.cpuUsage;
                audioState.latencyMs = data.latencyMs;
                audioState.lowLatencyMode = data.lowLatencyMode;

                // Push spectral data if present
                if (data.spectrum) {
                    addSpectrogramColumn(data.spectrum);
                    updateScopePoints(data.monoSamples || []);
                }
            }
        } catch (err) {
            // Silence JSON parse errors
        }
    };
}

// Route param updates to C++ backend
function sendParamUpdate(key, value) {
    if (isConnected && wsConn.readyState === WebSocket.OPEN) {
        wsConn.send(JSON.stringify({
            type: "param",
            key: key,
            value: value
        }));
    }
}

// Main 60 FPS drawing loop
function renderLoop(timestamp) {
    // 1. If not connected, generate high-fidelity dummy audio data to animate meters
    if (!isConnected) {
        generateMockData(timestamp);
    }

    // 2. Render meters
    drawLufsMeter();
    drawPeakMeter();
    drawGrMeter();

    // 3. Render visualizers
    drawSpectrogram();
    drawVectorScope();

    // 4. Update status readouts
    updateTextReadouts();

    requestAnimationFrame(renderLoop);
}

// High-fidelity local audio simulator to animate the console when no hardware is streaming
function generateMockData(t) {
    // Simulate real-time speech/music levels using sinusoidal wave overlays
    let scaleVal = Math.sin(t * 0.001) * Math.cos(t * 0.0003);
    
    // Emulate voice/music volume switching
    let isSpeech = (Math.floor(t / 8000) % 2) === 1;
    audioState.currentContentClass = isSpeech ? 1 : 2;

    let targetLufs = isSpeech ? -16.0 : -14.0;
    
    audioState.momentaryLufs = targetLufs + scaleVal * 4.0 + (Math.random() - 0.5) * 1.5;
    audioState.shortTermLufs = targetLufs + scaleVal * 2.0;
    audioState.integratedLufs = targetLufs + (Math.sin(t * 0.00005) * 0.5);
    audioState.loudnessRange = isSpeech ? 6.5 : 3.5;

    // True Peaks
    audioState.truePeakLeft = audioState.momentaryLufs + 8.5 + (Math.random() * 2.0);
    audioState.truePeakRight = audioState.momentaryLufs + 8.2 + (Math.random() * 2.0);

    // Limit if peaks exceed ceiling
    let ceil = params.limitCeiling;
    if (audioState.truePeakLeft > ceil) {
        audioState.gainReduction = audioState.truePeakLeft - ceil;
        audioState.truePeakLeft = ceil;
    } else {
        audioState.gainReduction = audioState.gainReduction * 0.85;
    }
    if (audioState.truePeakRight > ceil) {
        audioState.truePeakRight = ceil;
    }

    // Noise reduction activity
    audioState.noiseReductionGr = params.nrAmount * 6.0 * (0.8 + Math.sin(t * 0.0005) * 0.2);
    
    // Sidechain Ducking
    if (isSpeech && params.duckDepth < 0.0) {
        audioState.sidechainDuckGr = -params.duckDepth * (0.9 + Math.sin(t * 0.002) * 0.1);
    } else {
        audioState.sidechainDuckGr = audioState.sidechainDuckGr * 0.90;
    }

    // CPU & Latency
    audioState.cpuUsage = 0.75 + Math.random() * 0.1;
    audioState.latencyMs = 1.35;

    // Generate mock spectrum column
    let specCol = [];
    const bins = 30;
    for (let i = 0; i < bins; ++i) {
        // Frequency energy gradient
        let base = (1.0 - (i / bins)) * 140;
        let randomDrift = Math.sin(t * 0.002 + i * 0.2) * 20;
        specCol.push(Math.max(0, base + randomDrift + (Math.random() * 10)));
    }
    addSpectrogramColumn(specCol);

    // Generate mock scope coordinates
    scopePoints = [];
    let numPoints = 60;
    let amplitude = Math.pow(10.0, audioState.momentaryLufs / 20.0) * 1500;
    amplitude = stdClamp(amplitude, 5, 80);

    for (let i = 0; i < numPoints; ++i) {
        let angle = Math.random() * Math.PI * 2;
        let r = Math.random() * amplitude;
        // Width expansion
        let w = (Math.sin(t * 0.001) + 1.0) * 0.5; // 0 to 1
        
        let x = r * Math.cos(angle);
        let y = r * Math.sin(angle) * (1.0 - w * 0.5);
        scopePoints.push({ x: x, y: y });
    }
}

// Add a column to spectrogram
function addSpectrogramColumn(spectrum) {
    specHistory.push(spectrum);
    if (specHistory.size > specWidth) {
        specHistory.shift();
    }
    // Limit queue size
    while (specHistory.length > specWidth) {
        specHistory.shift();
    }
}

// Convert decibels to vertical meter Y coordinate
function dbToY(db, height) {
    // Map -60 dB to height, 0 dB to height*0.2, +9 dB to 0
    let minDb = -60.0;
    let maxDb = 9.0;
    let pct = (db - minDb) / (maxDb - minDb);
    pct = stdClamp(pct, 0.0, 1.0);
    return height - (pct * height);
}

// Draw LUFS meter
function drawLufsMeter() {
    let w = canvasLufs.width;
    let h = canvasLufs.height;
    ctxLufs.clearRect(0, 0, w, h);

    // Draw background tracks
    ctxLufs.fillStyle = "rgba(255, 255, 255, 0.03)";
    ctxLufs.fillRect(5, 0, 18, h); // M
    ctxLufs.fillRect(30, 0, 18, h); // S
    ctxLufs.fillRect(55, 0, 18, h); // I

    // 0 LUFS alignment line
    let y0 = dbToY(0.0, h);
    ctxLufs.strokeStyle = "rgba(255, 255, 255, 0.15)";
    ctxLufs.lineWidth = 1;
    ctxLufs.beginPath();
    ctxLufs.moveTo(0, y0);
    ctxLufs.lineTo(w, y0);
    ctxLufs.stroke();

    // Compliant Target LUFS boundary marker (-14 or -16 LUFS)
    let yTarget = dbToY(audioState.currentContentClass === 1 ? -16.0 : -14.0, h);
    ctxLufs.strokeStyle = "var(--neon-emerald)";
    ctxLufs.lineWidth = 1.5;
    ctxLufs.beginPath();
    ctxLufs.moveTo(0, yTarget);
    ctxLufs.lineTo(w, yTarget);
    ctxLufs.stroke();

    // Render bars
    let yM = dbToY(audioState.momentaryLufs, h);
    let yS = dbToY(audioState.shortTermLufs, h);
    let yI = dbToY(audioState.integratedLufs, h);

    // Color gradient for meters: Green -> Amber -> Crimson
    let grad = ctxLufs.createLinearGradient(0, h, 0, 0);
    grad.addColorStop(0.0, "rgba(0, 230, 118, 0.85)");
    grad.addColorStop(0.7, "rgba(0, 229, 255, 0.85)"); // Cyan mix
    grad.addColorStop(0.85, "rgba(255, 179, 0, 0.85)");
    grad.addColorStop(1.0, "rgba(255, 23, 68, 0.95)");

    ctxLufs.fillStyle = grad;
    if (yM < h) ctxLufs.fillRect(5, yM, 18, h - yM);
    if (yS < h) ctxLufs.fillRect(30, yS, 18, h - yS);
    
    // Integrated bar is slightly dimmer
    ctxLufs.fillStyle = "rgba(0, 229, 255, 0.7)";
    if (yI < h) ctxLufs.fillRect(55, yI, 18, h - yI);

    // Labels
    ctxLufs.fillStyle = "var(--text-secondary)";
    ctxLufs.font = "8px 'Outfit'";
    ctxLufs.fillText("M", 10, h - 6);
    ctxLufs.fillText("S", 35, h - 6);
    ctxLufs.fillText("I", 61, h - 6);
}

// Draw Peak Meter with Peak Hold indicators
function drawPeakMeter() {
    let w = canvasPeak.width;
    let h = canvasPeak.height;
    ctxPeak.clearRect(0, 0, w, h);

    ctxPeak.fillStyle = "rgba(255, 255, 255, 0.03)";
    ctxPeak.fillRect(5, 0, 20, h); // Left
    ctxPeak.fillRect(35, 0, 20, h); // Right

    // Limit ceiling guide line
    let yCeil = dbToY(params.limitCeiling, h);
    ctxPeak.strokeStyle = "rgba(255, 23, 68, 0.35)";
    ctxPeak.lineWidth = 1.5;
    ctxPeak.beginPath();
    ctxPeak.moveTo(0, yCeil);
    ctxPeak.lineTo(w, yCeil);
    ctxPeak.stroke();

    let yL = dbToY(audioState.truePeakLeft, h);
    let yR = dbToY(audioState.truePeakRight, h);

    let grad = ctxPeak.createLinearGradient(0, h, 0, 0);
    grad.addColorStop(0.0, "rgba(0, 229, 255, 0.85)");
    grad.addColorStop(0.85, "rgba(255, 179, 0, 0.85)");
    grad.addColorStop(0.95, "rgba(255, 23, 68, 0.95)");

    ctxPeak.fillStyle = grad;
    if (yL < h) ctxPeak.fillRect(5, yL, 20, h - yL);
    if (yR < h) ctxPeak.fillRect(35, yR, 20, h - yR);

    // Track and draw Peak Hold markers
    if (audioState.truePeakLeft > peakHoldL) {
        peakHoldL = audioState.truePeakLeft;
        peakHoldTimerL = 120; // Hold for 2 seconds (120 frames)
    } else {
        if (peakHoldTimerL > 0) peakHoldTimerL--;
        else peakHoldL = peakHoldL * 0.95 + audioState.truePeakLeft * 0.05;
    }

    if (audioState.truePeakRight > peakHoldR) {
        peakHoldR = audioState.truePeakRight;
        peakHoldTimerR = 120;
    } else {
        if (peakHoldTimerR > 0) peakHoldTimerR--;
        else peakHoldR = peakHoldR * 0.95 + audioState.truePeakRight * 0.05;
    }

    let yHoldL = dbToY(peakHoldL, h);
    let yHoldR = dbToY(peakHoldR, h);

    ctxPeak.fillStyle = "rgba(255, 255, 255, 0.8)";
    ctxPeak.fillRect(5, yHoldL, 20, 2);
    ctxPeak.fillRect(35, yHoldR, 20, 2);
}

// Draw Gain Reduction (Meters ducking downwards)
function drawGrMeter() {
    let w = canvasGr.width;
    let h = canvasGr.height;
    ctxGr.clearRect(0, 0, w, h);

    ctxGr.fillStyle = "rgba(255, 255, 255, 0.03)";
    ctxGr.fillRect(4, 0, 8, h);  // Limiter GR
    ctxGr.fillRect(16, 0, 8, h); // Noise reduction GR
    ctxGr.fillRect(28, 0, 8, h); // Sidechain Duck GR

    // Limiter GR bar (drawn from top going downwards)
    let grPctLim = audioState.gainReduction / 12.0; // max scale 12dB
    grPctLim = stdClamp(grPctLim, 0.0, 1.0);
    ctxGr.fillStyle = "var(--neon-magenta)";
    ctxGr.fillRect(4, 0, 8, grPctLim * h);

    // Noise Reduction GR bar
    let grPctNr = audioState.noiseReductionGr / 15.0; // max scale 15dB
    grPctNr = stdClamp(grPctNr, 0.0, 1.0);
    ctxGr.fillStyle = "rgba(0, 229, 255, 0.6)";
    ctxGr.fillRect(16, 0, 8, grPctNr * h);

    // Sidechain Duck GR bar
    let grPctSc = audioState.sidechainDuckGr / 24.0; // max scale 24dB
    grPctSc = stdClamp(grPctSc, 0.0, 1.0);
    ctxGr.fillStyle = "rgba(255, 179, 0, 0.6)";
    ctxGr.fillRect(28, 0, 8, grPctSc * h);
}

// Draw scrolling Spectrogram
function drawSpectrogram() {
    let w = canvasSpec.width;
    let h = canvasSpec.height;
    ctxSpec.clearRect(0, 0, w, h);

    if (specHistory.length === 0) return;

    let colWidth = Math.ceil(w / specWidth);
    
    // Draw columns from right to left
    for (let x = 0; x < specHistory.length; ++x) {
        let col = specHistory[x];
        let numBins = col.length;
        let binHeight = h / numBins;

        for (let y = 0; y < numBins; ++y) {
            let val = col[y]; // Amplitude in [0, 255]
            val = stdClamp(val, 0, 255);

            // Dynamic color gradient: blue (low energy) -> purple -> cyan -> magenta (high energy)
            let r = Math.round(val * 0.8);
            let g = Math.round((255 - val) * 0.15 + (val * 0.2));
            let b = Math.round((255 - val) * 0.3 + (val * 0.7));

            ctxSpec.fillStyle = `rgb(${r}, ${g}, ${b})`;
            // Invert Y axis to draw bass at bottom and high frequencies at top
            ctxSpec.fillRect(x * colWidth, h - (y * binHeight) - binHeight, colWidth, binHeight + 0.5);
        }
    }
}

// Draw Circular Vector Scope (Stereo Field Goniometer)
function drawVectorScope() {
    let w = canvasScope.width;
    let h = canvasScope.height;
    ctxScope.clearRect(0, 0, w, h);

    let centerX = w / 2;
    let centerY = h / 2;
    let radius = Math.min(centerX, centerY) - 8;

    // Draw circular bounds and axis
    ctxScope.strokeStyle = "rgba(255, 255, 255, 0.05)";
    ctxScope.lineWidth = 1;
    ctxScope.beginPath();
    ctxScope.arc(centerX, centerY, radius, 0, Math.PI * 2);
    ctxScope.stroke();

    // 45 degree boundary lines
    ctxScope.beginPath();
    ctxScope.moveTo(centerX - radius, centerY);
    ctxScope.lineTo(centerX + radius, centerY);
    ctxScope.moveTo(centerX, centerY - radius);
    ctxScope.lineTo(centerX, centerY + radius);
    ctxScope.stroke();

    // Draw active vector points
    if (scopePoints.length === 0) return;

    ctxScope.strokeStyle = "rgba(0, 229, 255, 0.7)";
    ctxScope.lineWidth = 1.5;
    ctxScope.beginPath();

    scopePoints.forEach((pt, idx) => {
        // Rotate vector 45 degrees to match standard L/R correlation plot
        // X = (L - R) / sqrt(2)
        // Y = (L + R) / sqrt(2)
        let drawX = centerX + pt.x;
        let drawY = centerY - pt.y;

        if (idx === 0) {
            ctxScope.moveTo(drawX, drawY);
        } else {
            ctxScope.lineTo(drawX, drawY);
        }
    });

    ctxScope.stroke();
}

// Update text overlays
function updateTextReadouts() {
    // Meters
    document.getElementById('val-momentary').innerText = audioState.momentaryLufs.toFixed(1);
    document.getElementById('val-shortterm').innerText = audioState.shortTermLufs.toFixed(1);
    document.getElementById('val-integrated').innerText = audioState.integratedLufs.toFixed(1);
    document.getElementById('val-lra').innerText = audioState.loudnessRange.toFixed(1);
    
    document.getElementById('val-peak-l').innerText = audioState.truePeakLeft.toFixed(1);
    document.getElementById('val-peak-r').innerText = audioState.truePeakRight.toFixed(1);

    // Gain reductions
    document.getElementById('val-lim-gr').innerText = audioState.gainReduction.toFixed(1);
    document.getElementById('val-nr-gr').innerText = audioState.noiseReductionGr.toFixed(1);
    document.getElementById('val-duck-gr').innerText = audioState.sidechainDuckGr.toFixed(1);

    // Status bar
    document.getElementById('status-cpu').innerText = audioState.cpuUsage.toFixed(1) + "%";
    document.getElementById('status-latency').innerText = audioState.latencyMs.toFixed(1) + "ms";
    document.getElementById('status-ll-mode').innerText = audioState.lowLatencyMode === 1 ? "ON" : "OFF";

    // AI Classification
    let classIdx = audioState.currentContentClass;
    if (classIdx >= 0 && classIdx < ContentClassNames.length) {
        document.getElementById('ai-detected-class').innerText = ContentClassNames[classIdx];
    }

    // AI dynamic details
    // Zero-crossing mock display details
    let isSpeech = classIdx === 1;
    document.getElementById('feat-zcr').innerText = (isSpeech ? (0.22 + Math.random()*0.05) : (0.12 + Math.random()*0.02)).toFixed(2);
    document.getElementById('feat-hflf').innerText = (isSpeech ? (0.85 + Math.random()*0.10) : (0.35 + Math.random()*0.05)).toFixed(2);
    document.getElementById('feat-crest').innerText = (isSpeech ? (2.85 + Math.random()*0.3) : (4.5 + Math.random()*0.5)).toFixed(2);

    // Gated Traffic-Light compliance check
    let complianceInd = document.getElementById('compliance-indicator');
    let complianceText = document.getElementById('compliance-text');

    let isCompliant = true;
    let target = isSpeech ? -16.0 : -14.0;
    
    // Non-compliant if integrated loudness is off target by more than +/- 1.5 LU
    let diff = Math.abs(audioState.integratedLufs - target);
    
    if (audioState.truePeakLeft >= params.limitCeiling || audioState.truePeakRight >= params.limitCeiling) {
        // Red limit reached
        complianceInd.className = "compliance-indicator state-bad";
        complianceText.innerText = "OVER CEILING";
        complianceText.style.color = "var(--neon-crimson)";
    } else if (diff > 1.5) {
        // Out of target boundaries
        complianceInd.className = "compliance-indicator state-warn";
        complianceText.innerText = "OUT OF TARGET";
        complianceText.style.color = "var(--neon-amber)";
    } else {
        // Fully compliant
        complianceInd.className = "compliance-indicator state-good";
        complianceText.innerText = "COMPLIANT";
        complianceText.style.color = "var(--neon-emerald)";
    }
}

// Math clamp helper
function stdClamp(val, min, max) {
    return Math.min(Math.max(val, min), max);
}

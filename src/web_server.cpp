#include "cs15/web_server.hpp"
#include "cs15/jpeg_encoder.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sstream>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace cs15 {

namespace {

// Minimal pure C++17 SHA-1 for RFC-6455 WebSocket handshake
void sha1(const uint8_t* data, size_t len, uint8_t out[20]) {
    uint32_t h0 = 0x67452301u, h1 = 0xEFCDAB89u, h2 = 0x98BADCFEu,
             h3 = 0x10325476u, h4 = 0xC3D2E1F0u;

    std::vector<uint8_t> msg(data, data + len);
    msg.push_back(0x80);
    while ((msg.size() % 64) != 56) msg.push_back(0x00);
    uint64_t bitLen = uint64_t(len) * 8ull;
    for (int i = 7; i >= 0; --i) msg.push_back(uint8_t((bitLen >> (i * 8)) & 0xFF));

    auto rol = [](uint32_t v, int bits) { return (v << bits) | (v >> (32 - bits)); };

    for (size_t off = 0; off < msg.size(); off += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i) {
            w[i] = (uint32_t(msg[off + i * 4]) << 24) |
                   (uint32_t(msg[off + i * 4 + 1]) << 16) |
                   (uint32_t(msg[off + i * 4 + 2]) << 8) |
                   uint32_t(msg[off + i * 4 + 3]);
        }
        for (int i = 16; i < 80; ++i) {
            w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        }
        uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
        for (int i = 0; i < 80; ++i) {
            uint32_t f, k;
            if (i < 20)      { f = (b & c) | ((~b) & d); k = 0x5A827999u; }
            else if (i < 40) { f = b ^ c ^ d;            k = 0x6ED9EBA1u; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCu; }
            else             { f = b ^ c ^ d;            k = 0xCA62C1D6u; }
            uint32_t tmp = rol(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol(b, 30); b = a; a = tmp;
        }
        h0 += a; h1 += b; h2 += c; h3 += d; h4 += e;
    }

    uint32_t hs[5] = {h0, h1, h2, h3, h4};
    for (int i = 0; i < 5; ++i) {
        out[i * 4 + 0] = uint8_t((hs[i] >> 24) & 0xFF);
        out[i * 4 + 1] = uint8_t((hs[i] >> 16) & 0xFF);
        out[i * 4 + 2] = uint8_t((hs[i] >> 8) & 0xFF);
        out[i * 4 + 3] = uint8_t(hs[i] & 0xFF);
    }
}

std::string base64Encode(const uint8_t* data, size_t len) {
    static const char* kTbl = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        uint32_t v = uint32_t(data[i]) << 16;
        if (i + 1 < len) v |= uint32_t(data[i + 1]) << 8;
        if (i + 2 < len) v |= uint32_t(data[i + 2]);
        out.push_back(kTbl[(v >> 18) & 63]);
        out.push_back(kTbl[(v >> 12) & 63]);
        out.push_back(i + 1 < len ? kTbl[(v >> 6) & 63] : '=');
        out.push_back(i + 2 < len ? kTbl[v & 63] : '=');
    }
    return out;
}

std::string wsAcceptKey(const std::string& clientKey) {
    std::string combined = clientKey + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    uint8_t digest[20];
    sha1(reinterpret_cast<const uint8_t*>(combined.data()), combined.size(), digest);
    return base64Encode(digest, 20);
}

bool sendAllNonBlock(int fd, const uint8_t* data, size_t len) {
    size_t sent = 0;
    int retries = 0;
    while (sent < len) {
        ssize_t n = ::send(fd, data + sent, len - sent, MSG_NOSIGNAL);
        if (n > 0) {
            sent += size_t(n);
            retries = 0;
        } else if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (++retries > 40) return false;
            usleep(500);
        } else {
            return false;
        }
    }
    return true;
}

bool sendWsBinary(int fd, const uint8_t* payload, size_t len) {
    uint8_t hdr[10];
    size_t hdrLen = 0;
    hdr[0] = 0x82; // FIN + Binary frame
    if (len <= 125) {
        hdr[1] = uint8_t(len);
        hdrLen = 2;
    } else if (len <= 65535) {
        hdr[1] = 126;
        hdr[2] = uint8_t((len >> 8) & 0xFF);
        hdr[3] = uint8_t(len & 0xFF);
        hdrLen = 4;
    } else {
        hdr[1] = 127;
        for (int i = 0; i < 8; ++i) hdr[2 + i] = uint8_t((uint64_t(len) >> ((7 - i) * 8)) & 0xFF);
        hdrLen = 10;
    }
    if (!sendAllNonBlock(fd, hdr, hdrLen)) return false;
    return sendAllNonBlock(fd, payload, len);
}

bool sendWsPong(int fd, const uint8_t* payload, size_t len) {
    uint8_t hdr[2] = {0x8A, uint8_t(std::min<size_t>(len, 125))};
    if (!sendAllNonBlock(fd, hdr, 2)) return false;
    if (hdr[1] > 0) return sendAllNonBlock(fd, payload, hdr[1]);
    return true;
}

struct ClientConn {
    int fd = -1;
    bool isWs = false;
    std::vector<uint8_t> rxBuf;
    bool closed = false;
};

// Embedded Counter-Strike 1.5 Thin Browser Frontend (Canvas + Pointer Lock + Procedural CS 1.5 WebAudio SFX)
const char* kIndexHtml = R"HTML(<!DOCTYPE html>
<html lang="es">
<head>
<meta charset="utf-8"/>
<meta name="viewport" content="width=device-width,initial-scale=1"/>
<title>Counter-Strike 1.5 — C++17 Standalone Port</title>
<style>
  :root {
    --cs-bg: #121611;
    --cs-panel: #1c2419;
    --cs-border: #4d5c42;
    --cs-amber: #ffae24;
    --cs-green: #58e86b;
    --cs-text: #d9e2d2;
  }
  * { box-sizing: border-box; margin: 0; padding: 0; user-select: none; }
  body {
    background: radial-gradient(circle at top, #1f281c 0%, #0d110c 70%);
    color: var(--cs-text);
    font-family: "Courier New", Consolas, monospace;
    display: flex;
    flex-direction: column;
    align-items: center;
    min-height: 100vh;
    padding: 8px;
  }
  header {
    width: 100%;
    max-width: 1040px;
    background: var(--cs-panel);
    border: 1px solid var(--cs-border);
    padding: 6px 12px;
    display: flex;
    flex-wrap: wrap;
    align-items: center;
    justify-content: space-between;
    gap: 8px;
    margin-bottom: 8px;
  }
  .brand {
    font-weight: bold;
    color: var(--cs-amber);
    letter-spacing: 1px;
    font-size: 14px;
  }
  .brand span { color: var(--cs-green); font-size: 11px; margin-left: 6px; }
  .toolbar { display: flex; flex-wrap: wrap; gap: 5px; align-items: center; }
  button, select {
    background: #273322;
    color: var(--cs-text);
    border: 1px solid var(--cs-border);
    padding: 4px 8px;
    font-family: inherit;
    font-size: 12px;
    cursor: pointer;
  }
  button:hover, select:hover { background: #35452e; border-color: var(--cs-amber); color: var(--cs-amber); }
  .stage {
    position: relative;
    width: 100%;
    max-width: 1040px;
    aspect-ratio: 16 / 9;
    background: #000;
    border: 2px solid var(--cs-border);
    box-shadow: 0 12px 36px rgba(0,0,0,0.75);
    overflow: hidden;
  }
  canvas {
    width: 100%;
    height: 100%;
    display: block;
    image-rendering: pixelated;
    cursor: crosshair;
  }
  #overlay {
    position: absolute;
    inset: 0;
    background: rgba(8, 12, 8, 0.58);
    display: flex;
    flex-direction: column;
    align-items: center;
    justify-content: center;
    gap: 10px;
    text-align: center;
    padding: 16px;
    transition: opacity 0.15s;
  }
  #overlay.hidden { opacity: 0; pointer-events: none; }
  #overlay h2 { color: var(--cs-amber); font-size: 22px; text-shadow: 0 2px 6px #000; }
  #overlay p { font-size: 13px; max-width: 620px; line-height: 1.5; color: #e2ebd8; }
  .play-btn {
    font-size: 15px;
    font-weight: bold;
    padding: 10px 24px;
    background: #2c4a25;
    border: 2px solid var(--cs-green);
    color: #fff;
  }
  .play-btn:hover { background: #3c6932; color: #fff; }
  .footer {
    width: 100%;
    max-width: 1040px;
    margin-top: 8px;
    background: var(--cs-panel);
    border: 1px solid var(--cs-border);
    padding: 6px 12px;
    display: flex;
    flex-wrap: wrap;
    justify-content: space-between;
    gap: 8px;
    font-size: 11px;
    color: #b7c4ae;
  }
  .kbd { color: var(--cs-amber); font-weight: bold; }
  #stats { color: var(--cs-green); }
</style>
</head>
<body>
<header>
  <div class="brand">COUNTER-STRIKE 1.5 <span>C++17 SOFTWARE 3D ENGINE</span></div>
  <div class="toolbar">
    <select id="mapSel" title="Cambiar Mapa">
      <option value="de_dust2">de_dust2 (Defusal)</option>
      <option value="cs_office">cs_office (Hostage)</option>
      <option value="de_aztec">de_aztec (Defusal)</option>
      <option value="as_oilrig">as_oilrig (VIP)</option>
    </select>
    <button onclick="sendAct('buy')">Buy (B)</button>
    <button onclick="sendAct('team')">Team (M)</button>
    <button onclick="sendAct('restart')">Restart</button>
    <button onclick="sendAct('console_toggle')">Console (`)</button>
    <select id="resSel" title="Resolución del Motor C++">
      <option value="640 360" selected>640x360</option>
      <option value="800 450">800x450</option>
      <option value="480 270">480x270</option>
    </select>
    <button id="muteBtn" onclick="toggleMute()">SFX: ON</button>
    <button onclick="toggleFull()">Fullscreen</button>
  </div>
</header>

<div class="stage" id="stage">
  <canvas id="cv" width="640" height="360"></canvas>
  <div id="overlay">
    <h2>COUNTER-STRIKE 1.5 — PORT C++17</h2>
    <p>
      Motor 3D nativo en C++17 (renderizador por software, física GoldSrc PM_Move, cargador .BSP/.WAD/.MDL, bots tácticos, economía y arsenal completo CS 1.5).<br/>
      Hacé clic abajo para capturar el mouse y jugar.
    </p>
    <button class="play-btn" id="playBtn">CLICK PARA JUGAR (POINTER LOCK)</button>
    <p style="font-size:11px;color:#b8c8b0">
      <span class="kbd">WASD</span> Mover · <span class="kbd">Mouse</span> Apuntar · <span class="kbd">Click Izq</span> Disparar · <span class="kbd">Click Der</span> Zoom/Silenciador/Ráfaga · <span class="kbd">R</span> Recargar · <span class="kbd">B</span> Comprar · <span class="kbd">E</span> Defuse/Rehén · <span class="kbd">1-5/Q</span> Armas · <span class="kbd">Tab</span> Score · <span class="kbd">ESC</span> Soltar Mouse
    </p>
  </div>
</div>

<div class="footer">
  <div>
    <span class="kbd">WASD</span> Mover | <span class="kbd">Space</span> Saltar | <span class="kbd">Ctrl</span> Agachar | <span class="kbd">Shift</span> Caminar | <span class="kbd">R</span> Recargar | <span class="kbd">G</span> Soltar | <span class="kbd">B</span> Comprar | <span class="kbd">E</span> Usar | <span class="kbd">N</span> Visión Nocturna | <span class="kbd">Tab</span> Tabla
  </div>
  <div id="stats">Conectando al motor C++...</div>
</div>

<script>
const cv = document.getElementById('cv');
const ctx = cv.getContext('2d', { alpha: false });
const overlay = document.getElementById('overlay');
const playBtn = document.getElementById('playBtn');
const statsEl = document.getElementById('stats');
const mapSel = document.getElementById('mapSel');
const resSel = document.getElementById('resSel');

let ws = null;
let muted = false;
let audioCtx = null;
let consoleMode = false;
let frames = 0, lastFpsTime = performance.now(), curFps = 0, lastKb = 0;

// Key state bitmask
// 0:W 1:S 2:A 3:D 4:Space 5:Ctrl 6:Shift 7:LMB 8:RMB 9:R 10:E 11:G
let keyMask = 0;
let pendingDx = 0, pendingDy = 0;
let lmbPressed = false, rmbPressed = false;
let dragging = false;

function initAudio() {
  if (!audioCtx) {
    const AC = window.AudioContext || window.webkitAudioContext;
    if (AC) audioCtx = new AC();
  }
  if (audioCtx && audioCtx.state === 'suspended') audioCtx.resume();
}

function toggleMute() {
  muted = !muted;
  document.getElementById('muteBtn').textContent = muted ? 'SFX: OFF' : 'SFX: ON';
}

function toggleFull() {
  const st = document.getElementById('stage');
  if (!document.fullscreenElement) st.requestFullscreen?.();
  else document.exitFullscreen?.();
}

// Procedural CS 1.5 WebAudio SFX Synthesizer (driven by C++ engine SoundPackets!)
function playSfx(id, volByte, panByte, pitchByte) {
  if (muted || !audioCtx || audioCtx.state !== 'running') return;
  const vol = Math.min(1, (volByte / 255) * 0.42);
  if (vol < 0.01) return;
  const now = audioCtx.currentTime;
  const pitch = (pitchByte || 100) / 100;

  const gain = audioCtx.createGain();
  const panner = audioCtx.createStereoPanner ? audioCtx.createStereoPanner() : null;
  if (panner) {
    panner.pan.value = Math.max(-1, Math.min(1, (panByte > 127 ? panByte - 256 : panByte) / 127));
    gain.connect(panner);
    panner.connect(audioCtx.destination);
  } else {
    gain.connect(audioCtx.destination);
  }

  const noiseBurst = (dur, freq, q, gAmt, type='bandpass') => {
    const len = Math.max(1, Math.floor(audioCtx.sampleRate * dur));
    const buf = audioCtx.createBuffer(1, len, audioCtx.sampleRate);
    const d = buf.getChannelData(0);
    for (let i = 0; i < len; i++) d[i] = (Math.random() * 2 - 1) * Math.exp(-i / (len * 0.28));
    const src = audioCtx.createBufferSource();
    src.buffer = buf;
    const flt = audioCtx.createBiquadFilter();
    flt.type = type; flt.frequency.value = freq * pitch; flt.Q.value = q;
    gain.gain.setValueAtTime(gAmt * vol, now);
    gain.gain.exponentialRampToValueAtTime(0.001, now + dur);
    src.connect(flt); flt.connect(gain);
    src.start(now); src.stop(now + dur);
  };

  const tone = (f0, f1, dur, oscType, gAmt) => {
    const osc = audioCtx.createOscillator();
    osc.type = oscType;
    osc.frequency.setValueAtTime(f0 * pitch, now);
    osc.frequency.exponentialRampToValueAtTime(Math.max(20, f1 * pitch), now + dur);
    gain.gain.setValueAtTime(gAmt * vol, now);
    gain.gain.exponentialRampToValueAtTime(0.001, now + dur);
    osc.connect(gain);
    osc.start(now); osc.stop(now + dur);
  };

  switch (id) {
    case 1: noiseBurst(0.10, 1200, 1.0, 0.85); break; // Pistol
    case 2: noiseBurst(0.06, 2600, 2.2, 0.38); break; // Silenced
    case 3: noiseBurst(0.18, 720, 0.8, 1.15); break;  // Deagle
    case 4: noiseBurst(0.24, 520, 0.7, 1.25); break;  // Shotgun
    case 5: noiseBurst(0.08, 1500, 1.3, 0.75); break; // SMG
    case 6: noiseBurst(0.15, 760, 0.9, 1.10); break;  // AK47
    case 7: noiseBurst(0.12, 1050, 1.1, 0.95); break; // M4A1
    case 8: noiseBurst(0.35, 360, 0.6, 1.40, 'lowpass'); break; // AWP boom!
    case 9: noiseBurst(0.14, 880, 0.9, 1.05); break;  // M249
    case 10: noiseBurst(0.07, 2200, 3.0, 0.35); break;// Knife slash
    case 11: tone(220, 90, 0.08, 'sawtooth', 0.55); break;
    case 12: tone(680, 960, 0.09, 'square', 0.25); break; // Reload click
    case 13: tone(950, 700, 0.04, 'square', 0.22); break; // Dry fire
    case 14: tone(1850, 1100, 0.14, 'triangle', 0.85); break; // Headshot dink!
    case 15: tone(160, 75, 0.07, 'sine', 0.45); break;
    case 16: noiseBurst(0.05, 420, 1.5, 0.25); break; // Footstep
    case 17: tone(2450, 2450, 0.08, 'sine', 0.48); break; // C4 Beep!
    case 18: tone(1400, 1900, 0.16, 'square', 0.42); break; // C4 Plant
    case 19: tone(900, 1200, 0.12, 'triangle', 0.35); break;
    case 20: noiseBurst(0.85, 220, 0.5, 1.50, 'lowpass'); break; // C4 Explode!
    case 21: noiseBurst(0.48, 320, 0.6, 1.30, 'lowpass'); break; // HE Explode
    case 22: tone(3200, 2800, 0.60, 'sine', 0.45); break; // Flash ring
    case 23: noiseBurst(0.35, 1800, 0.8, 0.45); break; // Smoke pop
    case 24: tone(880, 1320, 0.09, 'triangle', 0.30); break; // Buy
    case 25: tone(1200, 1600, 0.04, 'square', 0.22); break; // Zoom
    default: tone(620, 780, 0.14, 'triangle', 0.32); break; // Radio chimes
  }
}

function connectWS() {
  const proto = location.protocol === 'https:' ? 'wss:' : 'ws:';
  ws = new WebSocket(proto + '//' + location.host + '/ws');
  ws.binaryType = 'arraybuffer';

  ws.onopen = () => { statsEl.textContent = 'Conectado al motor C++17'; };
  ws.onclose = () => {
    statsEl.textContent = 'Reconectando al motor C++...';
    setTimeout(connectWS, 1000);
  };
  ws.onmessage = async (ev) => {
    if (!(ev.data instanceof ArrayBuffer)) return;
    const bytes = new Uint8Array(ev.data);
    if (bytes.length < 4 || bytes[0] !== 1) return;

    const sndCount = bytes[1] | (bytes[2] << 8);
    let off = 3;
    for (let i = 0; i < sndCount && off + 4 <= bytes.length; i++, off += 4) {
      playSfx(bytes[off], bytes[off + 1], bytes[off + 2], bytes[off + 3]);
    }
    const jpg = bytes.subarray(off);
    lastKb = (jpg.byteLength / 1024).toFixed(1);
    const blob = new Blob([jpg], { type: 'image/jpeg' });
    try {
      const bmp = await createImageBitmap(blob);
      if (cv.width !== bmp.width || cv.height !== bmp.height) {
        cv.width = bmp.width; cv.height = bmp.height;
      }
      ctx.drawImage(bmp, 0, 0);
      bmp.close();
      frames++;
      const now = performance.now();
      if (now - lastFpsTime >= 500) {
        curFps = Math.round((frames * 1000) / (now - lastFpsTime));
        frames = 0;
        lastFpsTime = now;
        statsEl.textContent = `C++17 Render: ${curFps} FPS | ${cv.width}x${cv.height} | ${lastKb} KB/frame`;
      }
    } catch (_) {}
  };
}

function sendRaw(str) {
  if (ws && ws.readyState === WebSocket.OPEN) ws.send(str);
}

function sendAct(cmd) {
  initAudio();
  if (cmd === 'console_toggle') consoleMode = !consoleMode;
  sendRaw('A ' + cmd);
}

mapSel.onchange = () => sendAct('map ' + mapSel.value);
resSel.onchange = () => sendAct('res ' + resSel.value);

playBtn.onclick = () => {
  initAudio();
  overlay.classList.add('hidden');
  cv.requestPointerLock?.();
};
cv.onclick = () => {
  initAudio();
  overlay.classList.add('hidden');
  if (document.pointerLockElement !== cv) cv.requestPointerLock?.();
};
cv.oncontextmenu = (e) => e.preventDefault();

document.addEventListener('pointerlockchange', () => {
  if (document.pointerLockElement === cv) overlay.classList.add('hidden');
});

document.addEventListener('mousemove', (e) => {
  if (document.pointerLockElement === cv || dragging) {
    pendingDx += e.movementX * 0.18;
    pendingDy += e.movementY * 0.18;
  }
});

cv.addEventListener('mousedown', (e) => {
  initAudio();
  if (e.button === 0) { keyMask |= (1 << 7); lmbPressed = true; dragging = true; }
  if (e.button === 2) { keyMask |= (1 << 8); rmbPressed = true; }
});
window.addEventListener('mouseup', (e) => {
  if (e.button === 0) { keyMask &= ~(1 << 7); dragging = false; }
  if (e.button === 2) { keyMask &= ~(1 << 8); }
});
cv.addEventListener('wheel', (e) => {
  e.preventDefault();
  sendAct('cycle ' + (e.deltaY > 0 ? 1 : -1));
}, { passive: false });

const codeBit = {
  KeyW: 0, KeyS: 1, KeyA: 2, KeyD: 3,
  Space: 4, ControlLeft: 5, KeyC: 5, ShiftLeft: 6,
  KeyR: 9, KeyE: 10, KeyG: 11
};

window.addEventListener('keydown', (e) => {
  if (e.code === 'Backquote' || e.code === 'F1') {
    e.preventDefault();
    sendAct('console_toggle');
    return;
  }
  if (consoleMode) {
    e.preventDefault();
    if (e.key === 'Escape') { sendAct('console_toggle'); return; }
    if (e.key === 'Enter') { sendAct('console_enter'); return; }
    if (e.key === 'Backspace') { sendAct('console_bs'); return; }
    if (e.key.length === 1) { sendRaw('C ' + e.key); }
    return;
  }

  if (e.code === 'Tab') { e.preventDefault(); sendAct('score 1'); return; }
  if (e.code === 'KeyB') { sendAct('buy'); return; }
  if (e.code === 'KeyM') { sendAct('team'); return; }
  if (e.code === 'KeyQ') { sendAct('last'); return; }
  if (e.code === 'KeyN') { sendAct('nvg'); return; }
  if (e.code === 'ArrowLeft')  { pendingDx -= 4.5; return; }
  if (e.code === 'ArrowRight') { pendingDx += 4.5; return; }
  if (e.code === 'ArrowUp')    { pendingDy -= 3.0; return; }
  if (e.code === 'ArrowDown')  { pendingDy += 3.0; return; }

  if (e.code.startsWith('Digit') && e.code.length === 6) {
    const d = parseInt(e.code[5], 10);
    sendAct('num ' + d);
    return;
  }

  if (codeBit[e.code] !== undefined) {
    if (e.code === 'Space') e.preventDefault();
    keyMask |= (1 << codeBit[e.code]);
  }
});

window.addEventListener('keyup', (e) => {
  if (e.code === 'Tab') { sendAct('score 0'); return; }
  if (codeBit[e.code] !== undefined) {
    keyMask &= ~(1 << codeBit[e.code]);
  }
});

setInterval(() => {
  if (!ws || ws.readyState !== WebSocket.OPEN) return;
  let mask = keyMask;
  if (lmbPressed) { mask |= (1 << 12); lmbPressed = false; }
  if (rmbPressed) { mask |= (1 << 13); rmbPressed = false; }
  const dx = pendingDx.toFixed(2);
  const dy = pendingDy.toFixed(2);
  pendingDx = 0; pendingDy = 0;
  sendRaw(`I ${mask} ${dx} ${dy}`);
}, 16);

connectWS();
</script>
</body>
</html>)HTML";

void handleActionCommand(Game& game, SoftwareRenderer& renderer, const std::string& msg) {
    if (msg.size() >= 2 && msg[0] == 'C' && msg[1] == ' ') {
        if (game.ui().consoleOpen && msg.size() >= 3) {
            game.ui().consoleInput.push_back(msg[2]);
        }
        return;
    }

    std::istringstream iss(msg);
    std::string prefix, act;
    iss >> prefix >> act;
    if (prefix != "A") return;

    if (act == "buy") game.localToggleBuyMenu();
    else if (act == "team") game.localToggleTeamMenu();
    else if (act == "last") game.localToggleLastWeapon();
    else if (act == "nvg") game.localToggleNightVision();
    else if (act == "restart") game.startNewMatch();
    else if (act == "cycle") {
        int dir = 1; iss >> dir;
        game.localCycleWeapon(dir);
    } else if (act == "score") {
        int on = 0; iss >> on;
        game.ui().scoreboardOpen = (on != 0);
    } else if (act == "console_toggle") {
        game.ui().consoleOpen = !game.ui().consoleOpen;
    } else if (act == "console_bs") {
        if (!game.ui().consoleInput.empty()) game.ui().consoleInput.pop_back();
    } else if (act == "console_enter") {
        if (!game.ui().consoleInput.empty()) {
            game.localExecuteConsole(game.ui().consoleInput);
            game.ui().consoleInput.clear();
        }
    } else if (act == "num") {
        int n = 0; iss >> n;
        if (game.ui().buyMenuOpen || game.ui().teamMenuOpen) {
            game.localHandleMenuKey(n);
        } else if (n >= 1 && n <= 5) {
            game.localSelectSlot(static_cast<WeaponSlot>(n));
        }
    } else if (act == "map") {
        std::string mn; iss >> mn;
        if (!mn.empty()) game.loadMap(mn);
    } else if (act == "res") {
        int w = 640, h = 360; iss >> w >> h;
        w = std::max(320, std::min(960, w));
        h = std::max(180, std::min(540, h));
        renderer.resize(w, h);
    }
}

} // namespace

int runWebServer(const WebServerConfig& cfg, volatile bool* stopFlag) {
    std::signal(SIGPIPE, SIG_IGN);

    Game game;
    game.console().setCVar("bot_quota", std::to_string(cfg.botQuota));
    if (!game.loadMap(cfg.initialMap, cfg.gameDir)) {
        std::cerr << "[WEB] Warning: could not load '" << cfg.initialMap << "', falling back to de_dust2\n";
        game.loadMap("de_dust2");
    }

    SoftwareRenderer renderer(cfg.width, cfg.height);

    int listenFd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (listenFd < 0) {
        std::cerr << "[WEB] Failed to create TCP socket\n";
        return 1;
    }
    int reuse = 1;
    ::setsockopt(listenFd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    ::fcntl(listenFd, F_SETFL, O_NONBLOCK);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY; // 0.0.0.0
    addr.sin_port = htons(cfg.port);

    if (::bind(listenFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::cerr << "[WEB] Failed to bind 0.0.0.0:" << cfg.port << "\n";
        ::close(listenFd);
        return 1;
    }
    if (::listen(listenFd, 32) < 0) {
        std::cerr << "[WEB] listen() failed\n";
        ::close(listenFd);
        return 1;
    }

    std::cout << "[CS 1.5 Engine] Live Preview Server listening on http://0.0.0.0:" << cfg.port << "\n"
              << "[CS 1.5 Engine] Map: " << game.map().name
              << " (" << game.map().triangles.size() << " triangles)"
              << " | Render: " << renderer.width() << "x" << renderer.height() << "\n"
              << std::flush;

    std::vector<ClientConn> clients;
    std::vector<uint8_t> lastJpeg;
    std::vector<uint8_t> wsPacket;

    InputState liveInput;
    bool prevLmb = false, prevRmb = false;
    float accumDx = 0.0f, accumDy = 0.0f;

    // Render initial frame so /frame.jpg is ready immediately
    renderer.render(game);
    encodeJPEG(renderer.rgbBuffer().data(), renderer.width(), renderer.height(), cfg.jpegQuality, lastJpeg);

    auto lastFrame = std::chrono::steady_clock::now();
    const double targetDt = 1.0 / double(std::max(10, cfg.targetFps));
    double measuredFps = double(cfg.targetFps);

    while (!stopFlag || !(*stopFlag)) {
        // 1. Accept pending TCP connections
        while (true) {
            sockaddr_in cliAddr{};
            socklen_t cliLen = sizeof(cliAddr);
            int cfd = ::accept(listenFd, reinterpret_cast<sockaddr*>(&cliAddr), &cliLen);
            if (cfd < 0) break;
            ::fcntl(cfd, F_SETFL, O_NONBLOCK);
            int nodelay = 1;
            ::setsockopt(cfd, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay));
            ClientConn cc;
            cc.fd = cfd;
            clients.push_back(std::move(cc));
        }

        // 2. Poll clients for incoming HTTP/WebSocket traffic
        std::vector<pollfd> pfds;
        pfds.reserve(clients.size() + 1);
        pfds.push_back({listenFd, POLLIN, 0});
        for (const auto& c : clients) pfds.push_back({c.fd, POLLIN, 0});

        int pollMs = clients.empty() ? 25 : 4;
        ::poll(pfds.data(), pfds.size(), pollMs);

        for (size_t i = 0; i < clients.size(); ++i) {
            auto& c = clients[i];
            if (pfds[i + 1].revents & (POLLERR | POLLHUP | POLLNVAL)) {
                c.closed = true;
                continue;
            }
            if (!(pfds[i + 1].revents & POLLIN)) continue;

            uint8_t tmp[4096];
            ssize_t n = ::recv(c.fd, tmp, sizeof(tmp), 0);
            if (n <= 0) {
                if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK)) c.closed = true;
                continue;
            }
            c.rxBuf.insert(c.rxBuf.end(), tmp, tmp + n);

            if (!c.isWs) {
                std::string req(c.rxBuf.begin(), c.rxBuf.end());
                size_t hdrEnd = req.find("\r\n\r\n");
                if (hdrEnd == std::string::npos) continue;

                // Parse request line
                size_t sp1 = req.find(' ');
                size_t sp2 = (sp1 != std::string::npos) ? req.find(' ', sp1 + 1) : std::string::npos;
                std::string path = (sp1 != std::string::npos && sp2 != std::string::npos)
                                   ? req.substr(sp1 + 1, sp2 - sp1 - 1) : "/";

                // Case-insensitive search for Sec-WebSocket-Key
                std::string reqLow = req;
                for (char& ch : reqLow) ch = char(std::tolower(static_cast<unsigned char>(ch)));
                size_t wsKeyPos = reqLow.find("sec-websocket-key:");

                if (path == "/ws" && wsKeyPos != std::string::npos) {
                    size_t valStart = wsKeyPos + 18;
                    while (valStart < req.size() && req[valStart] == ' ') ++valStart;
                    size_t valEnd = req.find("\r\n", valStart);
                    std::string key = req.substr(valStart, valEnd - valStart);
                    std::string accept = wsAcceptKey(key);
                    std::string resp =
                        "HTTP/1.1 101 Switching Protocols\r\n"
                        "Upgrade: websocket\r\n"
                        "Connection: Upgrade\r\n"
                        "Sec-WebSocket-Accept: " + accept + "\r\n\r\n";
                    sendAllNonBlock(c.fd, reinterpret_cast<const uint8_t*>(resp.data()), resp.size());
                    c.isWs = true;
                    c.rxBuf.erase(c.rxBuf.begin(), c.rxBuf.begin() + ptrdiff_t(hdrEnd + 4));
                } else if (path == "/frame.jpg") {
                    std::ostringstream hdr;
                    hdr << "HTTP/1.1 200 OK\r\n"
                        << "Content-Type: image/jpeg\r\n"
                        << "Cache-Control: no-store\r\n"
                        << "Access-Control-Allow-Origin: *\r\n"
                        << "Content-Length: " << lastJpeg.size() << "\r\n"
                        << "Connection: close\r\n\r\n";
                    std::string h = hdr.str();
                    sendAllNonBlock(c.fd, reinterpret_cast<const uint8_t*>(h.data()), h.size());
                    sendAllNonBlock(c.fd, lastJpeg.data(), lastJpeg.size());
                    c.closed = true;
                } else if (path == "/api/status") {
                    std::ostringstream js;
                    js << "{\"game\":\"Counter-Strike 1.5 C++17\""
                       << ",\"map\":\"" << game.map().name << "\""
                       << ",\"isRealBsp\":" << (game.map().isRealBsp ? "true" : "false")
                       << ",\"round\":" << game.roundNumber()
                       << ",\"ctScore\":" << game.ctScore()
                       << ",\"tScore\":" << game.tScore()
                       << ",\"players\":" << game.players().size()
                       << ",\"triangles\":" << game.map().triangles.size()
                       << ",\"width\":" << renderer.width()
                       << ",\"height\":" << renderer.height()
                       << ",\"fps\":" << int(measuredFps)
                       << "}";
                    std::string body = js.str();
                    std::ostringstream hdr;
                    hdr << "HTTP/1.1 200 OK\r\n"
                        << "Content-Type: application/json\r\n"
                        << "Access-Control-Allow-Origin: *\r\n"
                        << "Content-Length: " << body.size() << "\r\n"
                        << "Connection: close\r\n\r\n" << body;
                    std::string out = hdr.str();
                    sendAllNonBlock(c.fd, reinterpret_cast<const uint8_t*>(out.data()), out.size());
                    c.closed = true;
                } else {
                    std::string body(kIndexHtml);
                    std::ostringstream hdr;
                    hdr << "HTTP/1.1 200 OK\r\n"
                        << "Content-Type: text/html; charset=utf-8\r\n"
                        << "Cache-Control: no-store\r\n"
                        << "Content-Length: " << body.size() << "\r\n"
                        << "Connection: close\r\n\r\n";
                    std::string h = hdr.str();
                    sendAllNonBlock(c.fd, reinterpret_cast<const uint8_t*>(h.data()), h.size());
                    sendAllNonBlock(c.fd, reinterpret_cast<const uint8_t*>(body.data()), body.size());
                    c.closed = true;
                }
            }

            // Parse RFC-6455 frames if upgraded to WebSocket
            while (c.isWs && !c.closed && c.rxBuf.size() >= 2) {
                uint8_t b0 = c.rxBuf[0];
                uint8_t b1 = c.rxBuf[1];
                uint8_t opcode = b0 & 0x0F;
                bool masked = (b1 & 0x80) != 0;
                uint64_t payLen = b1 & 0x7F;
                size_t pos = 2;
                if (payLen == 126) {
                    if (c.rxBuf.size() < 4) break;
                    payLen = (uint64_t(c.rxBuf[2]) << 8) | c.rxBuf[3];
                    pos = 4;
                } else if (payLen == 127) {
                    if (c.rxBuf.size() < 10) break;
                    payLen = 0;
                    for (int k = 0; k < 8; ++k) payLen = (payLen << 8) | c.rxBuf[2 + k];
                    pos = 10;
                }
                if (payLen > 65536) { c.closed = true; break; }
                size_t total = pos + (masked ? 4 : 0) + size_t(payLen);
                if (c.rxBuf.size() < total) break;

                uint8_t maskKey[4]{};
                if (masked) {
                    std::memcpy(maskKey, c.rxBuf.data() + pos, 4);
                    pos += 4;
                }
                std::string payload(size_t(payLen), '\0');
                for (size_t k = 0; k < size_t(payLen); ++k) {
                    payload[k] = char(masked ? (c.rxBuf[pos + k] ^ maskKey[k & 3]) : c.rxBuf[pos + k]);
                }
                c.rxBuf.erase(c.rxBuf.begin(), c.rxBuf.begin() + ptrdiff_t(total));

                if (opcode == 0x8) {
                    c.closed = true;
                } else if (opcode == 0x9) {
                    sendWsPong(c.fd, reinterpret_cast<const uint8_t*>(payload.data()), payload.size());
                } else if (opcode == 0x1 || opcode == 0x2) {
                    if (!payload.empty() && payload[0] == 'I') {
                        unsigned int mask = 0;
                        float dx = 0.0f, dy = 0.0f;
                        if (std::sscanf(payload.c_str(), "I %u %f %f", &mask, &dx, &dy) == 3) {
                            liveInput.forward  = (mask & (1u << 0)) != 0;
                            liveInput.backward = (mask & (1u << 1)) != 0;
                            liveInput.left     = (mask & (1u << 2)) != 0;
                            liveInput.right    = (mask & (1u << 3)) != 0;
                            liveInput.jump     = (mask & (1u << 4)) != 0;
                            liveInput.crouch   = (mask & (1u << 5)) != 0;
                            liveInput.walk     = (mask & (1u << 6)) != 0;
                            bool lmb           = (mask & (1u << 7)) != 0;
                            bool rmb           = (mask & (1u << 8)) != 0;
                            liveInput.reload   = (mask & (1u << 9)) != 0;
                            liveInput.use      = (mask & (1u << 10)) != 0;
                            liveInput.drop     = (mask & (1u << 11)) != 0;
                            liveInput.fire     = lmb;
                            liveInput.altFire  = rmb;
                            if ((mask & (1u << 12)) || (lmb && !prevLmb)) liveInput.firePressed = true;
                            if ((mask & (1u << 13)) || (rmb && !prevRmb)) liveInput.altFirePressed = true;
                            prevLmb = lmb;
                            prevRmb = rmb;
                            accumDx += dx;
                            accumDy += dy;
                        }
                    } else {
                        handleActionCommand(game, renderer, payload);
                    }
                }
            }
        }

        // Remove closed connections
        for (auto it = clients.begin(); it != clients.end(); ) {
            if (it->closed) {
                ::close(it->fd);
                it = clients.erase(it);
            } else {
                ++it;
            }
        }

        // 3. Step C++17 simulation & render at target FPS
        auto now = std::chrono::steady_clock::now();
        double elapsed = std::chrono::duration<double>(now - lastFrame).count();
        if (elapsed >= targetDt) {
            lastFrame = now;
            measuredFps = measuredFps * 0.9 + (1.0 / std::max(0.001, elapsed)) * 0.1;

            InputState stepIn = liveInput;
            stepIn.yawDelta = accumDx;
            stepIn.pitchDelta = accumDy;
            accumDx = 0.0f;
            accumDy = 0.0f;
            liveInput.firePressed = false;
            liveInput.altFirePressed = false;

            game.update(float(std::min(elapsed, 0.05)), stepIn);

            bool hasWsClients = false;
            for (const auto& c : clients) if (c.isWs) { hasWsClients = true; break; }

            renderer.render(game);
            encodeJPEG(renderer.rgbBuffer().data(), renderer.width(), renderer.height(),
                       cfg.jpegQuality, lastJpeg);

            if (hasWsClients) {
                auto sounds = game.drainSoundEvents();
                wsPacket.clear();
                wsPacket.reserve(3 + sounds.size() * 4 + lastJpeg.size());
                wsPacket.push_back(0x01);
                uint16_t sc = uint16_t(std::min<size_t>(sounds.size(), 64));
                wsPacket.push_back(uint8_t(sc & 0xFF));
                wsPacket.push_back(uint8_t((sc >> 8) & 0xFF));
                for (uint16_t k = 0; k < sc; ++k) {
                    wsPacket.push_back(uint8_t(sounds[k].id));
                    wsPacket.push_back(sounds[k].volume);
                    wsPacket.push_back(uint8_t(sounds[k].pan));
                    wsPacket.push_back(sounds[k].pitch);
                }
                wsPacket.insert(wsPacket.end(), lastJpeg.begin(), lastJpeg.end());

                for (auto& c : clients) {
                    if (c.isWs && !c.closed) {
                        if (!sendWsBinary(c.fd, wsPacket.data(), wsPacket.size())) {
                            c.closed = true;
                        }
                    }
                }
            } else {
                game.drainSoundEvents();
            }
        }
    }

    for (auto& c : clients) ::close(c.fd);
    ::close(listenFd);
    return 0;
}

} // namespace cs15

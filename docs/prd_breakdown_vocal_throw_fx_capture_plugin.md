# Product Requirements Document (PRD) — ThrowFX
## Dedicated Vocal Throw Capture & Bounce Plugin (v1.2 Final)

* **Target Platform:** Windows 10 x64 (Boot Camp) via Visual Studio 2026 (MSVC, v18 / MSVC 14.5x) + CMake 4.x
* **Target Format:** VST3 (`ThrowFX.vst3`) & Standalone
* **Target Host Utama:** FL Studio 2026 (Windows 10 x64)
* **Path Instalasi VST3:** `C:\Program Files\Common Files\VST3\`
* **Tech Stack:** C++20, JUCE 8 (`8.0.18-security` via `FetchContent`), Win32/MSVC

---

## 1. Visi Produk
**ThrowFX** adalah plugin spesialis *one tool, one job* untuk membuat **Vocal Throw** secara cepat dan bersih langsung dari DAW: rekam frasa selektif, blok kata di waveform, dengarkan `Raw` vs `Play FX`, lalu drag hasil **32-bit float stereo WAV** ke Playlist FL Studio.

---

## 2. Fitur Utama (Selesai & Matang ✅)

### Capture, Selection & Audition
- [x] *Pass-through* audio transparan + perekam selektif **`REC` / `STOP`** (maks. 30 detik stereo, *lock-free* via `juce::AbstractFifo`) dengan live red waveform preview.
- [x] Waveform vektor stereo (L/R) dengan **Click-and-Drag Select**, fine-tune marker **`IN` / `OUT`**, **Zoom In/Out/Pan** (hingga 50x), **playhead** saat `Raw` diputar, dan micro-fade `10 ms`.
- [x] Audition **`Raw`** (`Shift+Space`) & **`Play FX`** (`Space`), plus toggle **`Mute`** pass-through dan **`Wet Only`**.
- [x] Double-click reset pada seluruh knob rotari + tooltip kontekstual.

### Dedicated Vocal Throw DSP Engine
- [x] **Stereo Ping-Pong Echo (BPM-sync):** 12 variasi beat (`1/32` s.d. `1 Bar`), Feedback dengan *subtle analog warmth* (`tanh` drive ringan `1.35x`), Mix, Ping-Pong toggle, saklar `ON/OFF`.
- [x] **Reverb:** Room Size & Mix, **Pre-Delay 25 ms otomatis**, dan *Abbey Road input filtering* (ikut tersaring `Low-Cut`/`High-Cut` walau `ECHO` aktif), saklar `ON/OFF`.
- [x] **Tone Filter & Output Trim:** `Low-Cut` (HPF), `High-Cut` (LPF) dengan saklar `ON/OFF`, serta **`Out` Gain (`-12` s.d. `+6 dB`)** + `softClipSafety`.
- [x] **Tail Padding Dinamis & Auto-Trim:** otomatis menyesuaikan ekor (`3–8 detik` + pre-delay), *auto-trim* sunyi `-60 dB`, dan fade-out `10 ms`.
- [x] **5 Preset Murni Throw:** `Vocal Throw 1/4`, `Slapback 1/8`, `Dotted 1/8 Pop`, `Radio / Telephone 1/4`, `Lush Fade Out`.

### Offline Bounce & UX
- [x] Background Pre-Render (`OfflineRenderer`, debounce 250 ms, instance `FXProcessor` terpisah) ke **32-bit float stereo WAV** di `%USERPROFILE%\Documents\ThrowFX_Bounces\`.
- [x] Tombol **`Drag to Timeline`** langsung ke Playlist FL Studio (`performExternalDragDropOfFiles()` pada Message Thread) dengan nama unik setelah drag.
- [x] *State persistence* XML (`getStateInformation` / `setStateInformation`) dan UI compact **`740 × 430`** tajam di scaling 200% DPI Boot Camp.

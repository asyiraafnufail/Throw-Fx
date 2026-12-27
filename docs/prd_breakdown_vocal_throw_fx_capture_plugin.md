# Product Requirements Document (PRD) — ThrowFX
## Strategi Fokus: Matangkan Satu Fitur per Tahap

* **Target Platform:** Windows 10 x64 (Boot Camp) via Visual Studio 2026 (MSVC, v18 / MSVC 14.5x) + CMake 4.x
* **Target Format:** VST3 (`ThrowFX.vst3`) & Standalone
* **Target Host Utama:** FL Studio 2026 (Windows 10 x64)
* **Path Instalasi VST3:** `C:\Program Files\Common Files\VST3\` (setup 1x izin tulis via `icacls` bila ingin copy otomatis dari terminal non-Admin)
* **Tech Stack:** C++20, JUCE 8 (`8.0.18-security` via `FetchContent`), Win32/MSVC

---

## 1. Visi & Strategi
Membangun **ThrowFX** secara iteratif dan matang **satu fitur efek dalam satu waktu** di atas fondasi inti yang solid. Fitur tambahan baru baru ditambahkan setelah fitur sebelumnya benar-benar terasa enak di FL Studio.

---

## 2. Fondasi Inti (Sudah Selesai & Aktif ✅)
- [x] *Pass-through* audio transparan + perekam selektif **`REC` / `STOP`** (hingga 30 detik stereo, *lock-free* via `juce::AbstractFifo`) dengan tampilan waveform live saat merekam.
- [x] Visualisasi waveform vektor stereo (L/R) dengan **Click-and-Drag Select** langsung di waveform, fine-tune marker **`IN` / `OUT`**, **Zoom In / Out / Pan** (`-` / `1:1` / `+`, scroll wheel, Right/Shift-drag pan), + micro-fade 10 ms.
- [x] Preview **tanpa efek (`Raw`)** dan **dengan efek (`Play FX`)** + opsi **`Mute`** pass-through.
- [x] Background Pre-Render (`OfflineRenderer`, debounce 250 ms, instance DSP terpisah) ke **32-bit float stereo WAV** di `%USERPROFILE%\Documents\ThrowFX_Bounces\` dengan nama unik setelah drag.
- [x] Tombol **`Drag to Timeline`** langsung ke Playlist FL Studio (`performExternalDragDropOfFiles()` pada Message Thread).
- [x] *State persistence* (`getStateInformation` / `setStateInformation`) ringan dalam XML.
- [x] UI compact **`740 × 430`** (`ThrowFXLookAndFeel`) tajam di scaling 200% DPI Boot Camp.

---

## 3. Antrean Fitur Efek (Satu per Satu)

### **Fitur #1 — `Throw` (AKTIF & SEDANG DIMATANGKAN)**
* **Stereo Ping-Pong Echo (BPM-sync):** 12 variasi beat (`1/32` s.d. `1 Bar`), Feedback, Mix, Ping-Pong toggle, saklar `ON/OFF`.
* **Reverb:** Room Size & Mix, saklar `ON/OFF`.
* **Tone Filter:** Low-Cut (HPF) & High-Cut (LPF), saklar `ON/OFF`.
* **Wet Only Toggle:** default `ON` agar bebas *phase cancellation* saat ditempel di bawah vokal asli.
* **Tail Padding Dinamis:** otomatis menyesuaikan `delayTime`, `feedback`, dan `reverbSize` (3–8 detik) lalu *auto-trim* sunyi `-60 dB` + fade-out `10 ms`.
* **3 Preset Murni Throw:** `Vocal Throw 1/4`, `Slapback 1/8`, `Lush Fade Out`.

### **Antrean Berikutnya (Akan Dibangun & Dimatangkan Satu per Satu)**
- [ ] **Fitur #2 — `Sweep` (Pre-Vocal Reverse Reverb Riser)** *(BPM-locked exact length `1/4..2 Bars`, exponential swell, smooth blend fade, auto-normalize)*
- [ ] **Fitur #3 — `Stutter` (Vocal Stutter BPM-sync)**
- [ ] **Fitur #4 — `Tape Stop`**
- [ ] **Fitur #5 — `Reverse`**

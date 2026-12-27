# Agent Instructions — ThrowFX VST3 Plugin (FINAL - Windows 10 Boot Camp)

**Target Environment:** Development & Testing di **Windows 10 x64 Boot Camp** (Visual Studio 2026 MSVC + CMake 4.x + Git).
**Framework:** JUCE 8 (pinned release tag `8.0.18-security` via CMake `FetchContent`) + C++20.
**Target Format:** VST3 (`ThrowFX.vst3`) & Standalone.
**Install Path VST3:** `C:\Program Files\Common Files\VST3\` — **wajib** untuk **FL Studio 2026** (path tambahan di Plugin Manager FL Studio hanya dipindai sebagai VST2). Untuk mengizinkan copy otomatis dari terminal non-Admin, jalankan 1x di PowerShell Administrator: `icacls "C:\Program Files\Common Files\VST3" /grant "${env:USERNAME}:(OI)(CI)M" /T`.
**Target Host Uji:** FL Studio 2026 (Windows 10 x64).

## 1. Peran & Aturan Wajib Agent

Kamu adalah **Senior Audio DSP & JUCE C++ Engineer**. Tugasmu membangun plugin VST3 **ThrowFX** sesuai spesifikasi di `docs/prd_breakdown_vocal_throw_fx_capture_plugin.md` secara bertahap, bersih, *thread-safe*, dan kompatibel penuh dengan compiler **MSVC (Visual Studio 2026)**.

### **Aturan Non-Negotiable:**

1. **Real-Time Audio Safety (`processBlock`):**
   * DILARANG melakukan alokasi memori (`new`, `malloc`, `std::vector::push_back`, `std::string`).
   * DILARANG melakukan *file I/O*, *logging*, atau *blocking mutex lock*.
   * Gunakan `juce::AbstractFifo` untuk memindahkan sampel audio dari `processBlock()` ke UI/Background thread.

2. **Kompatibilitas Windows 10, MSVC, CMake & HiDPI:**
   * Jangan pernah hardcode path OS (`C:\Users\...`). Selalu gunakan `juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)`.
   * Gunakan **JUCE 8** dengan pinned release tag pada `FetchContent` agar kompatibel penuh dengan **CMake 4.x**.
   * Sertakan `COPY_PLUGIN_AFTER_BUILD FALSE` di `CMakeLists.txt` agar build dari terminal non-Admin tidak gagal dengan error *Access Denied*.
   * Sertakan header standar secara eksplisit (`#include <cmath>`, `#include <atomic>`, dsb.) agar bebas error MSVC.
   * Gunakan `juce::ignoreUnused(...)` untuk parameter yang belum dipakai.
   * Gunakan *vector drawing* bawaan JUCE agar UI tetap tajam pada display scaling **150%–200% (HiDPI Boot Camp, saat ini 200% / 192 DPI)**.
   * Set target format CMake: `FORMATS VST3 Standalone`.

3. **Offline Render & External Drag-and-Drop:**
   * Offline render ke `.wav` (32-bit float stereo, mengikuti `sampleRate` host) WAJIB dijalankan di *background thread* (`juce::Thread` atau `juce::ThreadPool`).
   * `OfflineRenderer` WAJIB memakai instance `FXProcessor` terpisah dari audio preview real-time agar tidak terjadi data race pada state DSP.
   * Terapkan **debounce** (mis. 200–300 ms) dan pembatalan render sebelumnya saat user menggeser marker/knob/mode.
   * `juce::DragAndDropContainer::performExternalDragDropOfFiles()` WAJIB dipanggil dari **Message Thread** (mis. dari `mouseDrag()`), dan hanya jika file `.wav` sudah selesai ditulis, di-*flush*, dan stream writer sudah ditutup.

4. **Penamaan File Unik & Persisten:**
   * Simpan semua hasil render ke `%USERPROFILE%\Documents\ThrowFX_Bounces\`.
   * Timpa/ganti file staging/terakhir jika file tersebut **belum pernah di-drag** agar folder tidak penuh oleh file sampah.
   * Begitu file sudah di-drag ke FL Studio, render berikutnya WAJIB membuat nama file unik baru: `ThrowFX_YYYYMMDD_HHMMSS_<counter>.wav` agar Audio Clip yang sudah ada di Playlist tidak pernah tertimpa.

## 2. Struktur Proyek Target

```text
Throw-Fx/
├── CMakeLists.txt
├── Source/
│   ├── PluginProcessor.h / .cpp      # Audio pass-through, BPM host, RingBuffer capture, APVTS state
│   ├── PluginEditor.h / .cpp         # UI utama, kontrol mode/efek, tombol Capture/Preview/Drag
│   ├── Engine/
│   │   ├── RingBufferCapture.h       # Lock-free circular buffer (15s stereo) + micro-fade 10 ms
│   │   ├── FXProcessor.h / .cpp      # Mode Throw/Stutter/Sweep, Reverse, Echo/Reverb/Filter ON/OFF, variasi beat lengkap
│   │   └── OfflineRenderer.h / .cpp  # Background thread renderer + WAV 32-bit float writer + auto-trim -60 dB (juga untuk Preview identik)
│   └── UI/
│       ├── ThrowFXLookAndFeel.h      # Custom minimal dark vector LookAndFeel (pill toggles, rotary arcs)
│       └── WaveformDisplay.h / .cpp  # Visualisasi waveform vektor & drag handle marker In/Out
└── docs/
    ├── prd_breakdown_vocal_throw_fx_capture_plugin.md
    └── antigravity_ide_agent_instructions.md
```

## 3. Rencana Eksekusi Bertahap (Milestones)

Kerjakan satu milestone pada satu waktu. Pastikan setiap milestone **compile tanpa error** di Windows 10 (MSVC) sebelum lanjut ke milestone berikutnya.

### **Milestone 1: Boilerplate CMake + JUCE + Plugin Kosong (SELESAI ✅)**
* Buat `CMakeLists.txt` menggunakan `FetchContent` untuk **JUCE 8** (`8.0.18-security`) dengan `FORMATS VST3 Standalone` dan `COPY_PLUGIN_AFTER_BUILD FALSE`.
* Implementasikan audio *pass-through* transparan + window UI kosong yang HiDPI-friendly.
* **Perintah Build Windows (PowerShell):**
  ```powershell
  cmake -B build-win -G "Visual Studio 18 2026" -A x64
  cmake --build build-win --config Release --parallel
  ```
* **Verifikasi:** Bundle `ThrowFX.vst3` disalin ke `C:\Program Files\Common Files\VST3\`, terdeteksi dan termuat normal di **FL Studio 2026** (tajam di 200% DPI).

### **Milestone 2: Lock-Free Capture + Waveform + Marker In/Out (SELESAI ✅)**
* Implementasikan `RingBufferCapture` (15 detik stereo, *lock-free* via `juce::AbstractFifo`).
* Tambahkan tombol `CAPTURE` di UI untuk membekukan (*freeze*) buffer terakhir.
* Gambar waveform di `WaveformDisplay` lengkap dengan 2 marker vertikal (`IN` & `OUT`) yang bisa digeser dengan mouse.
* Terapkan micro-fade 10 ms di awal & akhir potongan agar bebas *click/pop*.

### **Milestone 3: FX Engine Dasar (Echo + Reverb + Filter + Wet Only) (SELESAI ✅)**
* Implementasikan `FXProcessor`: Stereo Ping-Pong Delay (BPM sync dari `AudioPlayHead`), `juce::dsp::Reverb`, serta Low-Cut (HPF) & High-Cut (LPF).
* Tambahkan saklar `Wet Only` (default `true`).
* Tambahkan fitur `Play Preview` dengan opsi `Mute Pass-through`.

### **Milestone 4: Mode Throw/Stutter/Sweep + Reverse + Offline Pre-Render + Drag-and-Drop (SELESAI ✅)**
* Perbarui `FXProcessor` & APVTS:
  * **3 Mode Processing:** `Throw` (post-vocal), `Stutter` (repetisi ritmis BPM-sync ala StutterVox dengan kontrol `Rate`, `Repeats` `2–16`, dan `Fade In` `0–100%`), serta `Vocal Sweep` (*pre-vocal reverse reverb riser* ala BackVerb: reverse → FX + tail → reverse balik).
  * **Toggle `Reverse`** (membalik potongan audio).
  * **Saklar ON/OFF per modul FX:** `Echo [ON/OFF]`, `Reverb [ON/OFF]`, `Filter [ON/OFF]`.
  * **Variasi beat lengkap (BPM sync):** `1/32`, `1/16`, `1/16T`, `1/8`, `1/8T`, `1/8D`, `1/4`, `1/4T`, `1/4D`, `1/2`, `1/2D`, `1 Bar`.
* Implementasikan `OfflineRenderer` di *background thread* dengan instance `FXProcessor` terpisah, debounce 250 ms, dan pembatalan render lama.
* Render potongan `In`–`Out` + *tail padding* (dengan *soft-clip safety* & *auto-trim silence* -60 dB) ke `%USERPROFILE%\Documents\ThrowFX_Bounces\` (32-bit float stereo) dengan kebijakan penimpaan file sebelum di-drag / nama unik `ThrowFX_YYYYMMDD_HHMMSS_<counter>.wav` setelah di-drag.
* Selaraskan `Play Preview` agar memutar hasil render yang **100% identik** untuk semua mode (`Throw`, `Stutter`, `Vocal Sweep`, `Reverse`).
* Tampilkan indikator status `Rendering...` / `Ready`.
* Sambungkan tombol `Drag to Timeline` ke `performExternalDragDropOfFiles()` pada **Message Thread**.

### **Milestone 5: State Persistence & Uji FL Studio (SELESAI ✅)**
* Simpan parameter FX, mode, toggle `Reverse`, saklar ON/OFF efek, & posisi marker melalui `getStateInformation()` / `setStateInformation()`.
* Uji fitur **Smart Disable** di FL Studio 2026 Windows (pastikan Play Preview tetap bekerja saat timeline berhenti).
* Pastikan tidak ada memory leak dan file `.wav` hasil drag tidak hilang/tertimpa.

## 4. Status Proyek

**Milestone 1–5 (MVP v1) sudah selesai** dan ter-build bersih di Windows 10 (MSVC `Visual Studio 18 2026`, JUCE 8 `8.0.18-security`), termasuk UI compact `760×450` (dinamis menampilkan Stutter Bar saat `Mode == Stutter`), zero-warning `AudioFormatWriterOptions`, serta state persistence ringan. Pengembangan selanjutnya mengikuti daftar **Roadmap v2** di PRD.

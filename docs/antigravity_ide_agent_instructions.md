# Agent Instructions — ThrowFX VST3 Plugin (Windows 10 Boot Camp)

**Target Environment:** Development & Testing di **Windows 10 x64 Boot Camp** (Visual Studio 2026 MSVC + CMake 4.x + Git).
**Framework:** JUCE 8 (`8.0.18-security` via CMake `FetchContent`) + C++20.
**Target Format:** VST3 (`ThrowFX.vst3`) & Standalone.
**Install Path VST3:** `C:\Program Files\Common Files\VST3\` (setup 1x `icacls` bila copy otomatis dari terminal non-Admin).
**Target Host Uji:** FL Studio 2026 (Windows 10 x64).

## 1. Aturan Wajib Agent

1. **Real-Time Audio Safety (`processBlock`):**
   * DILARANG alokasi memori, *file I/O*, *logging*, atau *blocking mutex lock*.
   * Gunakan `juce::AbstractFifo` untuk memindahkan sampel dari `processBlock()`.
2. **Kompatibilitas Windows 10, MSVC & HiDPI:**
   * Gunakan `juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)` (jangan hardcode path).
   * Sertakan `COPY_PLUGIN_AFTER_BUILD FALSE` di `CMakeLists.txt`.
   * Gunakan *vector drawing* JUCE agar tajam di scaling **200% DPI (192 DPI)**.
3. **Offline Render & Drag-and-Drop:**
   * `OfflineRenderer` berjalan di *background thread* dengan debounce 250 ms, instance `FXProcessor` lokal terpisah, penulisan atomik WAV 32-bit float stereo, dan `performExternalDragDropOfFiles()` dipanggil dari **Message Thread**.
   * Timpa file staging sebelum di-drag; buat nama unik `ThrowFX_YYYYMMDD_HHMMSS_<counter>.wav` setelah di-drag.
4. **Pendekatan Iteratif per Fitur:**
   * Matangkan **1 fitur efek** sampai benar-benar solid di FL Studio sebelum menambahkan fitur berikutnya.

## 2. Struktur Proyek Saat Ini (Fokus Fitur #1: `Throw`)

```text
Throw-Fx/
├── CMakeLists.txt
├── Source/
│   ├── PluginProcessor.h / .cpp      # Capture, BPM host, APVTS (Throw), Raw/FX Preview, State, Presets
│   ├── PluginEditor.h / .cpp         # UI compact 4 baris (740x430)
│   ├── Engine/
│   │   ├── RingBufferCapture.h       # Lock-free selective REC/STOP buffer (30s stereo) + micro-fade 10 ms
│   │   ├── FXProcessor.h / .cpp      # Vocal Throw (Echo BPM-sync + Reverb + HPF/LPF + dynamic tail)
│   │   └── OfflineRenderer.h / .cpp  # Background thread WAV 32-bit float writer
│   └── UI/
│       ├── ThrowFXLookAndFeel.h      # Custom minimal dark vector LookAndFeel
│       └── WaveformDisplay.h / .cpp  # Live preview, click-drag select, IN/OUT markers, Zoom/Pan
└── docs/
    ├── prd_breakdown_vocal_throw_fx_capture_plugin.md
    └── antigravity_ide_agent_instructions.md
```

## 3. Perintah Build Windows (PowerShell)

```powershell
cmake --build build-win --config Release --parallel
```

## 4. Status Saat Ini

* **Fondasi inti + Fitur #1 (`Throw`) aktif & bersih** (seluruh fitur lain seperti `Sweep`, `Stutter`, `Tape Stop`, dan `Reverse` sudah dihapus sementara agar fokus mematangkan `Throw`).
* Setelah `Throw` disetujui di FL Studio 2026, lanjutkan satu per satu ke **Fitur #2 (`Sweep`)**, lalu fitur berikutnya.

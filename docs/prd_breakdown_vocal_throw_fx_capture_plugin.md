# Product Requirements Document (PRD) — FINAL
## Nama Produk: **ThrowFX** (Phrase Capture, Throw, Stutter & Sweep Drag-Out Plugin)

* **Target Platform MVP v1:** Windows 10 x64 (Boot Camp) via Visual Studio 2026 (MSVC, v18 / MSVC 14.5x) + CMake 4.x
* **Target Format MVP v1:** VST3 (`ThrowFX.vst3`) & Standalone (untuk debug cepat)
* **Target Host Utama:** FL Studio 2026 (Windows 10 x64)
* **Path Instalasi VST3:** `C:\Program Files\Common Files\VST3\` — **wajib** untuk FL Studio 2026 karena path tambahan lewat tombol `+` di Plugin Manager FL Studio hanya dipindai sebagai VST2 (bukan VST3). Untuk build/copy otomatis dari terminal non-Admin, jalankan 1x setup izin tulis: `icacls "C:\Program Files\Common Files\VST3" /grant "${env:USERNAME}:(OI)(CI)M" /T`.
* **Tech Stack:** C++20, JUCE 8 (pinned release tag `8.0.18-security` via CMake `FetchContent`, kompatibel dengan CMake 4.x), Win32/MSVC
* **Platform Roadmap v2 (Deferred):** macOS (VST3 & AU `.component` via Xcode)

---

## 1. Visi & Tujuan Produk
Memungkinkan produser musik, DJ, dan editor mashup di FL Studio untuk menangkap (*capture*) potongan vokal atau instrumen langsung dari timeline, menandai area mulai/selesai efek secara presisi, memprosesnya menjadi **Vocal Throw** (Echo/Reverb *post-vocal*), **Vocal Stutter** (repetisi ritmis BPM-sync ala *StutterVox*), atau **Vocal Sweep** (*pre-vocal reverse reverb riser* ala *BackVerb*) lengkap dengan filter dan opsi *reverse*, lalu menyeret (*drag-and-drop*) hasilnya kembali ke Playlist FL Studio sebagai Audio Clip `.wav` yang bersih, bebas *phase cancellation*, dan aman dari *missing file*.

---

## 2. Alur Kerja Inti (End-to-End Flow)
1. **Capture / Input:**
   * *Mode A (Retrospective / Live Capture):* *Lock-free ring buffer* menangkap 15 detik audio terakhir secara terus-menerus sehingga suku kata pertama tidak hilang saat tombol *Capture* ditekan terlambat.
   * *Mode B (Drag-In File — v2):* Tarik file `.wav` langsung dari Browser/Playlist FL Studio ke dalam UI plugin.
2. **Waveform Editing & Marking:**
   * Tampilan waveform stereo dengan dukungan **Zoom & Scroll** (v2) dan **2 marker vertikal** (`In` / `Out`) untuk menentukan *Send Window*.
   * **Micro-Fade & Zero-Crossing:** Otomatis memasang fade tipis default `10 ms` (rentang 5–15 ms) pada titik potong `In` dan `Out` untuk mencegah *click/pop*.
   * **Grid Snap (v2):** Opsional snap ke grid beat berdasarkan BPM host FL Studio.
3. **FX Processing Chain & Modes:**
   * **Mode Processing (`Throw` / `Stutter` / `Sweep` / `Tape Stop`):**
     * **Throw (Post-Vocal):** Efek menggema *setelah* potongan vokal (`Wet Only` default).
     * **Stutter (Rhythmic Chop, ala StutterVox):** Mengulang potongan `In`–`Out` sesuai BPM host dengan kontrol **`Rate`** (variasi beat lengkap), **`Repeats`** (`2`–`16` kali), dan **`Fade In`** (`0–100%` *volume ramp* agar repetisi naik mulus masuk ke vokal) + micro-fade bebas klik.
     * **Sweep (Pre-Vocal Riser, BPM-Locked):** Otomatis *Reverse potongan → Reverb (+ Echo bila aktif) → Reverse balik*, dipotong **presisi mengikuti BPM host (`1/4`, `1/2`, `1 Bar`, `2 Bars`)**, dengan kurva **Exponential Swell (`Curve`)**, **blend fade 20 ms** di ujung puncak, dan **Auto-Normalize `-3 dBFS`** agar langsung pas di grid FL Studio dan seimbang volumenya dengan vokal asli.
     * **Tape Stop:** Efek vokal melambat dan turun pitch seperti vinyl/tape berhenti dengan kontrol **`Stop Curve`** (`0–100%`) + fade-out halus.
   * **Waveform Zoom & Preview Tanpa Efek:** Tombol Zoom **`-` / `1:1` / `+`**, scroll wheel untuk zoom hingga 50x, drag untuk pan, serta tombol **`Raw`** untuk mendengarkan potongan `In`–`Out` tanpa efek sebelum dibanding dengan **`Play FX`**.
   * **Toggle `Reverse`:** Membalik potongan audio untuk efek *reverse vocal chop/throw* kreatif (bisa dikombinasikan dengan efek apa saja).
   * **Saklar ON/OFF per Modul FX:** `Echo [ON/OFF]`, `Reverb [ON/OFF]`, dan `Filter [ON/OFF]` agar user bebas memilih efek yang diterapkan (Echo saja, Reverb saja, Phone/Lo-Fi filter saja, atau kombinasi).
   * **Wet Only / Dry + Wet Toggle:** Default `100% Wet Only` agar tidak terjadi suara dobel / *phase cancellation* saat ditempel di atas vokal asli di Playlist.
   * **Stereo Echo / Delay:** Time (Sync BPM lengkap: `1/32`, `1/16`, `1/16T`, `1/8`, `1/8T`, `1/8D`, `1/4`, `1/4T`, `1/4D`, `1/2`, `1/2D`, `1 Bar`), Feedback, Mix, Ping-Pong toggle.
   * **Reverb:** Room Size / Decay, Damping, Mix (`juce::dsp::Reverb`).
   * **Tone Filter:** Low-Cut (HPF) & High-Cut (LPF) agar ekor gema tidak *muddy* atau untuk karakter *phone/lo-fi*.
   * **Tail Control:** Penambahan *tail padding* otomatis (misal 2–4 detik), *soft-clip / peak safety limiter* ringan, dan *auto-trim silence* (-60 dB).
4. **Background Pre-Render (Offline Bounce):**
   * Setiap kali marker, mode, atau parameter FX berubah, gunakan **debounce** (mis. 200–300 ms) dan batalkan (*cancel*) job render sebelumnya yang masih berjalan agar UI tetap responsif dan disk tidak terbebani saat user menggeser marker/knob.
   * *Background thread* merender potongan audio ke file **32-bit float stereo WAV** (mengikuti *sample rate* aktif FL Studio).
   * **Play Preview** memutar hasil render yang **100% identik** dengan file yang akan di-drag sehingga mode `Throw`, `Stutter`, `Vocal Sweep`, dan `Reverse` semuanya terdengar persis seperti hasil akhirnya.
   * Disimpan ke **folder persisten** (bukan `%TEMP%`): default `%USERPROFILE%\Documents\ThrowFX_Bounces\` (menggunakan API `juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)`).
   * **Manajemen File & Nama Unik:** Agar `ThrowFX_Bounces\` tidak penuh oleh file sampah, selama file hasil render terakhir **belum pernah di-drag**, render berikutnya menimpa/mengganti file staging/terakhir tersebut. Begitu file sudah di-drag ke FL Studio, render berikutnya wajib membuat nama file unik baru dengan format `ThrowFX_YYYYMMDD_HHMMSS_<counter>.wav` sehingga Audio Clip yang sudah masuk Playlist tidak pernah tertimpa.
   * *(Opsi v2 / Lintas OS):* Opsi mengganti folder bounce secara manual ke partisi bersama (mis. ExFAT) untuk proyek `.flp` yang dibuka bolak-balik antara Windows Boot Camp & macOS.
5. **Drag-and-Drop to Timeline:**
   * Indikator status `Rendering...` berubah menjadi `Ready` setelah file `.wav` selesai ditulis dan ditutup di disk.
   * User menarik tombol **Drag to Timeline** langsung ke Playlist FL Studio menggunakan `performExternalDragDropOfFiles()`.

---

## 3. Ruang Lingkup Fitur (MVP v1 vs Roadmap v2)

### **MVP v1 (Target Build & Tes Windows 10 Boot Camp)**
- [x] *Pass-through* audio transparan + *Lock-free Ring Buffer* Capture (15 detik stereo). *(Milestone 1–2)*
- [x] Visualisasi waveform dasar + marker `In` / `Out` (drag mouse) + micro-fade 10 ms. *(Milestone 2)*
- [x] Toggle `Wet Only` (default aktif) / `Dry + Wet`. *(Milestone 3)*
- [x] Stereo Ping-Pong Delay/Echo (BPM-sync) + Reverb dasar + Low-Cut/High-Cut Filter. *(Milestone 3)*
- [x] Tombol **Play Preview** dengan opsi **Mute Pass-through**. *(Milestone 3)*
- [x] **Mode Processing `Throw` / `Stutter` (`Rate`, `Repeats`, `Fade In`) / `Vocal Sweep`** (pre-vocal reverse reverb riser). *(Milestone 4)*
- [x] **Saklar ON/OFF per efek** (`Echo`, `Reverb`, `Filter`) + **toggle `Reverse`** + **variasi beat lengkap** (`1/32` s.d. `1 Bar`). *(Milestone 4)*
- [x] Background Pre-Render ke 32-bit Float Stereo WAV di `%USERPROFILE%\Documents\ThrowFX_Bounces\` + preview identik hasil render. *(Milestone 4)*
- [x] Tombol **Drag to Timeline** (Windows external drag-and-drop ke Playlist FL Studio). *(Milestone 4)*
- [x] State persistence (`getStateInformation` / `setStateInformation`) untuk parameter FX, mode, & posisi marker (tanpa menyimpan raw audio buffer besar di `.flp`). *(Milestone 5)*

### **Roadmap v2 (Penyempurnaan & Cross-Platform)**
- [ ] *Zoom/Scroll* waveform & *Grid Snap* mengikuti BPM host.
- [ ] Pemisahan kontrol **Tail Cutoff Marker** & kurva *Tail Fade / Ducking*.
- [ ] *Drag-In* file `.wav` langsung ke dalam plugin.
- [ ] Kustomisasi manual folder bounce (untuk workflow partisi bersama Windows/macOS).
- [ ] Undo/Redo posisi marker & tombol pembersih file bounce lama yang tidak terpakai.
- [ ] Preset FX (*Vocal Throw 1/4*, *Lush Fade Out*, *Slapback Echo*, *Stutter 1/16 Build*, *Pre-Vocal Sweep*).
- [ ] Porting & build **macOS VST3 & AU (`.component`)** via Xcode.

---

## 4. Non-Functional Requirements (NFR) & Mitigasi Risiko
| Aspek / Risiko | Solusi Arsitektur |
| :--- | :--- |
| **Audio Glitch / XRUN (`processBlock`)** | Dilarang alokasi memori (`new`/`malloc`), *blocking mutex*, atau *file I/O* di `processBlock()`. Wajib gunakan `juce::AbstractFifo`. |
| **Data Race DSP State** | `OfflineRenderer` wajib memakai instance `FXProcessor` terpisah dari audio preview real-time agar tidak terjadi data race pada state filter/delay/reverb. |
| **UI Freeze saat Drag-and-Drop** | Offline render wajib berjalan di *background thread* dengan debounce & pembatalan render lama, dan selesai (`flush`/close) sebelum `performExternalDragDropOfFiles()` dipanggil. |
| **Missing Audio File & Penumpukan File Bounce** | Wajib gunakan folder persisten `%USERPROFILE%\Documents\ThrowFX_Bounces\`. Timpa file terakhir jika belum pernah di-drag; buat nama unik baru (`ThrowFX_YYYYMMDD_HHMMSS_<counter>.wav`) setelah file di-drag ke Playlist. |
| **Phase Cancellation / Double Vocal** | Mode default output adalah `100% Wet Only`. |
| **FL Studio `Smart Disable`** | Wajib diverifikasi di FL Studio 2026 Windows agar **Play Preview** tetap bersuara saat timeline dihentikan (*stop*). |
| **HiDPI Display Scaling (Boot Camp)** | Display Retina pada Windows 10 Boot Camp saat ini berjalan di scaling **200% (192 DPI)** (umumnya 150%–200%). Seluruh komponen UI wajib berbasis vektor JUCE (`Graphics`) agar tetap tajam dan tidak terpotong. |
| **Kompatibilitas MSVC** | Gunakan standar C++20, sertakan header eksplisit (`<cmath>`, `<atomic>`), dan hindari path separator hardcode. |

---

## 5. Kriteria Sukses MVP v1 (Acceptance Criteria)
1. `ThrowFX.vst3` berhasil dikompilasi di Windows 10 menggunakan Visual Studio 2026 (`Release x64`) tanpa error.
2. Plugin terdeteksi dan termuat normal di **FL Studio 2026 (Windows)** dari `C:\Program Files\Common Files\VST3\`.
3. Capture 15 detik terakhir berjalan mulus tanpa *audio dropout* atau *click/pop*.
4. Mode `Throw`, `Stutter`, `Vocal Sweep`, dan toggle `Reverse` bekerja sesuai preview dan parameter ON/OFF efek.
5. Hasil drag `.wav` langsung jatuh menjadi Audio Clip di Playlist FL Studio 2026, berformat **32-bit float stereo**, tidak menimpa hasil drag sebelumnya, dan bebas clipping.

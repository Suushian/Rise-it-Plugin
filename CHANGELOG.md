# Changelog — RiseIt (by SUSHIAN)

All notable milestones and releases for **RiseIt** (`VST3`, Windows x64, FL Studio 26) are documented in this file.

## [1.1.1] — 2026-12-08 (Stylized Sci-Fi Typography & Prominent `SUSHIAN` Developer Branding)
### Changed
- **Embedded `Orbitron` + `Oxanium` Typography (`assets/fonts/`, `src/ui/Theme.h`, `CMakeLists.txt`):**
  - Upgraded UI fonts from `Space Grotesk` to official unmodified SIL OFL 1.1 static TTFs: **`Orbitron v2.001`** (`SemiBold`, `Bold`, `ExtraBold`, `ttfautohint`-hinted) for display branding (`RISEIT`, `SUSHIAN`), Hero `INTENSITY` orb `%` readout & caption, primary CTA buttons (`Render Riser`, `Drag to FL Studio`), waveform empty-state headline, `Settings` title, browser column headers, and orbital macro knob labels (`PITCH`, `STUTTER`, `FILTER`, `SPACE`, `WIDTH`, `LEVEL`).
  - Paired with **`Oxanium v2.000`** (`Regular`, `Medium`, `SemiBold`, `Bold`) across all buttons, preset pills, 112-preset browser rows, tooltips, popup menus, status bar whispers, and tabular numeric readouts (leveraging `Oxanium`'s native `578`-unit zero-jitter tabular digits!), plus **`JetBrains Mono`** retained for fixed-width OS file paths.
  - Added exact DirectWrite/HarfBuzz portable-metrics optical cap-height calibration (`kOxaniumOpticalScale = 0.82f`, `kOrbitronOpticalScale = 0.95f`), `createSliderTextBox` scaling, and dynamic Hero Orb `%` auto-fit so zero labels clip at any size or HiDPI scale (`100%..200%`). Total embedded font footprint dropped from `611.7 KiB` to `506.9 KiB`.
- **Prominent `SUSHIAN` Developer Branding & Clean Bottom Bar (`PluginEditor`, `SettingsOverlay`, `PresetBrowserOverlay`):**
  - **Header Lockup:** Stacked luminous **`RISEIT`** (`Orbitron ExtraBold` with subtle cyan glow) directly above **`● BY SUSHIAN`** (`Orbitron Bold`, luminous glowing cyan) beside an enlarged `30×30` emblem in the `52 px` header (`156 px` reserved zone).
  - **Clean Bottom Status Bar:** Removed the bottom-right `DEVELOPED BY SUSHIAN` pill and the diagonal corner resize grip (`ResizableCornerComponent`, `setResizable(false, false)`) for a minimal, distraction-free bottom edge (`UI Scale 100%..200%` in Settings and programmatic `More ▾` drawer expansion remain active).
  - **`Settings` Overlay:** Added a dedicated `44 px` glass **`DEVELOPED & DESIGNED BY SUSHIAN`** signature banner card alongside **`RISEIT V1.1.1 / Reverse-Reverb Riser Engine`**, plus an upgraded glowing `Orbitron` **`SUSHIAN`** chip in the header (fits cleanly inside both `560 px` default and `516 px` minimum height).
  - **`Preset Browser` Footer:** Added an engraved **`● FACTORY SOUND DESIGN BY SUSHIAN`** micro-signature beneath the bottom-right click hint.
- **Accent LED Colour Picker (`SettingsOverlay` + `SettingsManager`):** Added `accentColor` (ARGB) to `GlobalSettings` with 6 curated hardware LED swatches (Electric Cyan default, Magenta, Emerald, Amber, Violet, Rose). Persisted in `settings.json` and applied live to knobs, buttons, bars, glow arcs, and tooltip accents via `RiseItLookAndFeel::setAccentColor()`.
- **Preset Morphing (A → Blend → B) (`PluginEditor`):** Added morph slider (0%..100%) interpolating between two factory presets' RenderParams (intensity, pitch sweep, stutter, filter, space, width, level, slice, rev tone/density, curve bend). Morph Mode segment bar selects Off / A / Blend / B. Morph name displayed as `"Morph: PresetA -> PresetB"`.

## [1.1.0] — 2026-12-08 (Core DSP Overhaul — True Reverse-Reverb Riser Engine)
### Changed
- **Universal Reverse-Reverb Riser Base (`src/dsp/ReverseReverbBase.{h,cpp}`):** Every riser and all **112 factory presets** are now built on the classic studio **Reverse-Reverb swell** pipeline instead of looping raw forward audio:
  1. **Auto-Slice (`0.75 s` default, `0.20..2.00 s`):** Automatically skips quiet lead-in silence (adaptive onset detection + `8 ms` pre-roll, toggleable via `Skip Silence / From Start`) and captures the opening syllable/chord/transient with silky anti-click windowing, local slice DC removal, gentle `-6 dB` low-end mud shelf (`110 Hz`), and subtle mono stereoization.
  2. **100%-Wet Zero-Metallic Cathedral Reverb:** 6 cascaded stereo Schroeder allpass diffusers feeding an 8-line LFO-modulated orthogonal Walsh-Hadamard FDN tank with build-length-adaptive RT60 (`targetDropDb = 46 - 24 * revDensity`), tone damping (`revTone`), optional dual-grain **octave-up shimmer (`revShimmer`)**, and club-safe stereo cross-coherence (`corr ≈ +0.20..+0.75`).
  3. **Peak-Aligned True Reverse:** Automatically locates the forward wet bloom peak and reverses sample-for-sample so maximum density hits straight on the final downbeat with seamless fade-in from silence at bar 1 and automatic `-2.85 dBFS` pre-FX loudness normalization.
  4. **Zero-Smear In-Key Bypass & Zero-Loop Tape Sweep:** Pure in-key `0 st` swells bypass `Stretch/Tape` completely (zero phase-vocoder coloration, ~190–284 ms renders); `Tape` mode integrates phase backwards from the climax sample so speed-ups never wrap around or drop off before the drop.
- **Re-voiced All 112 Factory Presets (`src/dsp/PresetLibrary.cpp`):**
  - Default `Vocal Lift` (#1), `Air Wash`, `Wide Bloom`, `Snare Build`, `Noise Climb`, `Subtle Transition`, and pure harmonic vocal/pad/utility pulls now stay cleanly **in-key (`0 st`)** while synth/EDM/tape/tension/bass/trap/downlifter presets layer pitch sweeps, resonant filters, `1/4..1/64` gated stutter rolls, shimmer, air noise, and `Ring` echo tails on top.
  - Raised gentle rising `ampStartGain` floors so natural reverse-reverb tail growth stays rich right from bar 1; tuned `Downlifter` density and early falling curves for decisive drops.
- **Live Visual Auto-Slice Highlight & Advanced Row (`WaveformView` + `PluginEditor`):**
  - The oscilloscope waveform now highlights the exact captured **`REV SLICE 0.75s`** window inside the trimmed region (tracking live onset skip and manual start-handle drags!).
  - Added a dedicated top row inside the `More ▾` drawer (`REV SLICE`, `REV TONE`, `SHIMMER`, `TAIL DENSITY`, `ONSET: Skip Silence / From Start`); collapsed `860×560` canvas stays untouched.
- **Full Persistence & Compatibility:** Added `sliceSec`, `skipLeadingSilence`, `revTone`, `revShimmer`, `revDensity` to preset JSON and FL Studio `.flp` (`RSIT v1`) state persistence with full backward compatibility for `v1.0.0` projects and VST3 FUID (`Rsit`/`Rst0`).
- **Tests (`tests/test_phase5.cpp`):** Added deep automated verification for silence onset skipping, raw start slicing, genuine upward reverse-reverb swell on flat amp envelope, mono-to-stereo widening, octave shimmer stability, climax-locked Tape sweeps, slice locality (ignoring un-sliced tail audio), silence preservation, and JSON backward compatibility (`42/42`, `20,428` assertions, `30/30` matrix `PASS`).

## [1.0.0] — 2026-12-07 (Personal Release — Phase 5)
### Added
- **Personal `SUSHIAN` Signature & Branding:**
  - Quiet-luxury engraved **`BY SUSHIAN`** badge in the bottom-right status bar corner (safely clear of the resize corner).
  - **`SUSHIAN`** pill badge alongside **`V1.0.0`** in the `Settings` overlay header.
  - VST3 vendor string updated to **`SUSHIAN`** (while preserving exact VST3 FUID `Rsit` / `Rst0` for full project compatibility with earlier FL Studio saves).
- **Phase 5 Automated Stress & Durability Suite (`tests/test_phase5.cpp`):**
  - 60 s source & 16-bar @ 70 BPM (~54.86 s) large render tests + boundary rejection tests (`> 50 MB`, `> 60 s`).
  - Rapid 20-job cancel / re-render worker churn with atomic 3x batch WAV export verification and zero stale `.tmp` files.
  - 250 adversarial `NaN`/`±Inf`/out-of-range `sanitized()` fuzz trials + 16 randomized extreme full renders (up to `2.0x` gain into `-1.0 dBTP` limiter).
  - 15-cycle `RSIT` v1 binary state container save/load durability + truncated/corrupt header rejection + `SettingsManager` multi-cycle round-trip.
  - Concurrent dual-thread lock-free `PreviewPlayer` stress (120 rapid start/stop/swap transitions during active audio processing).
- **Personal Build & Install Packaging (`tools/`):**
  - `tools/build-windows.ps1`: one-command repeatable Windows MSVC x64 Release build (`-Standalone`, `-RunTests`, `-RunBench`, `-RunPluginval`, `-Install`, `-UserLocal`, `-Clean`).
  - Upgraded `tools/install-vst3.ps1` with `-UserLocal` (no admin required), `-Uninstall`, running FL Studio (`FL64.exe`) lock check, and SHA-256 verification.
  - Release artifact package now bundles `RiseIt.vst3`, `install-vst3.ps1`, `USER-GUIDE.md`, `CHANGELOG.md`, `pluginval-report.txt`, and `SHA256SUMS.txt`.
- **User Documentation:** Concise personal manual in [`docs/USER-GUIDE.md`](docs/USER-GUIDE.md) and final phase report in [`docs/reports/phase-5.md`](docs/reports/phase-5.md).

### Changed
- Bumped plugin & CMake version from `0.1.0` to **`1.0.0`** across `CMakeLists.txt`, `RiseItConfig.h`, state/preset JSON metadata, and UI header badges.

---

## [0.4.3] — 2026-12-07 (Phase 4 — Flagship UI/UX, VBlank, 112 Presets, PR #6)
- **Orbital Center-Stage Layout (`v4`):** `860×560` collapsed / `860×724` expanded single-flow UI with hero `INTENSITY` orb, live stereo `L/R` preview audio halo, 6 satellite macro knobs with signal-routing constellation arcs, and WCAG 2.1 AA+/AAA obsidian-cyan palette (`PaletteTokens.h`).
- **Embedded Boutique Typography:** `Space Grotesk` (Regular/Medium/Bold) + `JetBrains Mono` (Medium) under SIL OFL 1.1 with lock-free `FontBundle` cache.
- **Hardware VBlank Sync (`v4.1`):** `juce::VBlankAttachment` (`IDXGIOutput::WaitForVBlank`) for native 60/120/144/240 Hz animation + `RectangleList<float>` batched waveform rendering + smooth playhead interpolation.
- **112 Unique Factory Presets (`v4.2`):** 12 core classics preserved verbatim + 100 brand-new handcrafted presets across 13 categories (incl. `Cinematic` and `Downlifter`), exact `56 Cut / 56 Ring` split, minimum pairwise parameter distance `0.4300`, viewport row culling, and `Pitch Fall` filter in the 3-column Preset Browser (`P`).
- **Unified Glass Theme (`v4.3`):** Transparent rounded smoked-obsidian hover tooltips with soft drop shadow, cyan shortcut highlighting, and VBlank fade-in; harmonized `PopupMenu` and rounded `TextEditor`; redesigned `SettingsOverlay` with glass cards and `BacklitSegmentBar` sample-rate selector.

## [0.3.0] — 2026-12-07 (Phase 3 — Musical DSP Lanes & Presets, PR #5)
- Added `StutterLane` (`Moving`/`Frozen`, `1/4..1/64`), `NoiseLane` (`White`/`Pink`), `SpaceLane` (Reverb + tempo-synced Delay), `WidthLane` (M/S + 24 dB/oct Butterworth low-end mono safety), 12 core factory presets, user JSON preset save/load (schema v2 with v1 migration), Batch Variation `1x/3x/5x`, and 30-scenario genre matrix (`30/30 PASS`).

## [0.2.0] — 2026-12-07 (Phase 2 — VST3 Workflow, FLAC State & Preview, PR #4)
- Full 7-state offline workflow (`Empty`, `Loaded`, `Rendering`, `Ready`, `Stale`, `Error`, `Dragging`), `RSIT` v1 binary state container with lossless embedded FLAC source (preserving >0 dBFS float headroom), lock-free `PreviewPlayer` with A/B raw source toggle, `SettingsManager` (`%APPDATA%\RiseIt\settings.json`), and verified `AD-12` drag lock.

## [0.1.0] — 2026-12-07 (Phases 0 & 1 — Bootstrap, CI & Core DSP, PRs #1–#3)
- Project specification docs (`docs/00..09`), CMake + Windows MSVC x64 CI + `pluginval v1.0.4` L5 validation, pure-C++20 offline DSP engine (`signalsmith-stretch 1.4.0` + coupled `Tape` resampler, `FilterLane`, `AmpLane`, `-1.0 dBTP` downward-only true-peak limiter, 24-bit TPDF dithered WAV atomic export, SplitMix64 deterministic RNG).

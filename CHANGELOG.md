# Changelog — RiseIt (by SUSHIAN)

All notable milestones and releases for **RiseIt** (`VST3`, Windows x64, FL Studio 26) are documented in this file.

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

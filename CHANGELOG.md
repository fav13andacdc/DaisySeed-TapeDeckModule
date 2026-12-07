# Changelog

All notable changes to this project will be documented in this file.

## [2.0.0] - 2026-12-06

### Added
- **Dual-Mode Tape Delay (`TS4`):** Flipping `TS4` up transforms Side 2 into a 50ms–1000ms tap-tempo tape delay while retaining saved Side 1 Saturation parameters via shadow state variables (`m_driveVal`, `m_toneVal`, `m_volumeVal`, `m_lagTimeVal`).
- **Tape Delay Mode Controls (`TS4` Up):**
  - **Pot 1 (`Div`):** Rhythmic tap-tempo subdivision selector across four zones (**1/4**, **Dotted 1/8**, **1/8 Triplet**, and **1/8**).
  - **Pot 2 (`Tape Wear`):** Physical tape-aging model applying progressive playhead spacing loss (12 kHz down to 1.3 kHz), low-end head-bump resonance, loop saturation, and subtle oxide micro-dropouts.
  - **Pot 3 (`Repeats`):** Delay feedback control from single repeats into infinite sustain (~75%) and soft-clipped magnetic self-oscillation (75%–100%).
  - **Pot 4 (`Repeat Time`):** Manual delay time (50ms–1000ms), overridden by `FS2` Tap Tempo and reclaimed whenever turned.
  - **Pot 5 (`Mix`):** Wet/dry delay balance reaching unity repeat gain with the dry signal at 100%.
- **2x Oversampled Magnetic Saturation & Playhead Physics:** Upgraded Side 1 to 2x oversampling (96 kHz) with anti-aliasing filters, AC-biased anhysteretic magnetization, pre-emphasis/de-emphasis, and playhead head-bump / spacing-loss modeling.
- **Tape Speed Toggle (`TS3`):** Added selectable **15 ips** (wide studio master bandwidth) and **7.5 ips** (darker 7.2 kHz roll-off, thicker 105 Hz head bump, deeper wow/flutter) tape speeds.
- **Momentary Performance Footswitches:**
  - *Tape Deck Mode (`TS4` Down):* Hold **FS1** for **Momentary Tape Stop** (capstan brake with Doppler pitch dive, velocity-coupled low-pass filtering, and smooth 1.85s spin-up); hold **FS2** for **Momentary Auto-Flange** routed through a dedicated pre-primed delay tap (`dt_lagDeckR`).
  - *Tape Delay Mode (`TS4` Up):* Tap **FS2** for **Tap Tempo**; hold **FS2** for **Momentary Infinite Repeats / Self-Oscillation**; hold **FS1** to disable the delay; hold **FS1 + FS2** to disable both Saturation and Delay.
- **Dynamic Right LED Feedback:** Modulates Right LED brightness (10%–100%) in sync with FBM wow/flutter pitch drift and Auto-Flange sweeps in Tape Deck Mode, and blinks in time with the subdivided repeat rate in Tape Delay Mode.

### Changed
- **Toggle Switch Remapping:** Reassigned `TS3` to Tape Speed (`15 ips` / `7.5 ips`) and `TS4` to Mode Select (`Tape Deck` / `Tape Delay`).
- **Cassette Voice Tuning:** Removed the injected noise floor in Cassette mode while retaining ALC compression and under-biased hysteresis character.
- **Drive-Scaled Coercivity & Gain Staging:** Scaled hysteresis loop width with `Drive` and added unity makeup gain so low drive settings remain clean and transparent.

### Fixed
- **Mode-Switch Delay Warble:** Snapped `m_currentLagSamples` on `TS4` transitions so switching between Tape Delay and Tape Deck modes never whips the delay read pointer across the buffer.
- **Auto-Flange Pointer Glitch:** Routed Auto-Flange to `dt_lagDeckR` with a continuous LFO phase so holding `FS2` never pulls `dt_lagDeckL` across long slapback settings.
- **Mid-Brake Tape Stop Cutout:** Tracked `startDelay` across Stop/Start voice transitions and extended spin-up crossfading so releasing `FS1` early never drops audio.
- **32-Bit `Langevin` Zero-Crossing Precision:** Replaced small-argument `Langevin` calculations below `|x| = 0.08` with a 3-term Taylor series to eliminate single-precision floating-point cancellation noise.
- **QSPI Save Lockout in Delay Mode:** Suppressed host 2-second `FS1 + FS2` QSPI flash saves when `TS4` is in Tape Delay Mode so dual-footswitch bypass works without locking the LEDs.
  
## [1.1.0] - 2026-11-16

### Added
- **Click-free internal crossfading:** Added 15 ms smooth mix ramps (`m_satMix`, `m_dtMix`) and continuous delay-buffer writing in `TapeDeckModule` to eliminate switching pops/clicks on soft-touch footswitches.
- **Active High-Shelf Tone EQ:** Replaced `daisysp::Tone` low-pass filter with a 1.2 kHz active shelving filter offering -12 dB cut to +14 dB active boost across the `Tone` knob sweep.
- **Sub-module state query:** Added `TapeDeckModule::IsEitherModuleEnabled()` so the host audio loop (`guitar_pedal.cpp`) continues processing audio when FS1 is active while FS2 is off.

### Changed
- **Footswitch & LED assignments:** Decoupled FS1 (`Alternate` / Left) and FS2 (`Bypass` / Right) so FS1 controls Saturation (Left LED) and FS2 controls the Doubletracker (Right LED) independently.
- **Doubletracker mixing law:** Switched `BLEND` from linear interpolation to an equal-power (`cos`/`sin`) crossfade to maintain unity gain when the Doubletracker is engaged without Saturation.

### Fixed
- Fixed ~3 dB perceived volume drop when engaging the Doubletracker alone.
- Fixed startup delay-time slew transient by initializing `m_currentLagSamples` to the 2 ms reference offset in `TapeDeckModule::Init()`.
- Fixed inverted LED mapping on Terrarium hardware (`LED 0` = Right/FS2, `LED 1` = Left/FS1).

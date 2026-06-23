# Super Vox V2 A3 EQ / Compressor / Tape Color Upgrade Report

Date: 2026-06-22
Branch: `supervox-v2-dev`
Scope: Main EQ, Main Compressor, Tape Color, A3 probes/listening package, and one global-mute compatibility guard needed to preserve A2-E output silence after the stronger A3 color path.

## 1. Files Changed

- `CMakeLists.txt`
- `Source/DSP/SuperDSPBase.h`
- `Source/DSP/SuperDSPBase.cpp`
- `Source/PluginProcessor.cpp`
- `Tools/v2_a3_eq_comp_tape_probe.cpp`
- `Tools/v2_a3_eq_comp_tape_listening_render.cpp`
- `Docs/V2/V2_A3_EQ_COMP_TAPE_BLACKBOX_NOTES.md`
- `Docs/V2/V2_A3_EQ_COMP_TAPE_COLOR_UPGRADE_REPORT.md`
- `Tests/V2_A3_EQ_COMP_TAPE_UserAudio/Listening_Package/`

## 2. Official Documentation / Reference Sources

- UAD Manley Massive Passive EQ manual: https://help.uaudio.com/hc/en-us/articles/18739889642388-Manley-Massive-Passive-EQ-Manual
- Manley Massive Passive official product page: https://www.manley.com/products/pro-audio/mastering/massive-passive-eq-mastering
- UAD Fairchild Tube Limiter Collection manual: https://help.uaudio.com/hc/en-us/articles/13293388042900-Fairchild-Tube-Limiter-Collection-Manual
- UAD Fairchild Tube Limiter Collection product page: https://www.uaudio.com/products/fairchild-tube-limiter-collection
- Make Believe Studios MixHead page: https://www.makebelievestudio.com/plugins/mixhead
- Metric Halo MixHead announcement: https://mhsecure.com/MH_News/2024_06_03_MixHead_announce_MetricHaloPR.html
- MixHead official PDF manual, downloaded locally for text extraction: `work/a3_refs/MixHead_manual.pdf`

The design target was not a clone. The official references were used to steer behavior: broad/passive EQ curves, smooth Fairchild-style leveling density, and tape-like saturation/glue that does not dull the high end or flatten transients.

## 3. Plugin Doctor / Reference Plugin Availability

Plugin Doctor:

- `/Applications/PluginDoctor.app` exists and launched.
- `/Library/Audio/Plug-Ins/Components/PluginDoctor.component` exists.
- The Plugin Doctor GUI exposed analysis modes and text export, but the reference plugin browser did not populate reliably through accessibility automation in this pass, so no repeatable Plugin Doctor text export is claimed.

Reference plugins:

- `/Library/Audio/Plug-Ins/Components/uaudio_manley_massive_passive.component`: available; `auval -v aufx U391 UADx` passed.
- `/Library/Audio/Plug-Ins/Components/uaudio_manley_massive_passive_m.component`: installed.
- `/Library/Audio/Plug-Ins/Components/uaudio_fairchild_660.component`: available; `auval -v aufx U3AX UADx` passed.
- `/Library/Audio/Plug-Ins/Components/uaudio_fairchild_670.component`: installed.
- `/Library/Audio/Plug-Ins/Components/MBMixHead.component`: available; `auval -v aufx MBMH 'MHL '` passed.

Repeatable A3 blackbox-style validation is provided by `SuperVoxV2A3EqCompTapeProbe`.

## 4. Main EQ Upgrade

- Preserved all EQ parameter IDs, ranges, preset-facing values, and UI surface.
- Internally moved the EQ toward broader passive-style curves.
- Reduced narrow upper-mid pressure by widening presence/box Q and trimming 2k-8k positive boosts.
- Changed the low band to a broad low-weight bell and the high band to a broad high shelf internally.
- Kept the EQ module inside the existing draggable matrix.

Final probe deltas:

- Low band: `80 Hz +4.2085 dB`, `180 Hz +2.8299 dB`, `500 Hz +0.5992 dB`
- High band: `8 kHz +1.0651 dB`, `12 kHz +3.0960 dB`, `16 kHz +4.4510 dB`
- Presence: `3 kHz +1.2559 dB`, `6 kHz +2.5598 dB`, `9 kHz +2.8403 dB`
- `eq_pass=1`

## 5. Main Compressor Upgrade

- Preserved compressor parameter IDs, ranges, and UI surface.
- Used existing `compSmart` to steer a smoother Fairchild-inspired internal mapping.
- Softened effective ratio/threshold behavior and slightly slowed attack/release feel in smart mode.
- Added a small dry-edge blend so consonant/front transients are not flattened.
- Added very small tube-density harmonic rounding after compression; no full-band hard clamp was added.

Final probe deltas:

- `comp_transient_delta_db=2.3701`
- `comp_body_delta_db=-2.3265`
- `comp_h2_db=-61.1679`
- `comp_h3_db=-58.3765`
- `comp_pass=1`

## 6. Tape Color Upgrade

- Preserved Tape parameter identity and UI surface.
- Replaced the old simple symmetric tape path with blended asymmetric tape color.
- Added low/body state for subtle glue and density.
- Added light HF smoothing with level compensation so Drive adds color without becoming simple broadband gain.
- Added a zero-input Tape state clear so the Tape module does not create residual output on fully muted/zero blocks.
- Did not change the shared `tapeShaper.functionToUse`, because that shaper is still used by the parallel path.

Final probe deltas:

- `tape_h2_db=-51.3338`
- `tape_h3_db=-46.6957`
- `tape_rms_delta_db=0.7001`
- `tape_body_delta_db=0.7211`
- `tape_air_delta_db=0.6613`
- `tape_pass=1`

## 7. Global Mute Compatibility Guard

A3's stronger color path raised the default preset tail enough that the A2-E strict mute probe exposed residual post-DSP output after input mute. The fix does not change the mute parameter, UI, or input metering behavior.

Exact fix:

- Keep existing global input mute smoothing before DSP.
- Keep input metering before mute.
- After DSP and output trim, if global mute is active and the existing mute smoother has fully reached zero, clear final output buffers before output meter capture.

This restores A2-E behavior: input meter stays alive, final output is silent, and unmute restores audio.

## 8. Probe Results

A3 probe:

- `SuperVoxV2A3EqCompTapeProbe`: PASS
- `low_buffer_safe=1`

Regression probes:

- `SuperVoxV2A2FAirBlackboxDeEssProbe`: PASS
- `SuperVoxV2A2DMusicAiProbe`: PASS
- `SuperVoxV2A2EMusicDeEssMuteUiProbe`: PASS
- `SuperVoxV2A1ArchitectureProbe`: PASS

Mute regression after guard:

- `muted_out_rms=0.0000`
- `muted_out_meter_db=-90.0000`
- `mute_audio_pass=1`
- `global_mute_works=1`

## 9. Listening Package

Path:

`Tests/V2_A3_EQ_COMP_TAPE_UserAudio/Listening_Package`

Generated files:

- 25 WAV renders
- `README_LISTENING.md`
- `render_manifest.json`

Variants:

- `BASELINE_TARGET_MODULES_OFF`
- `A3_EQ_ONLY`
- `A3_COMP_ONLY`
- `A3_TAPE_ONLY`
- `A3_ALL_THREE`

No final listening approval is claimed. User listening is still required.

## 10. Build / AU / Low-Buffer Validation

Build:

- `make -C Builds/Mac -j8`: PASS
- Existing JUCE/UI warnings and ad-hoc signing replacement messages appeared; the build completed successfully.

AU:

- `auval -v aufx SVox SuAu`: PASS
- Output ended with `AU VALIDATION SUCCEEDED.`

Low buffer:

- `SuperVoxLowBufferProbe`: PASS
- `SuperVoxLowBufferRealtimeStressProbe`: PASS
- Realtime stress reported `nonfinite=0` on all printed rows.

## 11. Protected Areas

No A3 tuning changes were made to:

- AI denoise / AI frontend
- Air A2-F / hidden Air-linked De-Esser
- Special FX sound design
- Space/Reverb/Delay/Width algorithms or tuning
- Limiter/clipper tuning
- EQ/Comp/Tape/Air parameter IDs or ranges
- UI visual design
- Presets
- sealed V1 / OBS / VST2 / Windows

`Source/PluginProcessor.cpp` was changed only to restore the existing A2-E global mute output-silence contract after the stronger A3 color path.

## 12. Known Listening Risks

- Main EQ now has broader, more passive-feeling curves; user should confirm the top shelf feels natural on bright voices.
- Main Comp now adds small density; user should check that it feels like polish rather than extra thickness on already-compressed vocals.
- Tape color now has more asymmetric harmonic character; user should check high Drive on dense music for too much grain.
- Listening package baseline is `target modules off`, not a frozen pre-A3 binary render.
- Plugin Doctor GUI was available but not reliably automatable for exported reference curves in this pass.

# Super Vox V2 A2-E Music De-Ess + Mute UI Report

## 1. Files Changed

- `Source/AI/AiFrontend.cpp`
- `Source/PluginEditor.h`
- `Source/PluginEditor.cpp`
- `CMakeLists.txt`
- `Tools/v2_a2e_music_deess_mute_ui_probe.cpp`
- `Tools/v2_a2d_music_ai_probe.cpp`
- `Docs/V2/V2_A2E_MUSIC_DEESS_MUTE_UI_REPORT.md`

## 2. Music AI De-Ess 2-5 Percent Adjustment

Music/Natural AI split-band de-ess was made subtly stronger without adding any high-frequency EQ boost. The Natural profile max de-ess ceiling is now `14.05 dB`, which is about a 4 percent increase over the prior `13.5 dB` ceiling.

Measured A2-E result:

- `music_sibilance_band_delta_db=-0.5939`
- `music_sibilance_full_delta_db=-0.0576`
- `music_air_outside_sibilance_delta_db=-0.1852`
- `clean_music_air_delta_db=-0.0797`
- `clean_music_voice_delta_db=-0.0057`
- `music_deess_pass=1`

## 3. Music Low-Latency De-Esser Adjustment

Low-latency de-ess was made slightly stronger and more event-sensitive while preserving nearby high-air content. The low-latency max de-ess ceiling is now `4.60 dB`, up from `4.0 dB`, with earlier ratio/band event starts for fast sibilance reaction.

Measured A2-E result:

- `low_latency_sibilance_band_delta_db=-0.3297`
- `low_latency_full_delta_db=-0.0337`
- `low_latency_air_outside_delta_db=-0.3598`
- `low_latency_deess_pass=1`

## 4. Global Mute UI Placement And Binding

Added a compact `MUTE` toggle on the main view, placed between the bottom input/output cards beneath the GO area. It is named `GLOBAL_MUTE_BUTTON`, uses the existing button look-and-feel, shows red active state, and is bound with a `ButtonAttachment` to `GLOBAL_INPUT_MUTE`.

UI probe result:

- `mute_button_exists=1`
- `mute_button_text_ok=1`
- `button_muted_value=1.0000`
- `button_unmuted_value=0.0000`
- `mute_ui_pass=1`

## 5. Mute Behavior Validation

Global mute continues to silence audio output while keeping input metering alive and restoring audio after unmute.

Measured A2-E result:

- `unmuted_out_rms=0.1145`
- `unmuted_in_meter_db=-21.2964`
- `muted_out_rms=0.0000`
- `muted_in_meter_db=-21.2964`
- `muted_out_meter_db=-90.0000`
- `restored_out_rms=0.0882`
- `mute_audio_pass=1`

## 6. Probe Results

Primary A2-E probe:

- `SuperVoxV2A2EMusicDeEssMuteUiProbe`: PASS
- `streamer_clean_pass=1`
- `streamer_noisy_pass=1`
- `low_buffer_safe=1`

Streamer preservation additions:

- Clean streamer voice delta: `-0.0550 dB`
- Clean streamer body delta: `-0.0543 dB`
- Clean streamer mid delta: `-0.0575 dB`
- Clean streamer air delta: `-0.1141 dB`
- Noisy streamer noise delta: `-4.8294 dB`
- Noisy streamer body delta: `-0.0554 dB`
- Streamer reduction jump: `0.0603 dB`

Regression probes:

- `SuperVoxV2A2DMusicAiProbe`: PASS
- `SuperVoxV2A2AiDenoiseProbe`: PASS
- `SuperVoxV2A2CAiAutoMuteProbe`: PASS
- `SuperVoxV2A1ArchitectureProbe`: PASS

## 7. Build Result

Command:

```sh
make -C Builds/Mac -j8
```

Result: PASS, exit code 0.

The build produced Standalone, AU, and VST3 artefacts. The build log included existing ad-hoc signature replacement messages for plugin bundles, but the target completed successfully.

## 8. AU Validation Result

Command:

```sh
auval -v aufx SVox SuAu
```

Result: PASS. The output ended with:

```text
AU VALIDATION SUCCEEDED.
```

## 9. Low Buffer Result

- `SuperVoxLowBufferProbe`: PASS, exit code 0.
- `SuperVoxLowBufferRealtimeStressProbe`: PASS.
- Stress coverage included block sizes `32`, `64`, `128`, `256`, and `512`.
- A2-E probe also verified finite low-buffer rendering for `32`, `64`, and `128`.

## 10. Special FX Sound Not Touched

A2-E did not tune or redesign Special FX sound behavior. Telephone, Robot, Electric, Monster, and Minion sound design were left outside this patch.

## 11. Air/EQ/Tube/Comp/Space/Limiter Not Touched And Remaining Listening Risks

Air, EQ, Tube, Comp, Space, and Limiter module tuning was not changed for A2-E. Streamer clean-input Air preservation is implemented by reducing unnecessary AI suppression when noise confidence is low; it does not add Air boost or high-frequency EQ boost.

Known listening risks for user review:

- Music de-ess is intentionally slightly stronger, so very bright consonants may feel a little smoother than A2-D.
- Low-latency de-ess now reacts faster, so edge cases with very bright cymbal-like vocal noise should be checked by ear.
- Streamer noisy input keeps stronger denoise behavior; the clean/noisy balance still needs user listening approval on real source material.

No final listening approval is claimed here.

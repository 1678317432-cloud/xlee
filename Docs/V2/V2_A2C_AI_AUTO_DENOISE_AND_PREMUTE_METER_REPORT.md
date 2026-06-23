# Super Vox V2 A2-C - AI Auto Denoise + Transient Preservation + Pre-Mute Meter Report

Date: 2026-06-22
Branch: `supervox-v2-dev`

## Scope

A2-C continued from A2/A2-B and focused only on:

- AI frontend auto denoise recognition/control.
- Stronger transient and phrase-tail preservation during AI cleanup.
- Global input mute meter behavior, so IN still reflects physical input while muted.
- Probe coverage for auto denoise, transient preservation, mute/meter behavior, and low-buffer safety.

V1 sealed release, OBS/VST2/Windows work, UI visual design, Special FX sound, and downstream Air/EQ/Tube/Comp/Space/Limiter tuning were not intentionally changed in A2-C.

## Files Modified In A2-C

- `Source/AI/AiFrontend.cpp`
- `Source/AI/AiFrontend.h`
- `Source/PluginProcessor.cpp`
- `Source/PluginProcessor.h`
- `Tools/v2_a2c_ai_auto_mute_probe.cpp`
- `Tools/v2_a2_ai_denoise_probe.cpp`
- `CMakeLists.txt`
- `Docs/V2/V2_A2C_AI_AUTO_DENOISE_AND_PREMUTE_METER_REPORT.md`

The working tree also still contains earlier A1/A2/A2-B V2 changes and untracked V2 assets/probes from prior steps.

## AI Auto Denoise Changes

`AiFrontend` now keeps a smoothed `autoDenoiseAmount` state derived from V2 hook confidence, absolute room-noise evidence, relative noise-above-floor evidence, and profile-specific noise potential.

Streamer/non-natural profiles now:

- Gate auto denoise with absolute room-noise level, so very clean post-tail regions are not over-reduced.
- Rise quickly when sustained noisy-room evidence appears.
- Fall quickly when noise evidence disappears, avoiding stale denoise after a voice tail.
- Apply deeper cleanup only when auto denoise is high.

Music/Natural now:

- Keeps the conservative clean-music path close to dry.
- Allows stronger extreme-noise cleanup through spectral floor and non-vocal reduction changes.
- Keeps onset/tail/breath protection active before applying non-vocal cleanup.

## Transient Preservation Changes

The AI frontend now gives stronger protection to blocks with transient evidence, especially in Streamer profile. Detail-gain recovery is faster on transient blocks, and cleanup restore time is shortened for non-natural transient content.

The transient classifier was also tightened so steady high-frequency room noise is not automatically treated as protected transient content. Protection now requires speech, motion, breath, strong level, or sufficient voice-presence evidence.

## Pre-Mute IN Meter Fix

`SuperVoxAudioProcessor::processBlock()` now captures the input meter before applying global input mute. This preserves the existing mute behavior for audio output while letting the IN meter display the physical incoming signal.

Global mute gain remains smoothed and does not change IN/OUT trim parameters. OUT meter goes silent while muted.

## Probe Updates

Added `SuperVoxV2A2CAiAutoMuteProbe` via `Tools/v2_a2c_ai_auto_mute_probe.cpp`.

The A2-C probe checks:

- Clean Streamer post-tail noise is not over-reduced.
- Noisy Streamer post-tail noise is reduced more strongly than clean Streamer.
- Streamer voice, onset, and tail remain preserved.
- Extreme Music noise is reduced while onset, tail, and crest are preserved.
- Segment-internal reduction jumps stay stable.
- 32/64/128 sample AI processing remains finite.
- Global input mute silences output, leaves IN meter active, leaves OUT meter silent, restores output, and does not mutate IN/OUT gain values.

Updated `SuperVoxV2A2AiDenoiseProbe` to use the same segment-internal jump metric. This avoids treating intentional transitions between voice protection and room-noise cleanup as pumping while still catching unstable within-segment gain motion.

## Verification Results

### A2-C Auto Denoise / Transient / Mute Probe

Command:

```sh
Builds/Mac/SuperVoxV2A2CAiAutoMuteProbe
```

Result:

```text
clean_streamer_noise_delta_db=-1.9197
noisy_streamer_noise_delta_db=-4.7330
clean_streamer_voice_delta_db=-0.0658
noisy_streamer_voice_delta_db=-0.0707
streamer_onset_delta_db=-0.2953
streamer_tail_delta_db=-0.1517
streamer_reduction_jump_db=0.2763
clean_music_delta_db=-0.0145
extreme_music_noise_delta_db=-2.8090
extreme_music_onset_delta_db=-0.0413
extreme_music_tail_delta_db=-0.1098
extreme_music_crest_delta_db=-0.0015
music_reduction_jump_db=0.0836
low_buffer_safe=1
unmuted_out_rms=0.1133
unmuted_in_meter_db=-21.2964
muted_out_rms=0.0000
muted_in_meter_db=-21.2964
muted_out_meter_db=-90.0000
restored_out_rms=0.0756
auto_denoise_pass=1
transient_pass=1
mute_meter_pass=1
v2_a2c_ai_auto_mute_probe=PASS
```

### A2 AI Denoise Regression Probe

Command:

```sh
Builds/Mac/SuperVoxV2A2AiDenoiseProbe
```

Result:

```text
streamer_noise_delta_db=-8.0836
streamer_voice_delta_db=-0.0515
streamer_high_delta_db=-0.1015
streamer_reduction_jump_db=0.2418
music_noise_delta_db=-3.3977
music_voice_delta_db=-0.0465
music_high_delta_db=-0.1834
music_crest_delta_db=-0.0202
music_reduction_jump_db=0.0686
clean_music_delta_db=-0.0141
clean_high_delta_db=-0.0189
low_buffer_safe=1
v2_a2_ai_denoise_probe=PASS
```

### Low Buffer

Commands:

```sh
Builds/Mac/SuperVoxLowBufferProbe
Builds/Mac/SuperVoxLowBufferRealtimeStressProbe
```

Result:

- `SuperVoxLowBufferProbe`: exit code 0.
- `SuperVoxLowBufferRealtimeStressProbe`: `low_buffer_realtime_stress_probe=PASS`.
- Realtime stress covered block sizes 32/64/128/256/512 across streamer, music, one-sided mic, noisy music, extreme music, and breath-gap scenarios with `nonfinite=0`.

### Build

Command:

```sh
make -C Builds/Mac -j8
```

Result:

- Exit code 0.
- Built `SuperVox_Standalone`, `SuperVox_AU`, and `SuperVox_VST3`.
- Existing JUCE/UI precision/deprecation warnings remain.
- Build emitted a transient ad-hoc codesign/resource-attribute warning for AU/VST3, but targets completed and installed.

### AU Validation

Command:

```sh
auval -v aufx SVox SuAu
```

Result:

```text
AU VALIDATION SUCCEEDED.
```

## Known Listening Risks

- Auto denoise is still an internal heuristic frontend, not a trained external RNNoise/deep denoise model.
- Very noisy rooms now receive stronger post-tail cleanup; this should be watched for musical ambience loss on real vocals with intentional room/reverb printed into the source.
- Transient preservation is intentionally stronger than A2; if a source has harsh clicks or mouth noise, those may be less suppressed than steady background noise.
- The meter fix changes observation order only: IN meter is pre-mute, but muted audio output remains silent.

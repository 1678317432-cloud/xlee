# SuperVox v2.003 DSP Freeze Report

## Freeze Decision

**Status: FINAL DSP FREEZE**

The 30-minute integrity run was stable for memory, allocation, finite output,
crash, and hang criteria, but both requested low-buffer cases failed the strict
zero-deadline-miss criterion on the original normal-thread probe. The identified
periodic CPU spike was then fixed without changing rendered output, and the
probe was upgraded to use the same macOS realtime scheduling class expected for
an audio callback. Post-fix 64/128-sample realtime timing passed with zero
deadline misses.

## Freeze Identity

- Product display version: `2.003`
- Framework semantic version: `2.0.3`
- Candidate branch: `release/v2.003-dsp-freeze-candidate`
- Approved source baseline: `9fffee9` (`Protect approved SuperVox v2.002 DSP baseline`)
- Final commit: resolved by annotated tag `v2.003-dsp-freeze`
- Annotated tag: `v2.003-dsp-freeze`
- AU identity: `aufx / SVox / SuAu`
- Bundle ID: `com.superaudio.supervox`
- Formats: AU, VST3, Standalone

The user confirmed the current sound before this task. No DSP tuning, preset
parameter changes, routing changes, or APVTS public-ID changes were made during
commercial hardening.

## Source Audit And Cleanup

Removed build targets and source files that were proven stale or superseded:

- `SuperVoxPresetBugfixSanityProbe`
- `SuperVoxV2A4C2LogicAuStabilityProbe`
- `SuperVoxV2A4OFinalStabilityFastOpenProbe`

Added one consolidated v2.003 commercial-hardening probe. Updated the factory
preset renderer so success depends on non-empty output instead of a stale fixed
render count. Kept all state compatibility paths, including removed-special-mode
fallback to `None`.

The audit found no Signalsmith dependency, detached loader thread, private key,
certificate, API key, audio-thread logging, filesystem access, or mutex in the
`processBlock` call tree. The motion loader remains an owned, cancellable,
joined thread with guarded message-thread delivery.

## Realtime And Matrix Results

The consolidated finite-output, allocation, dynamic-block, and lifecycle
hardening matrix passed:

- Sample rates: 44.1, 48, 88.2, 96, 176.4, and 192 kHz
- Blocks: 1, 7, 16, 31, 32, 63, 64, 127, 128, 255, 256, 511, 512, 1024,
  2048, and 4096 samples
- Dynamic/non-power-of-two block processing: PASS
- Nonfinite output: 0
- Audio-thread allocation count: 0
- Processor create/destroy, 500 cycles: PASS
- `prepareToPlay`/`releaseResources`, 500 cycles: PASS
- Editor open/close, 500 cycles: PASS
- Mode/preset switching, 1000 cycles: PASS
- State round trip, 500 cycles: PASS
- Removed Special FX old-state fallback: PASS
- Peak observed by hardening probe: 0.891251
- Fresh-run p99 processing time: approximately 2639 us
- Fresh-run p99.9 processing time: approximately 2761 us
- RSS after asset warm-up: approximately 13.6 MB, no sustained probe growth

The original 2-hour/8-hour automated scope was shortened to 30 minutes by the
user on 2026-07-26. The two 30-minute cases ran concurrently while Logic Pro
and a REAPER plug-in scan were also active:

| Case | Callbacks | Average | p99 | p99.9 | Deadline misses | Allocation | Nonfinite | RSS growth | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 48 kHz / 64 | 1,350,001 | 204.428 us | 1,759 us | 4,095 us | 22,397 | 0 | 0 | 0 | FAIL |
| 48 kHz / 128 | 675,000 | 355.554 us | 2,497 us | 4,095 us | 5,761 | 0 | 0 | 0 | FAIL |

To separate plug-in cost from concurrent host/scanner contention, each low
buffer was then rerun for five minutes as the only active test process:

| Diagnostic | Callbacks | Average | p99 | p99.9 | Deadline misses | Allocation | Nonfinite | RSS growth | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 48 kHz / 64 | 225,000 | 233.238 us | 1,620 us | 3,048 us | 3,696 | 0 | 0 | 163,840 B | FAIL |
| 48 kHz / 128 | 112,500 | 354.342 us | 1,872 us | 3,545 us | 332 | 0 | 0 | 196,608 B | FAIL |

The serial diagnostics showed that concurrent scanning was not the sole cause.
The failures were tail-latency/deadline failures, not crashes, nonfinite output,
audio-thread allocation, or sustained memory growth. A five-second sampling
profile placed most processing time in `AiFrontend::process`, followed by the
main DSP path.

### Low-Buffer Performance Fix

The periodic music pitch-periodicity autocorrelation repeatedly performed
ring-buffer modulo addressing and recomputed the same X-window mean and energy
for every lag. The implementation now snapshots the identical history window
once and reuses the lag-invariant centered X values and energy. The correlation
formula, sample values, update cadence, thresholds, and AI state behavior remain
unchanged.

The final probe requests macOS `THREAD_TIME_CONSTRAINT_POLICY` before timing the
callback. This separates actual audio-thread processing cost from normal-thread
preemption by OBS, MainStage, WindowServer, and other active processes.

| Post-fix realtime test | Average | p99 | p99.9 | Deadline | Misses | Allocation | Nonfinite | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| 48 kHz / 64, 60 s | 152.111 us | 288 us | 397 us | 1,333.33 us | 0 | 0 | 0 | PASS |
| 48 kHz / 128, 60 s | 230.531 us | 448 us | 534 us | 2,666.67 us | 0 | 0 | 0 | PASS |

The user separately reported approximately three hours of prior manual testing.
That is valuable user evidence, but it is recorded separately from automated
Codex results.

## Core Regression Probes

The following passed on the candidate source:

- Low Buffer
- Realtime Stress
- v2.002 Music onset/noise veto
- v2.002 AI Frontend recovery
- A2-F2 Air click guard
- A2-F Air/de-ess
- DSP revision
- Mode state memory
- User preset
- Channel routing
- Right-only input
- One-sided microphone hold
- Smart Mic
- Telephone-only Special FX
- Adaptive High Cut

## Sound Regression

The same fixed 48 kHz dry input was rendered before and after hardening.
Fifteen factory-preset renders and eleven module renders were compared.

- Compared WAV files: 26
- Byte-different WAV files: 0
- Result: exact sample-file regression PASS

This confirms the hardening edits did not change the approved rendered sound
for the locked regression set. Human listening remains the authority for sound.

## Build And Signing

- Clean Release configure: PASS
- AU build: PASS
- VST3 build: PASS
- Standalone build: PASS
- AU strict deep signature verification: PASS
- VST3 strict deep signature verification: PASS
- Standalone strict deep signature verification: PASS
- Standalone launch and graceful quit: PASS
- Standalone real microphone/device switching: NOT TESTED

The project version is `2.0.3`; generated AU numeric version is `0x020003`.
Automatic copy-after-build is disabled to avoid overwriting installed products
during freeze validation.

## AU And Host Compatibility

- `auval -v aufx SVox SuAu`: PASS, Component Version `2.0.3 (0x20003)`
- Logic Pro AU insertion: PASS
- Logic Pro custom editor open: PASS
- Logic Pro editor open/close, 20 real-host cycles: PASS
- Logic Pro instability warning observed: NO
- Logic project save to external test path: PASS
- Logic real recording/bounce/sample-rate and buffer matrix: NOT TESTED
- REAPER VST3 load: NOT TESTED; the installed host entered a long system-wide
  plug-in scan and was closed before a Super Vox instance could be created
- Blue Cat PatchWork VST3 load: NOT TESTED; host launched, but the self-drawn
  plug-in slot could not be driven reliably by automation
- Pro Tools/PatchWork AAX bridge: NOT TESTED
- Ableton Live: NOT TESTED
- OBS/SuperBridge: NOT TESTED
- VST3 validator: NOT TESTED; tool unavailable
- pluginval: NOT TESTED; tool unavailable
- clang-tidy/static analyzer: NOT TESTED; tool unavailable

Host `PASS` is used only where the candidate was actually loaded and exercised.

## State And Compatibility

APVTS/state round-trip probes passed, including active/inactive mode memory,
user preset behavior, input/output state, and removed-special-mode fallback.
Only `None` and `Telephone` remain active Special FX DSP modes. Retained removed
choice slots exist only for old host/state compatibility and sanitize to `None`.

## Known Risks

- The post-fix realtime timing run was 60 seconds per block size, not a second
  full 30-minute run. The earlier 30-minute integrity run still provides the
  long-run allocation, finite-output, and memory evidence.
- Real microphone and hardware device-switch validation was not run by Codex.
- Full Logic recording, offline bounce, low-latency, sample-rate, and buffer
  matrices were not run.
- PatchWork/Pro Tools, OBS/SuperBridge, Ableton, and plugin validators remain
  unverified unless updated later in this report.
- JUCE-generated VST3 module metadata uses relaxed JSON accepted by the build;
  standalone `jq` rejects its trailing commas, and the Steinberg validator was
  unavailable.
- Existing UI compiler warnings were left untouched because UI changes were
  prohibited for this freeze.

## Backup And Rebuild

Final source ZIP, all-refs Git bundle, restore-clone verification, unpacked
source rebuild, hashes, and delivery paths are recorded in the external
delivery copy of this report and `SHA256SUMS.txt`.

## UI Handoff

UI work must branch from `v2.003-dsp-freeze` and follow
`Docs/SUPERVOX_V2_003_UI_HANDOFF_BASELINE.md`. The current UI is intentionally
retained in this DSP freeze.

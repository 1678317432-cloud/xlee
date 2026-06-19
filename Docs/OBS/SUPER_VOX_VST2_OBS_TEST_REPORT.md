# Super Vox VST2 OBS Test Report

Date: 2026-06-14

## Result

VST2 build did not succeed because the current local environment is missing the legacy Steinberg VST2 SDK headers required by JUCE:

- `pluginterfaces/vst2.x/aeffect.h`
- `pluginterfaces/vst2.x/aeffectx.h`

No DSP, AI, tone, UI, preset, GO, Space, Delay, Reverb, Air, EQ, compression, tape, glue, or limiter code was changed for this task.

## Project Inspection

Current CMake formats:

- Standalone
- VST3
- AU on macOS

Relevant CMake location:

- `CMakeLists.txt`

Current build artifacts:

- `Builds/Mac/SuperVox_artefacts/Standalone/Super Vox.app`
- `Builds/Mac/SuperVox_artefacts/VST3/Super Vox.vst3`
- `Builds/Mac/SuperVox_artefacts/AU/Super Vox.component`

JUCE includes the VST2 wrapper source:

- `juce_audio_plugin_client_VST2.cpp`
- `juce_audio_plugin_client_VST2.mm`

But JUCE's VST2 wrapper explicitly requires the legacy VST2 SDK headers in the include path.

## VST2 Blocker

Searched for VST2 SDK headers:

- `aeffect.h`
- `aeffectx.h`
- `vstfxstore.h`

Result:

- Not found in the project
- Not found in the local JUCE tree
- Not found under `/Users/warsx` during the search

Exact blocker:

The build cannot legally or technically produce a VST2 binary until a legacy VST2 SDK header folder is supplied. JUCE expects the folder layout to include:

```text
pluginterfaces/vst2.x/aeffect.h
pluginterfaces/vst2.x/aeffectx.h
```

JUCE notes that these headers were available in `vstsdk3610_11_06_2018_build_37` or older compatible SDK/JUCE distributions, and that VST2 distribution requires an appropriate Steinberg VST2 license.

## Files Changed

No production build files were changed to enable VST2, because enabling `VST` without the SDK would leave the project in a known failing build state.

Report file created:

- `Docs/OBS/SUPER_VOX_VST2_OBS_TEST_REPORT.md`

## VST2 Output Path

No VST2 plugin was generated.

Expected output path after the SDK blocker is resolved:

- `Builds/Mac/SuperVox_artefacts/VST/Super Vox.vst`

Recommended OBS-detectable install path:

- `~/Library/Audio/Plug-Ins/VST/Super Vox.vst`

Optional system-wide path:

- `/Library/Audio/Plug-Ins/VST/Super Vox.vst`

## OBS Availability

OBS is installed:

- `/Applications/OBS.app`

OBS version:

- `OBS Studio - 31.0.1`

OBS loading test was not run because there is no Super Vox VST2 artifact to load yet.

## OBS Test Steps Once VST2 Exists

1. Copy `Super Vox.vst` to `~/Library/Audio/Plug-Ins/VST/`.
2. Open OBS.
3. Add or select an `Audio Input Capture` microphone source.
4. Open `Filters`.
5. Add `VST 2.x Plug-in`.
6. Select `Super Vox`.
7. Confirm audio passes through.
8. Confirm Super Vox processing works.
9. Confirm bypass/parameter changes work if exposed by OBS.
10. Confirm no crash during live monitoring.

## Mic / Channel Routing Result

Existing channel-routing probe passed.

Measured results:

```text
mono_layout_physical_left_dry      L/R RMS diff 0.0000 dB
mono_layout_physical_right_dry     L/R RMS diff 0.0000 dB
stereo_layout_left_only_dry        L/R RMS diff 0.0000 dB
stereo_layout_right_only_dry       L/R RMS diff 0.0000 dB
stereo_layout_right_only_space     L/R RMS diff 0.2411 dB
stereo_layout_right_only_wide      L/R RMS diff 0.0000 dB
stereo_layout_true_stereo_dry      L/R RMS diff 2.2182 dB, correlation -0.0005
channel_routing_probe              PASS
```

Interpretation:

- Mono mic to stereo output centers correctly.
- Left-only stereo mic input centers correctly.
- Right-only stereo mic input centers correctly.
- Space remains stereo.
- True stereo input is preserved and not collapsed to mono.
- No non-finite samples were produced.

## CPU / Low-Buffer Result

`SuperVoxLowBufferProbe` passed for:

- 32 samples
- 64 samples
- 128 samples
- 256 samples
- 512 samples

No non-finite samples were produced in the tested states.

Approximate realtime load range from the synthetic probe:

- Minimum processing: about 2.35 percent to 3.07 percent
- Normal: about 10.94 percent to 12.15 percent
- Beast AI bypass: about 10.23 percent to 11.54 percent

This is a synthetic offline probe, not an OBS CPU meter reading.

## Latency Result

`auval` reports the AU latency property successfully.

The current processor sets reported latency from the AI frontend path and uses zero latency in Beast / low-latency mode.

OBS-specific VST2 latency reporting could not be validated because no VST2 artifact exists yet.

## AU / VST3 Regression

Existing formats still build:

- Standalone: PASS
- VST3: PASS
- AU: PASS

`auval -v aufx SVox SuAu`:

- PASS
- Explicit channel capabilities include `[1,1]`, `[1,2]`, `[2,2]`
- AU render tests pass

## Silence Check

The low-buffer probe produced:

- No non-finite samples
- No instability across tested block sizes

A dedicated VST2 silence test could not be run because no VST2 artifact exists yet.

## Next Recommended Step

Provide a licensed legacy VST2 SDK include folder containing:

```text
pluginterfaces/vst2.x/aeffect.h
pluginterfaces/vst2.x/aeffectx.h
```

Then update CMake with an opt-in VST2 build flag, for example:

```cmake
option(SUPER_VOX_BUILD_VST2 "Build legacy VST2 for OBS testing." OFF)
set(SUPER_VOX_FORMATS Standalone VST3)
if (SUPER_VOX_BUILD_VST2)
    list(APPEND SUPER_VOX_FORMATS VST)
endif()
```

Configure with the VST2 SDK include path, build, then copy the generated `.vst` bundle to:

```text
~/Library/Audio/Plug-Ins/VST/
```

Do not start OBS Native Filter development until the main Super Vox product is stable.

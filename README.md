# Super Vox v2.003 DSP Freeze

Super Vox is a real-time vocal processor by Super Audio. This source baseline
contains the user-approved v2.003 DSP, Streamer and Music workflows, Telephone
special effect, AU, VST3, and Standalone targets.

## Frozen Contract

- Product name: Super Vox
- Display version: 2.003
- Semantic version: 2.0.3
- Bundle ID: `com.superaudio.supervox`
- AU manufacturer/subtype: `SuAu` / `SVox`
- Public APVTS parameter IDs and state compatibility are frozen.
- Telephone is the only active special effect. Removed legacy effect states
  safely restore to None.

Future UI work must branch from the annotated tag `v2.003-dsp-freeze` and must
not change DSP, presets, plugin identity, public parameter IDs, or state format.

## Build

See `BUILD_REPRODUCE.md`. JUCE 8.0.8 may be supplied with
`-DJUCE_DIR=/absolute/path/to/JUCE` or placed at `External/JUCE`.

## Validation

The freeze source includes offline DSP, low-buffer, dynamic-block, lifecycle,
state, and compatibility probes under `Tools/`. Host results and any untested
items are recorded in `Docs/SuperVox_v2.003_DSP_Freeze_Report.md`.

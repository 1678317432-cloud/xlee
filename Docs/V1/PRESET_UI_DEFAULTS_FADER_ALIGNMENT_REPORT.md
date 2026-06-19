# Super Vox V1 Preset UI Defaults Fader Alignment Report

Date: 2026-06-19

## 1. Preset Text Size Change

The closed preset selector now uses a preset-specific font path keyed by the `PRESET_SELECTOR` component name.

- Previous preset selector font path: shared combo font, about `height * 0.335`
- New preset selector font path: about `height * 0.370`
- Mode selector uses the original shared combo font and unchanged bounds.

## 2. Dropdown Size/Text Change

Preset popup rows are slightly larger.

- Preset popup minimum width: `box width + 34 px`
- Preset popup standard item height: `combo label height + 4 px`
- Popup primary font: `12.8 -> 13.8`
- Popup secondary/detail font: `10.7 -> 11.5`

No dropdown redesign was added.

## 3. Mode Switch Box Unchanged Confirmation

Mode switch bounds/layout were not changed. The `resized()` mode-row sizing and four-column layout are unchanged.

## 4. Default Startup State Implementation

Fresh instances now default to:

- Language: Chinese
- Mode: Streamer
- Selected preset: first Streamer preset

Implementation:

- `LANGUAGE_CN` APVTS default changed from `false` to `true`.
- `MODE_SELECT` remains default `0` / Streamer.
- `PRESET_SELECT` remains default `0` / first preset.
- Processor construction still applies Streamer preset slot 0 on fresh construction.

## 5. Preset Recall Safety Note

Host/session recall is not force-overridden. `setStateInformation()` still replaces the APVTS state from the host and then syncs mode memory from that restored state.

Updated `SuperVoxModeStateMemoryProbe` verifies:

- fresh Streamer slot 0
- fresh Chinese language default
- Music/Streamer mode state memory
- host-restored Music state
- host-restored language value

## 6. IN/OUT Fader Zero Alignment Root Cause

The meter thumb used the slider's real `-60 dB..+12 dB` linear value-to-position mapping, but meter tick marks were drawn by equal ordinal spacing across the 8 labels. That put the `0 dB` tick slightly to the right of the actual `0 dB` fader thumb position.

## 7. IN/OUT Fader Zero Alignment Fix

Both IN and OUT now use the same trim mapping:

`norm = (dB + 60) / 72`

Special case:

`-inf` maps to the left edge / `-60 dB`.

The same mapping is used for:

- fader thumb center
- meter tick positions

Gain range and DSP gain behavior were not changed.

## 8. Build Result

`make -C Builds/Mac -j8`: PASS

## 9. AU Validation Result

`auval -v aufx SVox SuAu`: PASS

Observed:

- `Language CN` default is `On`
- `Category` default is `Streamer Mode`
- `Preset` default is `Slot 1`
- `IN Gain` default is `0.0`
- `OUT Gain` default is `0.0`
- `AU VALIDATION SUCCEEDED.`

## 10. Manual Validation Result

- Standalone open/no-immediate-crash check: PASS
- Fresh/default state probe: PASS
- Preset bugfix sanity probe: PASS
- Zero-lag preset probe: PASS
- Fader alignment validated by code inspection: IN/OUT thumb and 0 dB tick use the same `trimDbToFaderNorm` mapping.

## 11. Preset Names

No preset names were changed in this pass.

## 12. Forbidden/Unrelated Change Audit

No changes were made to:

- DSP algorithms
- AI frontend
- routing
- APVTS parameter IDs
- APVTS parameter ranges
- preset audio values
- GO / Motion / Phase3 visual design

`Source/Parameters/SuperVoxParameters.cpp` was changed only for the required fresh default language state.

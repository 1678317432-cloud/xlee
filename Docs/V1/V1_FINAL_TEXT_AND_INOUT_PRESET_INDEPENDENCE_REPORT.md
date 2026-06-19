# Super Vox V1 Final Text And IN/OUT Preset Independence Report

## 1. Top Mode/Preset Text Size

- Original: `jlimit(13.0f, 15.8f, height * 0.390f)` for `MODE_SELECTOR` / `PRESET_SELECTOR`.
- Previous correction: `jlimit(15.4f, 17.6f, height * 0.430f)` was still visually too small.
- Final: `jlimit(18.2f, 21.6f, height * 0.550f)` for `MODE_SELECTOR` / `PRESET_SELECTOR`.
- Final correction: removed the temporary self-drawn overlay text and returned to the original JUCE ComboBox label text layer.
- The original JUCE Label is now created with a high minimum horizontal scale, and its closed-text bounds keep only the arrow reserve instead of losing a full button-height of width.

## 2. Top Mode/Preset Text Color

- Original ComboBox text: `text().withAlpha(0.99f)`.
- Final top selector text: `juce::Colours::white.withAlpha(1.0f)` on the original closed ComboBox label.
- `textWhenEditingColourId` is also set to white alpha 1.0 for the two top selectors.
- This follows JUCE ComboBox's native label path: `ComboBox::textColourId` drives the internal display label, with no extra overlay text.
- Final seal brightness pass: `drawLabel()` now detects labels owned by `MODE_SELECTOR` / `PRESET_SELECTOR` and draws those closed-selector labels at white alpha 1.0 instead of the generic non-value label alpha 0.72, with a subtle dark text offset for contrast.
- No selector box size, bounds, or top row layout was changed for this brightness pass.

## 3. Boxes And Layout

- Mode selector bounds unchanged.
- Preset selector bounds unchanged.
- Top row layout unchanged.
- EN/CN toggle unchanged.
- Dropdown structure unchanged.

## 4. IN/OUT Parameter IDs Found

- Input: `supervox::params::INPUT_GAIN_DB`, APVTS ID `INPUT_GAIN_DB`, display name `IN Gain`.
- Output: `supervox::params::OUTPUT_GAIN_DB`, APVTS ID `OUTPUT_GAIN_DB`, display name `OUT Gain`.
- Range unchanged: `-60.0 dB` to `+12.0 dB`, default `0.0 dB`.

## 5. Preset Apply Root Cause

- Factory preset application wrote `INPUT_GAIN_DB` and `OUTPUT_GAIN_DB` from preset snapshots.
- User preset load replaced the whole APVTS state, including old/custom preset IN/OUT values.
- Mode restore could replace the whole cached mode state, including IN/OUT values from the previous mode snapshot.

## 6. IN/OUT Preset-Independence Fix

- Factory preset apply now skips `INPUT_GAIN_DB` and `OUTPUT_GAIN_DB`.
- User preset load captures current IN/OUT before APVTS replace and restores them immediately after.
- Mode restore captures current IN/OUT before cached/default mode state restore and restores them immediately after.
- Host/session `setStateInformation` still restores the saved APVTS state, including IN/OUT.

## 7. State Save/Restore Behavior

- IN/OUT remain APVTS parameters.
- IN/OUT remain saved in plugin/host state.
- IN/OUT remain restored from host/session state.
- IN/OUT are ignored only when applying presets or user preset recall.

## 8. Validation

- `SuperVoxUserPresetProbe`: PASS.
- `SuperVoxModeStateMemoryProbe`: PASS.
- Standalone opens and exposes top Mode/Preset selectors and IN/OUT controls.

## 9. Build Result

- `make -C Builds/Mac -j8`: PASS.
- Existing project/JUCE warnings remain; no new build failure.

## 10. AU Validation Result

- `auval -v aufx SVox SuAu`: PASS.
- `AU VALIDATION SUCCEEDED` appeared.

## 11. Preset Names

- No preset names changed in this pass.

## 12. Forbidden Scope Audit

- No DSP tuning changed.
- No routing changed.
- No APVTS parameter IDs/ranges changed.
- No preset audio values changed, except IN/OUT are no longer applied from presets.
- No Phase3 motion/GO/background visual files changed.

## 13. V1 Seal Status

READY.

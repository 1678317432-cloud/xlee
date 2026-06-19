# Super Vox Phase4-1 Air Purple3 High-Air + EQ +/-12 Report

## 1. Air implementation location

- `Source/DSP/SuperDSPBase.h`
  - `AirExciterChain`
  - `airHighCutIndex`
  - `airShelfIndex`
  - `resonanceTamerIndex`
  - `airMixSmoothed`
- `Source/DSP/SuperDSPBase.cpp`
  - `SuperDSPBase::prepare`
  - `SuperDSPBase::updateForState`
  - `SuperDSPBase::processAirExciter`

## 2. Air old behavior summary

The Air module was a combined high-frequency processor:

- high-cut filter
- high-shelf lift
- resonance tamer
- shelf-difference wet path
- small nonlinear sheen component

The previous tuning could get aggressive early:

- shelf lower bound around 10.8 kHz
- stronger Air gain scaling
- wet mix up to 0.82
- nonlinear sheen driven harder
- tamer focused around roughly 6.9-8.8 kHz

## 3. Air new behavior summary

The new tuning keeps the same module and parameters but makes the Air lift smoother and more expensive:

- initial shelf moved to 13.8 kHz
- runtime shelf mapping constrained to 12.2-15.8 kHz
- high-cut moved higher and softened
- Air gain curve softened with a `pow(..., 1.22)` mix law
- wet mix ceiling reduced from 0.82 to 0.74
- nonlinear sheen reduced and driven more gently
- Air wet/mix now uses an 18 ms `SmoothedValue`

## 4. Purple3-style / 12k high-air changes

- Main Air shelf emphasis is now 12 kHz and above instead of leaning into 6-9 kHz.
- The shelf is wider/gentler, with less aggressive gain scaling.
- High-frequency extension is kept open while avoiding a narrow presence peak.

## 5. Harshness / sibilance protection

- 6-9 kHz bite was reduced by moving the shelf higher.
- Resonance tamer now sits higher and is less peaky.
- The nonlinear sheen amount was reduced from `0.030 * airMix` to `0.018 * smoothedAirMix`.
- Loud-source fizz risk is reduced by lowering the shelf-difference clamp from `0.42` to `0.36`.
- De-Esser code and settings were not changed.

## 6. EQ gain range old -> new

- `EQ_GAIN`: `-8..+8 dB` -> `-12..+12 dB`
- `EQ1_GAIN`: `-8..+8 dB` -> `-12..+12 dB`
- `EQ2_GAIN`: `-10..+6 dB` -> `-12..+12 dB`
- `EQ3_GAIN`: `-8..+8 dB` -> `-12..+12 dB`
- `EQ4_GAIN`: `-8..+8 dB` -> `-12..+12 dB`
- `EQ5_GAIN`: `-8..+8 dB` -> `-12..+12 dB`

The range is APVTS-defined in `Source/Parameters/SuperVoxParameters.cpp`. No separate UI slider range override was found; the editor uses APVTS slider attachments.

## 7. Parameter compatibility status

- Parameter IDs preserved.
- APVTS IDs preserved.
- Defaults preserved.
- Preset structure preserved.
- Routing preserved.
- EQ ranges are expanded, so existing old values remain valid.
- Host automation range now publishes `-12..+12 dB` for all EQ gain parameters.

## 8. Build result

Command:

```sh
make -C Builds/Mac -j8
```

Result: PASS.

Notes:

- Build completed successfully.
- Existing JUCE / PluginEditor warnings remain.
- AU/VST3 artifacts were regenerated and installed by the build.

## 9. AU validation result

Command:

```sh
auval -v aufx SVox SuAu
```

Result: PASS.

Observed:

- `AU VALIDATION SUCCEEDED.`
- `EQ Gain`, `EQ1 Gain`, `EQ2 Gain`, `EQ3 Gain`, `EQ4 Gain`, and `EQ5 Gain` all publish `Minimum = -12.0` and `Maximum = 12.0`.

## 10. Focused audio check result

Completed:

- Existing module listening render ran successfully.
- Existing DSP probe ran successfully.
- Rendered `supervox_after_air_focus.wav` was finite and did not crash.
- `auval` render tests passed at multiple buffer sizes and sample rates.
- DSP probe silence output remained at the floor (`-240 dB`) for checked states.

Limit:

- The local manifest input used by the render tool is effectively near-silent, so this pass cannot honestly claim subjective Purple3-style listening approval.
- Final Air taste still needs user listening on real vocal material.

Validation artifacts:

- `Docs/DSP/Phase4_1_Renders/`
- `Docs/Phase4/PluginDoctor/dsp_blackbox_probe_results.json`

## 11. Unrelated module audit

Not changed:

- UI / Phase3 visuals / GO / motion / layout
- Space / Reverb / Delay / Width implementation
- Limiter / Clipper behavior
- Tube / Tape behavior
- Compressor behavior
- De-Esser behavior
- AI Frontend
- AGC / Gate
- preset structure
- routing
- parameter IDs
- APVTS IDs
- macro mapping

Source changes only:

- Air DSP tuning and Air wet/mix smoothing
- EQ APVTS gain range
- this report

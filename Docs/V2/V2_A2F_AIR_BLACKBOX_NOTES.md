# Super Vox V2 A2-F Air Blackbox Notes

## 1. Fresh Air Official Manual Findings

Sources:

- https://docs.slatedigital.com/FreshAir/Fresh%20Air.html
- https://support.slatedigital.com/hc/en-us/articles/115010616687-Slate-Digital-Eiosis-User-Manuals

Slate Digital describes Fresh Air as a dynamic high-frequency processor with two conceptual controls:

- Mid Air: increases high-mid frequencies and is intended for presence, especially smooth vocal clarity.
- High Air: increases high and super-high frequencies, bringing detail, brightness, and air forward.
- The Link control matters because the perceived effect comes from the balance of Mid Air and High Air, not from a single static high shelf.
- The manual also notes that the process can raise output level, so level staging and clipping protection matter.

Design implication: SuperVox Air should behave as a one-knob, internally two-zone processor: a controlled Mid-Air presence path plus a stronger High-Air/Super-Air path.

## 2. Plugin Doctor Availability

- PluginDoctor app found at `/Applications/PluginDoctor.app`.
- PluginDoctor AU component found at `/Library/Audio/Plug-Ins/Components/PluginDoctor.component`.
- PluginDoctor VST3 found at `/Library/Audio/Plug-Ins/VST3/PluginDoctor.vst3`.

GUI measurement status: completed. PluginDoctor 2.3.3 was launched, Fresh Air VST3 was loaded, and LinearAnalysis text exports were captured for Mid Air 100, High Air 100, and both controls at 100.

## 3. Fresh Air Availability

- Fresh Air AU component found at `/Library/Audio/Plug-Ins/Components/Fresh Air.component`.
- Fresh Air VST3 found at `/Library/Audio/Plug-Ins/VST3/Slate Digital/Fresh Air.vst3`.
- AU identity from Info.plist: type `aufx`, subtype `FrAr`, manufacturer `SlDg`, name `Slate Digital: Fresh Air`, version `1.1.1`.

## 4. Blackbox Measurement Findings

PluginDoctor 2.3.3 was opened successfully, Fresh Air VST3 was loaded as Plugin #1, and LinearAnalysis text exports were written to:

- `Docs/V2/Measurements/freshairmidair100.txt`
- `Docs/V2/Measurements/freshairhighair100.txt`
- `Docs/V2/Measurements/freshairboth100.txt`

Measured Fresh Air observations from PluginDoctor LinearAnalysis:

- Mid Air 100: smooth lift from the upper presence range into 10k+ air. Approximate exported values: 3k +1.03 dB, 5k +2.33 dB, 10k +3.09 dB, 16k +3.23 dB.
- High Air 100: much more aggressive super-air behavior. Approximate exported values: 5k +6.92 dB, 10k +20.06 dB, 16k +22.42 dB. The 2-3k region shows a deep transition dip in this small-signal PluginDoctor view.
- Mid Air + High Air 100: High Air dominates the top lift while Mid Air raises the forward/presence balance. Approximate exported values: 5k +7.49 dB, 10k +20.29 dB, 16k +22.70 dB.

Absolute high-frequency numbers should be treated as PluginDoctor small-signal linear-analysis observations, not as a listening-approved loudness target. The useful blackbox conclusion is the shape: Mid Air provides a smoother presence-to-air ramp, while High Air supplies the extreme super-air lift.

Current SuperVox RED probe before A2-F tuning showed Air was too weak for the A2-F target:

- Air 100 high-band delta was under 1 dB.
- Air 100 10k+ delta was under 1 dB.
- Sibilance-zone lift was too close to the useful air lift.

This means the upgrade must increase the high-air path substantially while adding event-based hidden de-essing to avoid uncontrolled S/T/SH spikes.

Current SuperVox A2-F probe after the two-zone Air implementation:

- Air 25 high-air delta: +1.1363 dB.
- Air 50 high-air delta: +2.5957 dB.
- Air 75 high-air delta: +4.9953 dB.
- Air 100 high-air delta: +7.7389 dB.
- Air 100 10k+ ultra-air delta: +8.3851 dB.
- Air 50 Mid-Air delta: +0.4770 dB.
- Air 100 Mid-Air delta: +0.7949 dB.
- Air 100 body delta: -0.0912 dB.
- Air 100 low-mid/mid delta: +0.2023 dB.
- Air 100 sibilance-zone delta after hidden de-essing: -2.0048 dB.
- Air-over-sibilance margin: +9.7438 dB.

## 5. What Mid Air Implies For SuperVox

SuperVox needs a smooth presence-air path below the super-air band. It should help vocals move forward and cut through, but it must avoid a narrow 6-9 kHz spike. The target is clear, expensive-sounding forwardness rather than nasalness or harshness.

Implementation direction:

- Use a broad upper-presence/high-mid band.
- Keep the gain smaller than the super-air path.
- Scale it most strongly at medium Air values, then let High-Air dominate near 100.
- Keep body/mids below the presence band effectively unchanged.

## 6. What High Air Implies For SuperVox

SuperVox needs a stronger 10 kHz to 16 kHz+ air path. The user target is more penetrating and obvious than the previous Air. At 100%, some intense "zi" air is acceptable, as long as it is controlled and still musical.

Implementation direction:

- Use a high-pass/shelf super-air extractor rather than a single high shelf on the full signal.
- Add a small nonlinear sheen from the extracted high band for brightness and texture.
- Preserve 10 kHz+ air after hidden de-essing.

## 7. SuperVox Mid-Air / High-Air Balance

One user-facing Air amount remains mapped to two internal zones:

- Low Air: mostly smooth high-air sheen.
- Mid Air: added Mid-Air clarity plus top clarity.
- High Air: stronger super-air and controlled fizz.
- Air 100: intense High-Air/Super-Air with hidden de-esser protection.

## 8. Harshness / Sibilance Control

The hidden Air-linked de-esser must sit after the five Layer 2 modules and before Parallel Sends/Returns. It should only act when Air is raised and a sibilance-band event is detected.

Control rules:

- Split-band attenuation only.
- No broad full-band gain reduction.
- Fast attack and fast release.
- No hold/clamp after an event.
- Preserve consonant attack, vocal front edge, non-sibilant transients, body, and 10 kHz+ air.

## 9. Intentionally Not Copied

- No proprietary Fresh Air code.
- No attempt to duplicate exact internal algorithms.
- No UI clone of Fresh Air's two knobs.
- No simple static high shelf pretending to be Fresh Air.
- No broad compressor or limiter behavior added to Air.

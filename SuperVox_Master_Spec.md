# Super Vox Master Spec

Brand: Super Audio
Product: Super Vox
Definition: AI Live-Streamer Voice Optimizer / AI主播声音优化器
Slogan: One Click. Better Voice.

This file is the source of truth for Super Vox commercial refinement. Before code changes, read this file and `AGENTS.md`.

## Workflow Rules

- Think first, plan second, code third.
- Do not rewrite working systems without an explicit request.
- Keep changes isolated to the requested task.
- Preserve the current sound, routing, presets, UI behavior, and validation status unless the task requires a change.
- After changes, report Changed, Fixed, Not touched, Measured, and Need user testing.

## Product Philosophy

Super Vox combines AI frontend repair, professional vocal processing, streamer workflow, and music production workflow.

Layer 1 must stay simple for beginners.
Layer 2 must expose professional DSP control.

Layer 1 presets must map to Layer 2 APVTS parameters. A professional user must be able to select a preset, open Layer 2, see actual DSP settings, and fine tune them. Do not create hidden black-box preset behavior that cannot be inspected.

## DSP Chain Source Of Truth

Audio Input
-> Low Latency branch if enabled
-> AI Frontend: RNNoise / loudness-control hook
-> Mic Tube Warmth if Tube Mode is Mic
-> Main De-Esser
-> Layer 2 draggable DSP matrix: EQ / Comp / Fresh Air / Smart EQ / Tape
-> Parallel Sends / Returns:
   - Parallel Comp Bus
   - Wide Bus
   - Space Bus
   - Tube Crush Bus only if Crush mode is selected
-> Gold Clip
-> Master Limiter
-> Intelligent Loudness Match
-> Audio Output

Do not create a different hidden chain.

## Parallel Bus Rules

Lower-left UI knobs are total return faders:

- Tube
- Comp
- Wide
- Space

Space Bus:
Delay -> Reverb -> Subtle Space Tape / Color -> Hidden Vocal Sidechain Compressor -> Space Return Fader.

Critical rules:

- Space = 0 means no delay, no reverb, no space color, no space return.
- Comp = 0 means no parallel compression return.
- Wide = 0 means no ADT / Haas / doubler return.
- Tube = 0 means no tube effect in either Mic or Crush mode.

## Delay / Reverb Rules

Delay and Reverb are independent.

- Delay Mix = 100, Reverb Mix = 0 means delay only.
- Delay Mix = 0, Reverb Mix = 100 means reverb only.
- Delay Mix = 100, Reverb Mix = 100 means delay plus reverb, with delay feeding reverb.
- Reverb bypass must not mute delay.
- Delay bypass must not mute reverb.

BPM Sync:

- Off: Left / Right display milliseconds.
- On: Left / Right display musical note divisions: 1/4, 1/8, 1/8D, 1/8T, 1/16, 1/16D, 1/16T.
- Host BPM has priority when available.
- Tap tempo is fallback when host BPM is unavailable.

## Tube Mode Rules

Tube has two mutually exclusive modes:

- Mic Tube Mode: AI Frontend -> Mic Tube Warmth -> Main De-Esser -> Layer 2 DSP Matrix.
- Crush Tube Mode: post-Tape parallel coloration return.

Only one mode can be active. The lower-left Tube knob controls the active tube path amount.

Mic Tube target: smooth, expensive vintage microphone tube warmth inspired by Neumann M49 character.
Crush Tube target: aggressive parallel excitement inspired by Soundtoys Devil-Loc style behavior.

## UI Rules

UI1:

- Keep current layout and workflow.
- Do not redesign UI1 layout.
- Future visual direction: premium, minimal, liquid glass, dark holographic, Apple Vision Pro inspired, futuristic, clean.

UI2:

- Prioritize readability, spacing, no clipping, no overlap, efficient use of space.
- All controls must be visible at default size.
- Compressor, Tube mode area, Attack / Release, and BPM Left / Right controls require special clipping checks.

## Default Parameter Targets

- EQ frequencies: 180 Hz, 800 Hz, 2 kHz, 6 kHz, 12 kHz.
- Main Compressor: smooth vocal leveling, LA-2A style feel, slightly slower attack.
- Space default: 20%.
- Tube default: Mic Tube Mode, Amount 50%.
- Parallel Comp default: Amount 50%, Attack 19.7 ms, Release 249 ms.
- Reverb defaults: HHZ 3000 Hz, LHZ 800-1000 Hz, Pre-delay 60 ms, Mix 100%, Decay 3.5 s, Low Cut 800 Hz, High Cut 6000 Hz.

## Black-Box Reference Targets

Use Plugin Doctor and manual A/B when possible. If automation is not possible, prepare a repeatable test procedure and do not fake results.

EQ:

- UAD Manley Massive Passive
- Acustica Audio Purple3

Main Compressor:

- UAD LA-2A Gray
- Waves R-Vox
- UAD Fairchild 660

Parallel Comp:

- UAD 1176LN

Smart EQ:

- Soothe2

De-Esser:

- FabFilter Pro-DS
- Waves R-DeEsser

Air:

- Fresh Air

Tape:

- MixHead

Limiter:

- Ozone 11 Maximizer

Clipper:

- Gold Clip

Reverb:

- Valhalla VintageVerb

Delay:

- Valhalla Delay

Wide:

- Waves Doubler 2
- ADT techniques

Tube Mic Mode:

- Vintage Neumann M49 tube microphone character

Tube Crush Mode:

- Soundtoys Devil-Loc

## Validation Checklist

UI:

- No clipping.
- No overlap.
- All controls visible at default size.
- BPM Left / Right visible in both ms and note mode.

DSP:

- Space = 0 fully mutes Space return.
- Reverb Mix = 0 does not mute Delay.
- Delay Mix = 0 does not mute Reverb.
- Tube Mic / Crush are mutually exclusive.
- GO does not create excessive output jump.
- Presets update Layer 2 parameters.

Build:

- Release build passes.
- `auval -v aufx SVox SuAu` passes.
- Scan for realtime hazards: `makeCopyOf`, `malloc`, `std::mutex` in DSP/audio paths.

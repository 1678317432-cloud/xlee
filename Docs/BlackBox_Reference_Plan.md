# Super Vox Black-Box Reference Plan

This document prepares black-box testing. It does not claim measured results.

## Available AU References

Confirmed on this machine:

- Plugin Doctor: `aufx/PdPl/DDMF`, version 2.3.3, `/Library/Audio/Plug-Ins/Components/PluginDoctor.component`
- Decapitator: `aufx/DEC /SToy`, version 5.5.4, `/Library/Audio/Plug-Ins/Components/Decapitator.component`
- Devil-Loc: `aufx/DVL /SToy`, version 5.5.4, `/Library/Audio/Plug-Ins/Components/Devil-Loc.component`
- FabFilter Pro-DS: `aumf/FPSr/FabF`, version 1.24, `/Library/Audio/Plug-Ins/Components/FabFilter Pro-DS.component`
- Ozone 11 Maximizer: `aufx/ZAZM/iZtp`, version 11.0.0, `/Library/Audio/Plug-Ins/Components/iZOzone11MaximizerAUHook.component`
- MixHead: `aufx/MBMH/MHL `, version 4.0.89, `/Library/Audio/Plug-Ins/Components/MBMixHead.component`
- Purple3 PRE ZL: `aumf/PY16/Acst`, version 2.3.5, `/Library/Audio/Plug-Ins/Components/PURPLE3PREZL x64.component`
- Soothe2: `aufx/SthB/OekS`, version 1.3.3, `/Library/Audio/Plug-Ins/Components/soothe2.component`
- UADx Fairchild 660: `aufx/U3AX/UADx`, version 1.0.15, `/Library/Audio/Plug-Ins/Components/uaudio_fairchild_660.component`
- UADx Manley Massive Passive EQ: `aufx/U391/UADx`, version 1.0.7, `/Library/Audio/Plug-Ins/Components/uaudio_manley_massive_passive.component`
- UADx LA-2A Gray Compressor: `aufx/U3A7/UADx`, version 1.3.16, `/Library/Audio/Plug-Ins/Components/uaudio_teletronix_la-2a_gray.component`
- UADx 1176LN Rev E Compressor: `aufx/U39X/UADx`, version 1.3.16, `/Library/Audio/Plug-Ins/Components/uaudio_ua_1176ln_rev_e.component`
- ValhallaDelay: `aufx/dLay/oDin`, version 2.5.1, `/Library/Audio/Plug-Ins/Components/ValhallaDelay.component`
- ValhallaVintageVerb: `aufx/vee3/oDin`, version 3.0.0, `/Library/Audio/Plug-Ins/Components/ValhallaVintageVerbAU64.component`
- Waves references via `/Library/Audio/Plug-Ins/Components/WaveShell1-AU 16.7.component`

## Reference Mapping

EQ:

- UAD Manley Massive Passive
- Acustica Audio Purple3

Main Compressor:

- UAD LA-2A Gray
- Waves R-Vox via WaveShell
- UAD Fairchild 660

Parallel Comp:

- UAD 1176LN

Smart EQ:

- Soothe2

De-Esser:

- FabFilter Pro-DS
- Waves R-DeEsser via WaveShell

Tape:

- MixHead

Tube Crush:

- Soundtoys Devil-Loc

Space Color:

- Soundtoys Decapitator Mode A concept

Reverb:

- Valhalla VintageVerb

Delay:

- Valhalla Delay

Limiter:

- Ozone 11 Maximizer

## Repeatable Procedure

1. Load Plugin Doctor.
2. Insert the reference plugin.
3. Capture frequency response with neutral/default vocal-oriented settings.
4. Capture harmonic behavior at -18 dBFS and -6 dBFS sine input.
5. Capture dynamics behavior with stepped tones where applicable.
6. Capture stereo response for delay, reverb, and widener references.
7. Replace the reference with Super Vox.
8. Match output level before judging tone.
9. Tune only the corresponding Super Vox module.
10. Record observations before making code changes.

## Final Foundation Test Matrix

This matrix is the next black-box pass. It is a preparation checklist until actual captures are saved.

### EQ

- References: UAD Manley Massive Passive, Acustica Audio Purple3.
- Capture: broad vocal boost/cut curves, phase movement, low-weight shelves, upper-air shelves.
- Super Vox target: wide musical curves, no narrow digital harshness, visible Layer 2 EQ values.

### Main Compressor

- References: UAD LA-2A Gray, Waves R-Vox via WaveShell, UAD Fairchild 660.
- Capture: 3 dB and 6 dB gain-reduction behavior, attack/release feel, harmonic density, makeup loudness.
- Super Vox target: smooth vocal leveling with controlled makeup gain and no GO macro meter jump.

### Parallel Comp

- Reference: UAD 1176LN Rev E.
- Capture: fast parallel compression at medium attack/release, all-buttons-style density if available.
- Super Vox target defaults: amount 50%, attack 19.7 ms, release 249 ms.

### Space

- References: Valhalla Delay, Valhalla VintageVerb.
- Capture: delay-only, reverb-only, delay into reverb, ping-pong cross-feedback, stereo width, decay smoothness.
- Required null checks: Space = 0 must mute all space return; Reverb Mix = 0 must not mute Delay; Delay Mix = 0 must not mute Reverb.

### Smart / Vocal Safety

- References: Soothe2, FabFilter Pro-DS, Waves R-DeEsser via WaveShell.
- Capture: 7-9 kHz harshness reduction and de-esser action without top-end dulling.

### Color / Output

- References: MixHead, Decapitator Mode A concept, Devil-Loc, Ozone 11 Maximizer, Gold Clip.
- Capture: harmonic density at -18 dBFS and -6 dBFS, clipper ceiling behavior, output loudness compensation.
- Super Vox target: density and polish with minimal peak/RMS jump across GO 0/25/50/75/100.

## Automation Status

`PluginDoctor.component` is installed, but no command-line automation entry point has been confirmed yet.
Until a stable automation path is found, use this document as the manual capture checklist and save screenshots or exported data beside it.

## 2026-06-11 Preflight Status

This section records the first black-box prep pass after the current foundation build.

Confirmed:

- Super Vox AU: `aufx/SVox/SuAu`, installed at `~/Library/Audio/Plug-Ins/Components/Super Vox.component`.
- Super Vox VST3: installed at `~/Library/Audio/Plug-Ins/VST3/Super Vox.vst3`.
- AU validation command passed: `auval -v aufx SVox SuAu`.
- Plugin Doctor app exists at `/Applications/PluginDoctor.app`.
- Plugin Doctor AU exists at `/Library/Audio/Plug-Ins/Components/PluginDoctor.component`.
- The current Plugin Doctor binary did not expose a usable CLI help/automation interface during command-line probing; treat it as GUI-driven until proven otherwise.
- Plugin Doctor can be launched via AppleScript, and Accessibility can see the app process/menu bar. Next automation attempt should inspect its window controls and screenshots, not command-line flags.

Current Super Vox changes that must be black-box checked first:

- Space return fader: `SPACE_AMOUNT = 0` must fully mute delay, reverb, hidden color, and space return.
- Delay independence: `DELAY_AMOUNT = 1`, `REVERB_MIX = 0`, `SPACE_AMOUNT > 0` must produce clear delay only.
- Reverb independence: `DELAY_AMOUNT = 0`, `REVERB_MIX = 1`, `SPACE_AMOUNT > 0` must produce reverb only.
- Space routing: `Delay > Reverb` and `Reverb > Delay` must audibly change order while preserving direct delay/reverb audibility.
- Output safety: GO 0/25/50/75/100 should not trigger crunchy clipper/limiter distortion on vocal input.
- UI sync: UI1 Space knob and UI2 Space knob must move the same `SPACE_AMOUNT` parameter.
- UI1 output label should track output peak and turn warning color near overload.

Immediate Plugin Doctor capture order:

1. Super Vox only: bypass all external references and verify no NaNs, no runaway feedback, and stable output for 60 seconds of pink noise and vocal material.
2. Space null checks: capture delay-only, reverb-only, both orders, and Space = 0.
3. Clipper/limiter: feed -18 dBFS and -6 dBFS sine, inspect harmonics before comparing to Gold Clip/Ozone targets.
4. Delay reference: capture ValhallaDelay ping-pong timing/stereo behavior, then tune only Super Vox delay if the repeat identity is still smeared.
5. Reverb reference: capture ValhallaVintageVerb vocal room/tail behavior using the default Super Vox reverb values.

## Do Not Fake

If Plugin Doctor cannot be automated or opened reliably, report that and use this document as the manual test checklist.

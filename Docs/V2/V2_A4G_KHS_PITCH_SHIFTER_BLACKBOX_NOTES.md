# Super Vox V2 A4-G kHs Pitch Shifter Blackbox Notes

## Scope

A4-G uses kHs Pitch Shifter only as a blackbox/reference target for Monster, Minion, and Funhouse. No Kilohearts code or proprietary behavior is copied into SuperVox.

## Local Plugin Availability

- kHs Pitch Shifter AU: `/Library/Audio/Plug-Ins/Components/kHs Pitch Shifter.component`
- kHs Pitch Shifter VST3: `/Library/Audio/Plug-Ins/VST3/Kilohearts/kHs Pitch Shifter.vst3`
- PluginDoctor: `/Applications/PluginDoctor.app`
- Robot reference plugins available locally:
  - `/Library/Audio/Plug-Ins/Components/MVocoder.component`
  - `/Library/Audio/Plug-Ins/Components/Vocoder V.component`

## Official kHs Behavior Used

Official reference: https://kilohearts.com/products/pitch_shifter

The official page describes kHs Pitch Shifter as a pitch-up/down effect with:

- Pitch controlled in semitones.
- Jitter as random pitch movement; for clean voice this should be off/minimal.
- Grain Size controlling the length of small audio grains.
- Mix controlling dry/wet; for SuperVox special modes the target is 100 percent wet with no dry doubling.
- Correlate as the clearer algorithm option for many inputs.

## Blackbox Result

The local plugin was found, but no reliable headless proprietary-plugin render path was added to this build pass. A4-G therefore uses:

- official kHs functional behavior as the target;
- local plugin paths documented for manual PluginDoctor/DAW A-B;
- SuperVox offline probe/listening renders for implementation validation.

No proprietary plugin is required at runtime.

## SuperVox Pitch Design Implication

A4-G moves Monster, Minion, and Funhouse toward a cleaner kHs-style pitch shifter:

- mono-centered analysis and processing;
- one wet voice path copied to L/R;
- no independent stereo engines;
- no chorus widening;
- no Haas/decorrelation;
- no dry/processed doubling;
- no random grain jitter;
- larger/smoother clean pitch window;
- formant offsets removed for these three modes to reduce artifact/nasal smear.

## Mode Targets

Monster:

- taste-based down shift, not fixed -12 semitones;
- deeper character while keeping words clear;
- lighter post-drive than A4-F;
- low-mid box control retained but less overactive.

Minion:

- taste-based up shift using the same clean pitch core;
- no cartoon-fold core;
- less piercing upper-high clamp;
- no stereo smear.

Funhouse:

- same clean pitch core;
- smooth modulation;
- reduced formant modulation and softer post processing;
- no zipper/noise.

## Robot Reference Notes

Robot follows vocoder/talkbox principles: voice envelope drives a harmonic carrier. A4-G adjusted the self-vocoder toward:

- clearer speech-band envelope transfer;
- stable carrier that follows voice in a lower robot/talkbox register;
- controlled high consonant support;
- very low random-noise layer;
- mono-centered output.

## Intentional Non-Copies

- No Kilohearts code.
- No MVocoder/Vocoder V code.
- No GPL pitch/autotune code.
- No Electric rebuild in A4-G.
- No dependency on proprietary plugins at runtime.

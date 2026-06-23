# Super Vox V2 A4-F Special FX Algorithm Decision

## Goal

A4-F fixes the user-rejected A4-E Special FX behavior without touching approved Telephone tone or normal SuperVox processing. The practical target is not an academic perfect pitch/formant engine; it is a release-safe, mono-centered voice FX path with no stereo chorus smear, no dry-body leakage in Electric, clearer Robot words, and an exact UI1 preset-selector typography restore.

## Local Blackbox Availability

Detected locally:

- `/Applications/PluginDoctor.app`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Pro.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Artist.component`
- `/Library/Audio/Plug-Ins/Components/MVocoder.component`
- `/Library/Audio/Plug-Ins/Components/Vocoder V.component`
- `/Library/Audio/Plug-Ins/Components/kHs Pitch Shifter.component`

`PluginDoctor.app/Contents/MacOS/PluginDoctor --help` behaved like a GUI launch and did not expose a headless render/measurement CLI. Therefore A4-F documents blackbox availability and creates repeatable SuperVox listening renders, but does not claim automatically rendered Auto-Tune/MVocoder/Vocoder V reference audio.

## Candidate Review

### Rubber Band

Source: https://breakfastquay.com/rubberband/license.html

Rubber Band is high quality, but the public source route is GPL. Proprietary commercial use requires a separate commercial license. A4-F does not integrate it to avoid GPL contamination.

### SoundTouch

Source: https://www.surina.net/soundtouch/README.html

SoundTouch provides tempo/pitch/rate processing and the SoundStretch utility reports LGPL licensing. Its documentation warns that independent stereo processing can break phase coherence, which matches the A4-F mono-centered requirement. A4-F does not integrate SoundTouch because the library is not already vendored, `soundstretch` is not installed locally, and adding an LGPL runtime dependency in this release-critical patch would be larger than the requested surgical fix.

### WORLD

Source: https://github.com/mmorise/World
License: https://raw.githubusercontent.com/mmorise/World/master/LICENSE.txt

WORLD is a strong conceptual fit for future clean voice transformation and robot/formant work. Its license permits source/binary redistribution with notices. A4-F does not integrate WORLD because it would require a larger analysis/synthesis architecture and latency/performance validation beyond this patch.

### ReIm

Source: https://github.com/nakakq/reim
License: https://raw.githubusercontent.com/nakakq/reim/master/LICENSE

ReIm is a realtime WORLD-like vocoder released under MIT. It is promising for a later Robot/vocoder rebuild. A4-F does not integrate it now because it brings a new speech-analysis system and external dependency shape; that belongs in a dedicated future task.

### AutoTalent / x42 / zita-at1 Family

Sources:

- https://github.com/x42/fat1.lv2
- https://kokkinizita.linuxaudio.org/linuxaudio/zita-at1-doc/quickguide.html

x42 fat1.lv2 is GPL-2.0 and based on zita-at1. zita-at1 is useful as an algorithm reference for pitch correction, especially fixed note sets/chromatic target behavior and latency expectations, but GPL code is not integrated into closed commercial SuperVox. A4-F uses the concept only: robust F0 target, fast retune, chromatic grid, and no chorus/dry-body layer.

### Auto-Tune / Vocoder Blackbox Intent

Sources:

- https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_X_User_Guide_10.0.pdf
- https://www.sweetwater.com/sweetcare/articles/auto-tune-quickstart-guide/

Auto-Tune-style hard effect is modeled conceptually as fast retune to a chromatic target with low natural drift, while preserving high-passed consonant clarity. Robot uses a mono-centered talkbox/vocoder direction: stable harmonic carrier, stronger mid-band envelope intelligibility, low random/noise-bed contribution, and no stereo decorrelation.

## A4-F Decision

A4-F keeps the existing MIT Signalsmith Stretch vendoring from A4-E but fixes the rejected integration behavior by forcing Special FX into a single mono-centered voice path before any mode processing. The old failure was not just a metric issue: per-channel phase/noise/pitch state made mono voice material sound wide/chorused. A4-F processes one centered analysis/effect path and duplicates the result to every output channel for all Special FX modes.

No new third-party runtime library was added in A4-F.

## Mode Decisions

Telephone:

- Tone/filter curve left untouched.
- Now passes through the shared mono-centered wrapper for duplicated-mono/voice use.

Monster / Minion / Funhouse:

- Keep the cleaner A4-E Signalsmith pitch core, but run it through a single centered path.
- No independent L/R engine, no stereo spread, no dry doubling.
- Mode EQ/resonance cleanup remains dynamic and post-transform.

Electric:

- Keep chromatic target tracking and the clean pitch engine.
- Increase the retuned target core relative to body, while preserving high-passed consonants.
- No full dry vocal body layer is added after retune.
- No independent stereo phase path.

Robot:

- Keep internal talkbox/vocoder path for realtime safety.
- Reduce low-band mud and noise-bed contribution.
- Increase speech-intelligibility mid-band envelope.
- Run mono-centered to avoid random L/R modulation.

## What Is Intentionally Not Copied

- No proprietary Auto-Tune, MVocoder, Vocoder V, or PluginDoctor code.
- No GPL Rubber Band/x42/zita-at1 code.
- No large WORLD/ReIm architecture in this release-critical patch.
- No UI redesign and no normal preset retune.

## Validation Summary

The A4-F probe requires:

- UI1 old preset selector typography path restored.
- No collapsed subtitle/red dot.
- Same-size red selected special text.
- Mono input remains centered.
- No stereo widening/chorus smear.
- Monster/Minion/Funhouse quality gates.
- Electric chromatic-grid/no-dry-body/no-chorus gates.
- Robot intelligibility/no-noise-bed/no-random-modulation gates.

Current A4-F probe result after patch: PASS.

# Super Vox V2 A4-K Formant / Robot Refinement Notes

Date: 2026-06-23
Branch: `supervox-v2-dev`

## Scope

A4-K is a narrow Special FX refinement pass for Monster, Minion, Funhouse, and Robot. It keeps the preset system, preset mapping, preset popup, preset UI, Telephone, Electric visibility, normal SuperVox presets, AI denoise, Air, hidden Air de-esser, A3 EQ/Comp/Tape, ambience, limiter, IN/OUT behavior, global mute, V1, OBS, VST2, and Windows worktrees outside the edit scope.

The implementation remains self-contained. Public manuals and local plugin availability are used as reference material only. No proprietary code, presets, measured curves, impulse data, or runtime dependencies are copied into SuperVox.

## References Checked

- Soundtoys Little AlterBoy product page: https://www.soundtoys.com/product/little-alterboy/
- Soundtoys Little AlterBoy User Guide PDF: https://www.soundtoys.com/wp-content/uploads/Little-AlterBoy-Manual.pdf
- Antares Auto-Tune Pro X User Guide PDF: https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_X_User_Guide_10.0.pdf
- Kilohearts Pitch Shifter product/manual page: https://kilohearts.com/products/pitch_shifter
- Kilohearts Formant Filter product/manual page: https://kilohearts.com/products/formant_filter
- Ableton Live 12 Vocoder manual section: https://www.ableton.com/en/live-manual/12/live-audio-effect-reference/#vocoder
- Xfer Serum 2 public "What's New" PDF: https://static.xferrecords.com/Serum%202%20What%27s%20New.pdf
- Prior project notes: `Docs/V2/V2_A4G_KHS_PITCH_SHIFTER_BLACKBOX_NOTES.md`
- Prior project notes: `Docs/V2/V2_A4J_FORMANT_ROBOT_QUALITY_BLACKBOX_NOTES.md`

## Local Blackbox Availability

Detected local AU components:

- `/Library/Audio/Plug-Ins/Components/Auto-Tune Pro.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Artist.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune+Time_AU.component`
- `/Library/Audio/Plug-Ins/Components/kHs Pitch Shifter.component`
- `/Library/Audio/Plug-Ins/Components/kHs Formant Filter.component`
- `/Library/Audio/Plug-Ins/Components/MVocoder.component`
- `/Library/Audio/Plug-Ins/Components/Vocoder V.component`
- `/Library/Audio/Plug-Ins/Components/MAutoPitch.component`
- `/Library/Audio/Plug-Ins/Components/Serum.component`
- `/Library/Audio/Plug-Ins/Components/Serum2.component`
- `/Library/Audio/Plug-Ins/Components/SerumFX.component`

Little AlterBoy was not detected as a local installed AU component. Automated proprietary-plugin renders are not added in this pass. The A4-K listening package generates SuperVox A/B renders and carries prior A4-G/A4-I/A4-J comparison packages when present.

## Little AlterBoy Design Implication

Little AlterBoy is relevant because its public documentation treats pitch and formant as separate vocal-transformation controls. Pitch movement changes the fundamental note, while formant movement changes perceived vocal size and character. The important A4-K implication is that Monster and Minion should not rely on semitone shift alone:

- Minion needs a higher pitch core plus stronger formant-up / shorter-throat character.
- Monster needs a pitch-down core plus stronger formant-down / longer-throat character.
- Stronger formant character should remain smooth and intelligible, not become a static nasal EQ spike or broad muffling.

SuperVox implements this as internal pitch processing followed by smooth formant-color stages. It does not clone Little AlterBoy.

## Auto-Tune Formant / Throat Implication

The Auto-Tune Pro X guide frames formants as vocal-tract resonances and exposes formant/throat length separately from pitch correction or transpose. A4-K uses that concept only as a design reference:

- formant/down-throat changes perceived body and size;
- formant/up-throat changes perceived compactness and smaller character;
- large pitch changes need formant-aware correction to avoid the wrong kind of chipmunk or mud;
- Electric remains hidden and is not rebuilt in A4-K.

No Auto-Tune algorithm, preset, or proprietary model is integrated.

## kHs Pitch / Formant Implication

kHs Pitch Shifter documents a semitone pitch shifter based on grain delay, with grain size, mix, jitter, and correlate behavior. For SuperVox, the useful reference is practical rather than literal:

- clean pitch FX should avoid random jitter unless intentional;
- the special FX path should be fully wet, mono-centered, and free of dry doubling;
- pitch quality depends on smoothing and artifact control after the shift.

kHs Formant Filter frames formant work as vocal coloring using vowel-like resonant emphasis. A4-K uses that as a reminder that formant character is an envelope/color problem, not a single shelf.

## Serum / Oscillator Implication

Serum/Serum2 are reference points only for oscillator quality in Robot. Public Serum material emphasizes multi-oscillator wavetable design, unison configuration, tuning modes, and phase/randomization control. A4-K maps that into a legal internal carrier design:

- a stable C4-area carrier rather than a low unstable electric texture;
- layered saw voices with root, octave/fifth/third support, and controlled detune;
- deterministic phase-safe unison richness rather than random stereo chaos;
- no Serum dependency and no proprietary oscillator code.

## Vocoder / Robot Implication

Ableton's vocoder documentation confirms the classic architecture: voice as modulator, harmonically rich synth as carrier, filter-bank envelopes transferring speech articulation onto the carrier, and controlled unvoiced support. A4-K keeps this architecture:

- voice input remains the modulator;
- internal C4/poly-saw carrier remains the carrier;
- speech-band envelopes carry word clarity;
- consonant support stays gated, not a constant hiss bed;
- modulation depth is reduced where it hides words;
- output remains phase-safe and centered.

## A4-K Implementation Direction

Minion:

- raise the adaptive upward pitch target relative to A4-J;
- strengthen formant-up by reducing body and increasing compact upper-formant identity;
- control harshness in the 4-8 kHz zone so the character is stronger but not piercing;
- keep mono-centered 100 percent wet output.

Monster:

- strengthen formant-down after the pitch-down core;
- add bigger body/chest character while trimming mud, honk, and burr;
- keep the result deep but understandable.

Funhouse:

- increase modulation depth;
- slightly increase rate;
- give the upward half-cycle more reach so it clearly goes up as well as down;
- keep motion smooth and de-burred.

Pitch FX quality:

- apply narrow dynamic de-burr after Monster, Minion, and Funhouse;
- avoid broad lowpass, Air dulling, stereo widening, chorus smear, random modulation, dry doubling, or large latency.

Robot:

- move the carrier toward stable C4;
- enrich it with phase-safe poly-saw/unison layers and wider detune;
- reduce destructive modulation depth;
- preserve 1-4 kHz speech articulation and controlled 5-8 kHz consonant edge;
- reduce electric burr and noise bed.

## Intentional Non-Copies

- No Soundtoys, Antares, Kilohearts, Ableton, Xfer, Arturia, Melda, or MAutoPitch code.
- No proprietary presets or measured transfer curves.
- No GPL pitch-correction/vocoder code.
- No new runtime dependency on local reference plugins.
- No Electric user-facing restoration.
- No Telephone tone change.

## Validation Direction

A4-K validation combines probe evidence and user listening:

- A4-K formant/robot refinement probe.
- A4-H preset mapping V1 restore probe.
- A4-C2 Logic AU stability probe.
- A2-F2 Air click probe.
- A2-F Air/de-esser probe.
- A3 EQ/Comp/Tape probe.
- LowBuffer and RealtimeStress probes.
- Full build, AU validation, and Standalone launch.
- Listening package with A4-K renders plus A4-J/A4-I/A4-G comparisons when available.

Final listening approval is not claimed here; the user remains the final listening judge.

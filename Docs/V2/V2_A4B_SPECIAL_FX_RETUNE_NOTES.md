# Super Vox V2 A4-B Special FX Retune Notes

Date: 2026-06-22
Branch: supervox-v2-dev

## User Listening Feedback

- Telephone was approved. It is locked and not retuned.
- Robot sounded weird and too noise-heavy. It needs a more musical talkbox / self-vocoder / Daft Punk-ish direction.
- Electric was unacceptable and needed a stronger hard-tune / Auto-Tune-style rebuild.
- Monster was generally okay, but higher/female sources did not become monster enough.
- Minion used the wrong principle and should share the Monster pitch/formant-transform family in the upward direction.
- Add one new mode: Funhouse / 哈哈镜.
- Special presets need visible red/special marking and usable description copy.

## Official / Public References Used

- Antares AutoTune 2026 Best Practices: https://help.antarestech.com/hc/en-us/articles/42858099043092-AutoTune-2026-Best-Practices
- Antares AutoTune 2026 FAQ: https://help.antarestech.com/hc/en-us/articles/42855736822932-AutoTune-2026-FAQ
- Antares Auto-Tune Pro product page: https://www.antarestech.com/products/auto-tune/pro
- Auto-Tune Pro 11 User Guide PDF: https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_11_User_Guide.pdf
- Soundtoys Little AlterBoy product page: https://www.soundtoys.com/product/little-alterboy/
- Soundtoys Little AlterBoy Manual PDF: https://www.soundtoys.com/wp-content/uploads/Little-AlterBoy-Manual.pdf
- Ableton Live Audio Effect Reference, Vocoder: https://www.ableton.com/en/manual/live-audio-effect-reference/
- Electro-Harmonix Stereo Talking Machine Manual PDF: https://www.ehx.com/wp-content/uploads/2021/01/stereo-talking-machine-manual.pdf
- Roland FANTOM 1.50 Supplementary Manual vocoder explanation: https://static.roland.com/assets/media/pdf/FANTOM-6_7_8_v150_eng01_W.pdf

No proprietary source code or private algorithms were copied. The references were used only for functional direction and validation criteria.

## Plugin Doctor / Reference Plug-In Availability

Detected locally:

- `/Applications/PluginDoctor.app`
- `/Library/Audio/Plug-Ins/Components/PluginDoctor.component`
- `/Library/Audio/Plug-Ins/VST3/PluginDoctor.vst3`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Pro.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Artist.component`
- `/Library/Audio/Plug-Ins/Components/MVocoder.component`
- `/Library/Audio/Plug-Ins/Components/Vocoder V.component`
- `/Applications/Arturia/Vocoder V.app`

Little AlterBoy was not found in the scanned AU/VST/VST3/Application paths.

Plugin Doctor is installed, but no reliable CLI/export path was available in this local setup. A4-B therefore does not claim Plugin Doctor curve captures. Repeatable validation is handled by the internal A4-B probe and the user listening package.

## Design Implications

### Telephone

Telephone remains the A4-approved narrowband telephone sound. Its filter and saturation path are intentionally unchanged.

### Robot

Ableton's vocoder documentation frames a vocoder as carrier frequency information shaped by modulator amplitude contours. It also documents pitch-tracked carrier behavior and unvoiced/noise support. For A4-B, the Robot target was changed from noise-heavy vocoder toward self-vocoder / talkbox:

- detect the user's pitch when possible
- generate a phase-continuous harmonic carrier from that pitch
- use the user's own band envelopes to shape the carrier
- drastically reduce white/noise carrier
- keep only tiny unvoiced support for consonants
- preserve dry intelligibility

This is not a Daft Punk clone. It is a safer SuperVox self-vocoder approximation aimed at the user's requested musical robot/talkbox vibe.

### Electric

Antares documentation emphasizes monophonic pitch input, key/scale or chromatic correction, Retune Speed, Humanize, Flex-Tune, formant behavior, and the classic hard-tune effect at very fast retune settings. A4-B maps that intent into a zero-latency SuperVox special mode:

- monophonic lightweight pitch tracker
- chromatic target grid
- octave-guarded pitch smoothing
- fast hard-retune behavior
- pitch-shifted body plus stronger locked electronic carrier
- low-confidence fallback to avoid random jumping

This is not a licensed Auto-Tune implementation and does not copy Antares algorithms.

### Monster / Minion

Soundtoys Little AlterBoy documentation/product copy supports the design idea that pitch and formant shifting are separate but related vocal-transform controls. A4-B makes Monster and Minion share the same internal family:

- Monster: adaptive downward pitch/formant transform
- Minion: adaptive upward pitch/formant transform
- higher/female inputs get stronger Monster downward shift
- lower/male inputs get more controlled Monster shift to avoid mud
- lower voices get stronger Minion upward shift
- higher voices get less Minion shift to avoid piercing harshness

The old Minion fold/cartoon mechanism is no longer the core sound.

### Funhouse / 哈哈镜

Funhouse uses the same pitch/formant-transform family, but its pitch ratio is continuously modulated:

- slow smooth LFO
- slight secondary drift
- several semitones of audible movement
- phase-continuous delay modulation
- no step changes or zipper jumps

The goal is an obvious, smooth, comedic pitch-warp voice rather than subtle tape wow.

## What Is Intentionally Not Copied

- No Auto-Tune algorithm.
- No Little AlterBoy algorithm.
- No Vocoder V / MVocoder / Ableton Vocoder implementation.
- No proprietary presets or measured blackbox curve reproduction.
- No UI redesign.
- No normal preset retune.

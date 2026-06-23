# Super Vox V2 A4-J Formant / Robot Quality Blackbox Notes

Date: 2026-06-23
Branch: `supervox-v2-dev`

## Scope

A4-J uses public manuals, local plugin availability, and SuperVox offline renders as reference material for Monster, Minion, Funhouse, and Robot quality. It does not copy proprietary code, presets, impulse data, UI, or measured curves, and it adds no runtime dependency on proprietary plugins.

Protected systems for this pass remain untouched: preset mapping/UI, Telephone, Electric visibility, normal SuperVox sound, AI denoise, A2-F/A2-F2 Air, hidden Air de-esser, A3 EQ/Comp/Tape, Space/Reverb/Delay/Wide, limiter/clipper, IN/OUT, V1, OBS, VST2, and Windows worktrees.

## References Checked

- Soundtoys Little AlterBoy product page: https://www.soundtoys.com/product/little-alterboy/
- Soundtoys Little AlterBoy User Guide PDF: https://www.soundtoys.com/wp-content/uploads/Little-AlterBoy-Manual.pdf
- Antares Auto-Tune Pro X User Guide PDF: https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_X_User_Guide_10.0.pdf
- Kilohearts Pitch Shifter product/manual page: https://kilohearts.com/products/pitch_shifter
- Kilohearts Formant Filter product/manual page: https://kilohearts.com/products/formant_filter
- Ableton Live 12 Vocoder manual section: https://www.ableton.com/en/live-manual/12/live-audio-effect-reference/#vocoder
- Prior project notes: `Docs/V2/V2_A4G_KHS_PITCH_SHIFTER_BLACKBOX_NOTES.md`

## Local Blackbox Availability

Detected local AU components:

- `/Library/Audio/Plug-Ins/Components/Auto-Tune Pro.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Artist.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune.component`
- `/Library/Audio/Plug-Ins/Components/kHs Pitch Shifter.component`
- `/Library/Audio/Plug-Ins/Components/kHs Formant Filter.component`
- `/Library/Audio/Plug-Ins/Components/MVocoder.component`
- `/Library/Audio/Plug-Ins/Components/Vocoder V.component`
- `/Library/Audio/Plug-Ins/Components/MAutoPitch.component`

Automated headless proprietary-plugin renders were not added in A4-J. The available components are documented for manual PluginDoctor/DAW A-B. SuperVox A4-J renders and diagnostics are generated directly by the new listening renderer, and SuperVox runtime stays self-contained.

## Little AlterBoy Implications

Little AlterBoy is useful here as an intent reference because its public documentation separates pitch and formant controls. The important takeaway for SuperVox is that Monster and Minion cannot be only semitone movement. Formant movement is a separate perceived-size/character axis:

- formant-down supports deeper, larger, more masculine/monster-like character;
- formant-up supports smaller, lighter, more chipmunk/minion-like character;
- linking pitch and formant can make strong character effects, while independent formant handling can preserve cleaner pitch quality.

A4-J maps this into a legal internal design: keep the existing clean pitch core, then add a smooth post-pitch formant-color layer. It is not an attempt to clone Little AlterBoy.

## Auto-Tune Formant / Throat Implications

Auto-Tune Pro X documentation treats formants as resonant vocal-tract information and exposes formant/throat-length control separately from pitch correction/transposition. For A4-J, the design implication is:

- pitch movement changes fundamental pitch;
- formant/throat shaping changes perceived vocal identity;
- large pitch shifts need formant-aware character shaping to avoid the wrong chipmunk/monster taste;
- formant control should be smooth and vocal-like, not a narrow static EQ spike.

A4-J does not integrate Auto-Tune code or use hard-tune/Electric mode. It only uses the public conceptual split between pitch and formant/throat behavior.

## kHs Pitch / Formant Reference

The kHs Pitch Shifter page confirms a semitone pitch shifter with grain-size, jitter, dry/wet mix, and a clearer correlated mode. Prior A4-G notes already used this as the pitch-quality target:

- no jitter/random pitch motion for clean voice;
- 100 percent wet special FX path, no dry doubling;
- mono-centered linked processing;
- clean pitch movement before formant character.

The kHs Formant Filter page frames formant filtering as vocal coloring based on vowel-like resonant boosts. A4-J uses this as a reminder that formant character is a resonant-envelope color problem, not merely a high/low shelf.

## Robot / Vocoder Reference

Ableton's Vocoder documentation is the clearest public reference for the Robot path:

- voice should be the modulator;
- harmonic synth/saw material should be the carrier;
- both sides are split into filter banks;
- modulator band envelopes control carrier band levels;
- unvoiced consonant support should be controlled rather than constant hiss;
- attack/release tuning affects intelligibility and artifacts;
- saw-like bright carriers improve speech clarity.

A4-J keeps the SuperVox self-contained vocoder/talkbox design but retunes it toward this reference: richer saw carrier, stronger speech-band envelope transfer, gated consonant edge, less low-band masking, and a narrow burr control instead of a noise bed.

## SuperVox A4-J Design Decision

Monster:

- retain the clean mono-centered pitch-down core;
- add smooth formant-down color after pitch shifting;
- add body/chest resonance while trimming honk;
- control burr narrowly and dynamically;
- do not use stereo widening or dry doubling.

Minion:

- retain the clean mono-centered pitch-up core;
- add a stronger formant-up/small-voice color layer;
- reduce body, add upper-formant focus/smile;
- keep harshness/burr protection so the character is obvious without becoming piercing;
- do not use cartoon fold as the main mechanism.

Funhouse:

- keep A4-I faster/deeper pitch motion;
- add gentle formant-follow polish;
- de-burr post pitch/formant without broad dulling;
- preserve smooth up/down movement and mono-center behavior.

Robot:

- keep voice as modulator and synth saw as carrier;
- enrich the carrier with root, slight detune, third, fifth, octave, and a small sub support;
- emphasize speech bands and consonant articulation;
- reduce low-band mush and high burr;
- keep output phase-safe and centered.

## Intentional Non-Copies

- No Soundtoys, Antares, Kilohearts, Arturia, Melda, Ableton, or MAutoPitch code.
- No proprietary preset extraction.
- No GPL AutoTalent/x42/zita-at1 code.
- No new runtime dependency on local reference plugins.
- No Electric user-facing restoration.
- No change to approved Telephone tone.

## Validation Direction

A4-J validation must combine probe evidence and user listening:

- A4-J formant/robot quality probe for gates and metrics.
- Previous A4-H preset mapping probe to ensure preset behavior stayed intact.
- A4-C2 Logic AU stability probe.
- A2-F2 Air click probe.
- A2-F Air/de-esser probe.
- A3 EQ/Comp/Tape probe.
- LowBuffer and RealtimeStress probes.
- Full build, AU validation, and Standalone launch.
- Listening package with A4-J renders plus A4-G/A4-I comparisons when available.

Final listening approval is not claimed by this document; the user remains the final listening judge.

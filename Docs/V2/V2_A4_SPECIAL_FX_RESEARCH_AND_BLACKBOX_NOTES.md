# Super Vox V2 A4 Special FX Research And Blackbox Notes

Date: 2026-06-22
Branch: supervox-v2-dev

## Scope

A4 implements the hidden Special FX modes only:

- Telephone
- Electric
- Minion
- Monster
- Robot

Protected systems for this pass: AI denoise, A2-F2 Air click fix, Air tone, hidden Air-linked De-Esser, Main EQ, Main Compressor, Tape, Space/Reverb/Delay/Wide, Limiter/Clipper, IN/OUT independence, global mute, UI visual design, sealed V1, OBS/VST2/Windows worktrees.

## Official / Public Research

### Telephone

Sources:

- ITU-T G.711 recommendation page: https://www.itu.int/rec/T-REC-G.711/
- ITU-T P.861 page describing telephone-band 300-3400 Hz codecs: https://www.itu.int/rec/T-REC-P.861/_page.print
- ITU-T G.712 search/document reference for transmission performance around 300-3400 Hz.

Implication for Super Vox:

- Telephone mode should focus on a narrow voice band around 300-3400 Hz.
- Keep speech intelligibility in the 1-3 kHz region.
- Add controlled transmission grit rather than broad hiss or a long delay.

### Auto-Tune / Electric Vocal

Sources:

- Antares Auto-Tune Pro 11 product/documentation page: https://www.antarestech.com/products/auto-tune/pro
- Auto-Tune Pro 11 User Guide PDF: https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_11_User_Guide.pdf

Findings used:

- Retune Speed is a primary concept for how fast correction locks to target pitch.
- Humanize slows correction on sustained portions for more natural results.
- The hard Auto-Tune effect is associated with extremely fast retune behavior and low humanization.

Implication for Super Vox:

- V2 Electric is implemented as an electronic hard-tune-style special effect, not a full professional Auto-Tune replacement.
- It should create a fast pitch-grid/electronic illusion, avoid random pitch jumps, and preserve speech intelligibility.

### Little AlterBoy / Pitch + Formant

Sources:

- Soundtoys Little AlterBoy product page: https://www.soundtoys.com/product/little-alterboy/
- Soundtoys Little AlterBoy manual PDF: https://www.soundtoys.com/wp-content/uploads/Little-AlterBoy-Manual.pdf

Findings used:

- Little AlterBoy centers on pitch shifting, formant shifting, hard-tune/quantize, robot/vocoder-style modes, and drive.
- Formant up makes a voice smaller/brighter; formant down makes a voice deeper/richer.
- Drive can add edge and character.

Implication for Super Vox:

- Minion should combine upward pitch/formant movement with anti-harsh control.
- Monster should combine downward pitch/formant movement with controlled growl, mud cleanup, and intelligibility presence.
- The implementation must be original and V2-safe, not a copy of proprietary algorithms.

### Vocoder / Robot

Sources:

- Ableton Live 12 Audio Effect Reference, Vocoder section: https://www.ableton.com/en/manual/live-audio-effect-reference/

Findings used:

- A vocoder combines carrier frequency content with modulator amplitude contours.
- The classic architecture uses band-pass filter banks for both carrier and modulator.
- Important controls include carrier type, unvoiced support for pitchless consonants, number of bands, range, bandwidth, gate, depth, attack/release, formant shifting, and dry/wet.

Implication for Super Vox:

- Robot should be a lightweight internal vocoder-style processor using band envelopes from the voice and an internal synthetic carrier.
- Add an unvoiced/noise path so S/F/CH-like consonants remain audible.
- Avoid making the mode only bitcrush or ring modulation.

## Plugin Doctor / Reference Plugin Availability

Detected locally:

- `/Applications/PluginDoctor.app`
- `/Library/Audio/Plug-Ins/Components/PluginDoctor.component`
- `/Library/Audio/Plug-Ins/VST3/PluginDoctor.vst3`
- `/Library/Audio/Plug-Ins/VST/PluginDoctor.vst`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Pro.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Artist.component`
- `/Library/Audio/Plug-Ins/VST3/Auto-Tune Pro.vst3`
- `/Library/Audio/Plug-Ins/Components/MVocoder.component`
- `/Library/Audio/Plug-Ins/Components/Vocoder V.component`
- `/Applications/Arturia/Vocoder V.app`

Not detected:

- Little AlterBoy AU/VST/VST3 binary was not found in the scanned local plug-in paths, although `/Applications/Soundtoys` exists.

Automation note:

- Plugin Doctor is present, but no reliable CLI automation path was found for this pass. A4 therefore uses a dedicated internal blackbox-style probe for SuperVox Special FX measurements: frequency-band response, bypass/null, pitch/formant direction, low-buffer stability, boundary jumps, finite samples, and rough timing.
- Commercial reference plug-ins were not loaded or reverse engineered. Their official functional intent informed the design only.

## SuperVox A4 Design Implications

Telephone:

- Cascaded narrowband filtering around the old telephone voice band.
- Mid-forward presence and controlled asymmetric saturation.

Electric:

- Fast pitch-grid-style electronic layer using a lightweight monophonic pitch tracker and quantized internal carrier.
- V2 limitation: not full pitch-correction; designed for live-safe electronic vocal color.

Minion:

- V2-safe upward pitch-shift illusion plus upward formant/presence shaping.
- Anti-harsh control above the sibilance zone.

Monster:

- V2-safe downward pitch-shift illusion plus darker formant shaping.
- Controlled growl, low-mid cleanup, and intelligibility presence.

Robot:

- Lightweight vocoder-style bank: voice envelopes modulate internal saw/pulse/noise carrier bands.
- Unvoiced/noise support preserves consonants.

What is intentionally not copied:

- No proprietary code or parameter curves.
- No attempt to clone Auto-Tune, Little AlterBoy, Ableton Vocoder, MVocoder, or Vocoder V.
- No external plug-in dependency inside Super Vox.

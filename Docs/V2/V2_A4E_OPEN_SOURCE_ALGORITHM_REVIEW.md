# Super Vox V2 A4-E Open Source Algorithm Review

## Goal

A4-E replaces the bad hand-rolled pitch/formant illusion used by Monster, Minion, Funhouse, and Electric. The replacement must be cleaner, mono-safe, commercially shippable, and realtime-safe enough for low-buffer Super Vox use.

The UI fix is separate: UI1 collapsed preset selector must show only the selected name. Descriptions can remain in the opened preset menu, not under the collapsed main-bar selection.

## Current Root Cause

The A4-D pitch path is a modulation-delay pitch shifter with two moving delay taps and per-channel state. That style can create combing, moving-window artifacts, chorus-like smear, and consonant loss, especially on speech. It also makes Electric too much like a synthetic layer instead of true correction on the voiced signal.

The A4-D UI regression came from adding `selectedSubtitle` drawing to `PresetComboBox::drawPresetSummary()`, which placed suitability/description text inside the collapsed UI1 top preset selector.

## Candidate Review

### A. Signalsmith Stretch

- Source: https://github.com/Signalsmith-Audio/signalsmith-stretch
- Documentation: https://signalsmith-audio.co.uk/code/stretch/
- License: MIT.
- Commercial shipping: YES, with copyright/license notice retained.
- Dependencies: `signalsmith-linear`, also MIT.
- Latency: spectral pitch shifting, configurable block/interval. Not zero latency, but controllable and suitable for special effect modes if configured cheaper/smaller and processed as a linked stereo block.
- CPU risk: moderate. Use split computation and small channel count. Validate with low-buffer and realtime stress probes.
- Integration effort: low to medium. Header-only C++ path with a small dependency.
- Expected quality: significantly cleaner than modulation-delay pitch shifting for the requested Monster/Minion/Funhouse pitch effects.
- Recommended use: chosen for Monster, Minion, Funhouse, and as the pitch-transform part of Electric.

### B. Rubber Band Library

- Source: https://breakfastquay.com/rubberband/
- License summary: open-source version is GPL; proprietary commercial apps require a commercial license.
- Commercial shipping: NO for direct bundled use without buying commercial license.
- Latency: mature and high quality, but integration and licensing are heavier.
- CPU risk: moderate.
- Integration effort: medium/high.
- Expected quality: high.
- Recommended use: reference/evaluation only unless a commercial license is acquired. Not integrated in A4-E.

### C. WORLD Vocoder

- Source: https://github.com/mmorise/World
- License: modified BSD.
- Commercial shipping: YES, with license conditions retained.
- Latency: analysis/synthesis oriented. Can be high quality, but realtime plugin integration needs careful buffering and voiced/unvoiced handling.
- CPU risk: medium/high for live low-buffer use.
- Integration effort: high.
- Expected quality: strong for speech transformation and robot/formant research.
- Recommended use: future robot/formant research candidate, not the A4-E minimal integration path.

### D. ReIm

- Source: https://github.com/nakakq/reim
- License: MIT.
- Commercial shipping: YES, with copyright/license notice retained.
- Latency: explicitly realtime WORLD-like analysis/synthesis.
- CPU risk: unknown until profiled in this codebase.
- Integration effort: medium/high because it would introduce a new analysis/synthesis architecture.
- Expected quality: promising for Robot/talkbox/vocoder and formant-aware work.
- Recommended use: future robot/vocoder candidate. For A4-E, keep Robot as internal self-vocoder/talkbox to avoid a large architecture jump.

### E. STFT Pitch Shift / Other Permissive C++ Implementations

- License: depends on project.
- Commercial shipping: UNKNOWN until each candidate is reviewed.
- Latency: algorithm dependent.
- CPU risk: algorithm dependent.
- Integration effort: unknown.
- Expected quality: usually below mature libraries unless carefully implemented.
- Recommended use: fallback only. A4-E chooses Signalsmith Stretch instead.

### F. Existing Local Plugins / Blackbox References

- Auto-Tune Pro/Artist, MVocoder, Vocoder V, or similar local plugins may be useful for listening reference only.
- Runtime dependency: NO.
- Code copying: NO.
- Recommended use: reference concepts and listening comparison only.

## Auto-Tune Concept Reference

Antares Auto-Tune manuals describe hard effect behavior around Retune Speed, Humanize/Flex-Tune, Key/Scale, Formant, and Tracking. For SuperVox Electric, the A4-E interpretation is:

- stable F0 tracking with confidence and octave guard,
- chromatic nearest-note target when key/scale metadata is unavailable,
- very fast retune,
- low humanize,
- preserve consonants without obvious dry vocal layering,
- use the clean pitch engine for the voiced signal instead of a chorus/delay illusion.

Primary manual reference: https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_X_User_Guide_Version_10.3.1.pdf

## Final License Decision

The chosen pitch/formant engine for A4-E is Signalsmith Stretch plus Signalsmith Linear. Both are MIT-licensed and can ship commercially if license notices are retained.

Rubber Band is rejected for runtime integration in A4-E because the open-source path is GPL and a commercial license has not been acquired.

WORLD and ReIm remain valid future research candidates, especially for higher-quality speech vocoder/robot work, but are too large for this surgical A4-E repair.

## Implementation Plan

1. Vendor minimal Signalsmith headers and MIT license files under `ThirdParty/signalsmith-stretch/`.
2. Replace Monster/Minion/Funhouse pitch shifting with a linked stereo Signalsmith block processor.
3. Use one clean pitch engine core for Monster, Minion, and Funhouse.
4. Use the same pitch engine for Electric correction, with chromatic F0 target from the existing lightweight tracker.
5. Keep Telephone untouched.
6. Keep Robot internal for A4-E, retuned for clearer talkbox/self-vocoder speech without white-noise bed or dry leakage.
7. Verify low-buffer/realtime probes and AU validation.

# Super Vox V2 A2-B AI Denoise Research Notes

Scope: design reference only. No external code or new model is copied into Super Vox in this pass.

## Sources Checked

- RNNoise paper: https://arxiv.org/abs/1709.08243
- RNNoise reference repository: https://github.com/xiph/rnnoise
- DeepFilterNet repository: https://github.com/Rikorose/DeepFilterNet
- DeepFilterNet Interspeech 2023 demo paper: https://www.isca-archive.org/interspeech_2023/schroter23b_interspeech.pdf
- WebRTC noise suppression API reference: https://chromium.googlesource.com/external/webrtc/+/ad34dbe934/webrtc/modules/audio_processing/ns/noise_suppression.h
- Frequency-domain de-essing paper: https://pub.dega-akustik.de/DAGA_2017/data/articles/000071.pdf

## 1. Voice Activity / Speech Confidence

RNNoise is useful as a concept because it combines classic DSP features with learned critical-band gain estimation. The important design point for Super Vox is not to add a model immediately, but to separate speech confidence from noise confidence before deciding how much attenuation is safe. WebRTC noise suppression also exposes separate analyze/process stages plus prior speech probability and frequency-bin noise estimates, which supports the A2 idea that the AI frontend should learn noise first and apply reduction second.

## 2. Noise Floor Tracking

For Streamer, tracking should react faster to stable background noise but avoid learning active consonants or dry voice body as noise. For Music, floor tracking must be slower and more skeptical because quiet singing, breath, phrase tails, and room tail can look noise-like in simple RMS logic.

## 3. Critical-Band / Spectral Gain Smoothing

RNNoise estimates ideal gains in critical bands. DeepFilterNet uses ERB-scaled gains for coarse envelope reconstruction. For Super Vox, the low-cost future direction is a small critical-band style gain table rather than a single full-band cleanup gain. Gain changes must be smoothed across both time and frequency to avoid the A2 residual risk: brightness shifts and compression-like envelope movement.

## 4. Pitch / Harmonic Protection

DeepFilterNet protects periodic voiced speech by using deeper processing where periodicity matters most. For Super Vox V2, a model-free interim approach should treat stable periodic or vowel-like regions as protected dry voice body and avoid high-band-only decisions that make the voice brighter or flatter.

## 5. Musical Onset / Breath / Tail Protection

A2 legacy Music probe failures point to onset, breath, and quiet-singing sensitivity. A Music-safe denoise curve should use transient and tail protection before deciding a region is non-vocal noise. This is especially important for vocal stems where breath and consonant air are part of expression, not a defect.

## 6. Dynamic De-Essing Without Dulling Air

The frequency-domain de-essing paper is relevant because it compares sibilant-band energy to average signal level instead of relying only on an absolute threshold. It also uses automatically tuned narrow reduction plus broader high-band hiss control. For Super Vox, the safe concept is event-based de-essing around roughly 4-9 kHz when S/T/SH bursts are detected, while measuring 12 kHz+ retention outside bursts. Avoid global high-shelf cuts and avoid broadband compression triggered by esses.

## 7. Realtime Feasibility

The current pass should stay offline/test-only. A future production implementation can remain realtime-safe if it uses prepared buffers, fixed-size filter states, per-block or per-frame band energy, smoothed gain coefficients, no locks, no file I/O, and no heap allocation in `process()`. Adding an external model is a later architecture decision, not part of A2-B.

## A2-B Design Takeaway

For the listening package, render current A2 exactly, then compare it against offline-only candidate curves:

- Sibilance-safe candidate: relative sibilance event detection, narrow 4-9 kHz attenuation, 12 kHz+ air preserved.
- Music-smooth candidate: gentler Music cleanup after current A2 to audition less brightness/compression movement.
- Streamer-strong candidate: stronger low-level noise reduction outside detected speech, with conservative high-band handling.

These candidates are for listening decisions only and should not replace production A2 without user approval.

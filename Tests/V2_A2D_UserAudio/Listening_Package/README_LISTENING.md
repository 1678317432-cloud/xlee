# Super Vox V2 A2-D Listening Package

Path: `Tests/V2_A2D_UserAudio/Listening_Package`

This package contains three level-matched comparison renders per user audio clip:

- `AI_OFF`: dry reference through the blackbox renderer input path.
- `AI_ON_A2C`: preserved pre-A2D reference render.
- `AI_ON_A2D`: current A2-D render after the Music AI over-compression fix.

Listening checklist:

1. Music AI no longer presses down the vocal.
2. High-frequency air is preserved.
3. Upper mids feel clearer and less covered.
4. Transients/front edges remain alive.
5. Noise is still reduced enough for the mode.
6. S/T/SH are less painful.
7. There is no lisp or blanket dullness.
8. Streamer mode remains usable.

Coarse analysis deltas versus `AI_OFF` in dB. These numbers are only listening aids; final approval must come from listening.

| Stem | Variant | Active RMS | 10k+ Air | 2-5k Upper Mid | 5.6-9.2k Sibilance |
|---|---:|---:|---:|---:|---:|
| music_drop_main_vocal_yongyuan | AI_OFF | +0.000 | +0.000 | +0.000 | +0.000 |
| music_drop_main_vocal_yongyuan | AI_ON_A2C | -0.000 | -0.718 | -0.034 | -0.319 |
| music_drop_main_vocal_yongyuan | AI_ON_A2D | +0.000 | -0.505 | -0.031 | -0.251 |
| music_main_voice_yongsheng | AI_OFF | +0.000 | +0.000 | +0.000 | +0.000 |
| music_main_voice_yongsheng | AI_ON_A2C | -0.113 | -1.947 | -0.929 | -1.682 |
| music_main_voice_yongsheng | AI_ON_A2D | +0.000 | -0.838 | -0.326 | -0.730 |
| music_unfixed_zhi_ai_yu_shi | AI_OFF | +0.000 | +0.000 | +0.000 | +0.000 |
| music_unfixed_zhi_ai_yu_shi | AI_ON_A2C | +0.000 | -0.708 | -0.230 | -0.504 |
| music_unfixed_zhi_ai_yu_shi | AI_ON_A2D | -0.000 | -0.543 | -0.184 | -0.448 |
| streamer_clean_dry_2_gansheng | AI_OFF | +0.000 | +0.000 | +0.000 | +0.000 |
| streamer_clean_dry_2_gansheng | AI_ON_A2C | -0.000 | -0.505 | -0.030 | -0.199 |
| streamer_clean_dry_2_gansheng | AI_ON_A2D | -0.000 | -0.583 | -0.036 | -0.236 |
| streamer_demo_vv_demo | AI_OFF | +0.000 | +0.000 | +0.000 | +0.000 |
| streamer_demo_vv_demo | AI_ON_A2C | -0.000 | -1.140 | -0.378 | -0.864 |
| streamer_demo_vv_demo | AI_ON_A2D | +0.000 | -1.359 | -0.464 | -1.054 |

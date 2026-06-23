# Super Vox V2 A2-B User Audio Analysis Summary

All metrics compare rendered AI variants against the level-matched `AI_OFF` reference for the same source clip.

| Clip | Comparison | S bursts | Sib avg dB | 12k+ air dB | Vocal dB | Crest dB | Onset dB | Tail dB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| streamer_clean_dry_2_gansheng | AI_ON_A2 | 36 | -1.539 | -2.407 | -0.000 | 0.154 | -0.185 | -0.557 |
| streamer_clean_dry_2_gansheng | AI_ON_A2_SIBILANCE_SAFE | 36 | -1.634 | -2.419 | -0.000 | 0.152 | -0.186 | -0.565 |
| streamer_clean_dry_2_gansheng | AI_ON_A2_MUSIC_SMOOTH | 36 | -1.155 | -1.675 | -0.000 | 0.112 | -0.134 | -0.404 |
| streamer_clean_dry_2_gansheng | AI_ON_A2_STREAMER_STRONG | 36 | -1.452 | -2.521 | 0.001 | -0.020 | -0.137 | -0.569 |
| streamer_demo_vv_demo | AI_ON_A2 | 53 | -1.548 | -2.135 | 0.001 | -0.334 | 0.045 | -0.508 |
| streamer_demo_vv_demo | AI_ON_A2_SIBILANCE_SAFE | 53 | -1.678 | -2.142 | 0.001 | -0.356 | 0.044 | -0.527 |
| streamer_demo_vv_demo | AI_ON_A2_MUSIC_SMOOTH | 53 | -1.174 | -1.509 | 0.000 | -0.262 | 0.032 | -0.377 |
| streamer_demo_vv_demo | AI_ON_A2_STREAMER_STRONG | 53 | -1.245 | -2.138 | 0.001 | -0.468 | 0.101 | -0.498 |
| music_unfixed_zhi_ai_yu_shi | AI_ON_A2 | 30 | -1.120 | -0.521 | 0.000 | 0.520 | -0.075 | -0.083 |
| music_unfixed_zhi_ai_yu_shi | AI_ON_A2_SIBILANCE_SAFE | 30 | -1.255 | -0.522 | 0.000 | 0.365 | -0.080 | -0.094 |
| music_unfixed_zhi_ai_yu_shi | AI_ON_A2_MUSIC_SMOOTH | 30 | -0.883 | -0.393 | 0.000 | 0.063 | -0.056 | -0.069 |
| music_unfixed_zhi_ai_yu_shi | AI_ON_A2_STREAMER_STRONG | 30 | -0.724 | -1.204 | 0.000 | 0.085 | -0.065 | -0.302 |
| music_main_voice_yongsheng | AI_ON_A2 | 61 | -1.704 | -2.656 | 0.000 | -1.938 | -0.147 | -0.427 |
| music_main_voice_yongsheng | AI_ON_A2_SIBILANCE_SAFE | 61 | -1.933 | -2.666 | 0.000 | -1.934 | -0.148 | -0.444 |
| music_main_voice_yongsheng | AI_ON_A2_MUSIC_SMOOTH | 61 | -1.299 | -1.783 | 0.000 | -1.265 | -0.103 | -0.307 |
| music_main_voice_yongsheng | AI_ON_A2_STREAMER_STRONG | 61 | -0.696 | -2.071 | 0.000 | -0.681 | -0.050 | -0.239 |
| music_drop_main_vocal_yongyuan | AI_ON_A2 | 34 | -1.433 | -0.278 | 0.000 | 0.917 | 0.000 | -0.191 |
| music_drop_main_vocal_yongyuan | AI_ON_A2_SIBILANCE_SAFE | 34 | -1.566 | -0.283 | -0.000 | 0.918 | 0.000 | -0.193 |
| music_drop_main_vocal_yongyuan | AI_ON_A2_MUSIC_SMOOTH | 34 | -1.093 | -0.221 | 0.000 | 0.658 | 0.000 | -0.137 |
| music_drop_main_vocal_yongyuan | AI_ON_A2_STREAMER_STRONG | 34 | -0.730 | -0.946 | -0.000 | 0.246 | 0.003 | -0.309 |

Interpretation notes:

- Negative sibilance-band numbers mean the rendered version has less 4-9 kHz energy during detected S/T/SH-like bursts.
- 12k+ air should stay near 0 dB outside detected sibilance bursts; large negative values suggest dulling.
- Vocal, onset, tail, and crest deltas are measurement aids only. Final approval still requires user listening.

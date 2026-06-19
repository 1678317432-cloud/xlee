# Handoff To New Codex

This file is the compact, authoritative handoff for continuing Super Vox and SuperBass work from a fresh Codex account/session.

Do not read old Codex threads. Work from local project files, source code, reports, renders, and screenshots.

## Immediate Rules

- Super Vox V1 is near DSP freeze.
- Current priority is no longer DSP.
- Next Super Vox task is final UI polish.
- UI polish must not change DSP, AI, presets, routing, APVTS IDs, parameter ranges, preset names/descriptions, or sound.
- Do not paste long logs, old thread text, screenshots as text, or base64 payloads into prompts.
- Some old probes may fail if their thresholds no longer match the newer intended behavior. Inspect latest reports before changing sound.

## Project Paths

Super Vox current project:

`/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/super-vox`

SuperBass is a separate low-frequency plugin project in the same user development history. A new Codex should locate the current SuperBass project path from local workspace/files before editing. Do not guess or edit an old copy without confirming with the user or local evidence.

## Super Vox Purpose

Super Vox is a Super Audio vocal plugin for fast, polished live mic and vocal processing.

Product positioning:

- AI live-streamer voice optimizer plus music vocal polish.
- Main promise: one click, better voice.
- V1 target: early access / first playable product with stable core sound, presets, AI frontend, Smart Mic Level, OBS/plugin base use, and final UI polish.

Primary users:

- Streamers using OBS / Logic / DAW live monitoring.
- Singers and creators who want quick finished vocal tone.
- Users who need mic centering and practical cleanup without engineering knowledge.

## Super Vox Current V1 Status

V1 is near DSP freeze.

Completed or implemented:

- Core DSP / SuperDSPBase.
- AI Frontend cleanup, detector, Music denoise, adaptive high-cut.
- Smart Mic Level as global input-stage calibration.
- Music Mode denoise.
- Music Noise Assist.
- Extreme Noise Assist.
- Adaptive High Cut.
- Streamer Mode tuning.
- Music Mode and Streamer Mode preset system.
- User preset save/load through existing preset menu.
- Factory preset set.
- Factory renders.
- One-sided mic centering and hold behavior.
- Right-only input Music Mode noise fix.
- Wet-tail protection.
- Low-buffer realtime / bitcrush artifact pass.
- Realtime bitcrush fixes.
- Validation probes.
- AU/VST3 build path and `auval` passing.
- VST2 OBS test investigation/report exists, but OBS Native Filter is deferred.

Current priority:

- Final UI polish only.

## Authoritative Super Vox Signal Chain

This chain is authoritative unless source code later proves otherwise:

```text
Host Input / Mic
-> Channel Normalization
-> Input Meter pre input gain
-> Input Gain
-> Smart Mic Level
-> AI Frontend cleanup / detector / adaptive high-cut / Music denoise
-> Core DSP / SuperDSPBase
-> Optional Tube Pre-Warm
-> Main De-Esser / Hidden DS
-> Routable Modules:
   EQ / Compressor / Air / Smart EQ-Resonance Tamer / Tape
-> Parallel / Wide / Space Stage
-> Post-Space Glue
-> Gold Clip / Clipper
-> Master Limiter + Auto Gain
-> Sanitize / Dry Safety Restore
-> Output Gain
-> Output Meter
-> Host Output
```

Do not reorder this chain during UI work.

## Super Vox V1 Freeze Rules

Default assumption: do not change sound.

DSP changes are allowed only for:

1. Critical bug.
2. Validation failure.
3. Explicit user approval.

Do not:

- Modify DSP casually.
- Modify AI Frontend casually.
- Modify presets casually.
- Modify Smart Mic casually.
- Modify AutoGain casually.
- Modify Music denoise behavior casually.
- Modify Space/Reverb balance casually.
- Retune presets casually.
- Change UI layout during DSP work.
- Change routing.
- Change preset names/descriptions without user approval.
- Make Music Mode behave like Streamer Mode.
- Let wet tails be pulled by gain, AI, gate, or AutoGain.
- Break mono input centering.
- Break true stereo preservation.
- Change APVTS IDs or parameter identity.

UI work must never silently change sound.

## User Sound Philosophy

Target sound:

- Expensive.
- Modern.
- Emotional.
- Open top end.
- Transparent.
- Deep.
- Wide.
- Polished.

Avoid:

- Dull.
- Sterile.
- Over-compressed.
- Over-denoised.
- Obvious AI artifacts.
- Obvious gating.
- Harsh upper mids.

If a technical improvement hurts musicality, preserve musicality.

## AI Frontend Rules

AI Frontend sits after Input Gain and Smart Mic Level, before Core DSP.

Rules:

- AI Frontend is not a UI feature toggle only; it is part of the processing frontend.
- Adaptive high-cut must remain noise-aware, slow, and smooth.
- Clean input should stay open around 20 kHz.
- Moderate noise can move high-cut toward around 18 kHz.
- Heavy noise can move high-cut toward around 16 kHz.
- Do not lower below 16 kHz without explicit approval.
- Do not make high-cut zipper, flicker, pump, or dull the vocal.
- Do not control wet tails from wet tail energy.

## Smart Mic Level Rules

Smart Mic Level is a global input-stage calibration module, not an AI Enhanced-only feature.

Placement:

```text
Input Gain -> Smart Mic Level -> AI Enhanced / Low Latency / other processing path
```

Rules:

- It must work before both AI Enhanced and Low Latency paths.
- Streamer profile can actively calibrate bad mic gain slowly.
- Music profile is conservative / safety-only.
- Low Latency profile is light and CPU-safe.
- Noise Safe profile must avoid boosting noise.
- Startup must not jump louder.
- First 2-4 seconds should be neutral or nearly neutral.
- After calibration, gain should set and hold, not chase phrases.
- After long silence, reset/re-detect gently.
- Do not pull reverb/delay/space tails.

## Music Mode Denoise Rules

Music Mode must stay musical.

Normal Music Mode:

- Conservative cleanup.
- Preserves breaths.
- Preserves quiet singing.
- Preserves emotional dynamics.
- Gentle expansion only.
- No hard gate.

Music Noise Assist:

- Triggered only when the detector finds clearly noisy environment.
- Can moderately increase cleanup, high-frequency noise control, and threshold.
- Must fade in/out smoothly with hysteresis.
- Must preserve vocal onsets, first syllables, breaths, quiet consonants, phrase endings, and wet tails.

Extreme Music Noise Assist:

- Only for truly extreme sustained noise.
- May move closer to Streamer cleanup strength, but must not become destructive.

Known caution:

- Some Music denoise probes still have residual failures around breath/tail/onset thresholds after the low-buffer pass. Do not blindly over-retune; read `Docs/Phase4/LowBufferRealtimeFix/LOW_BUFFER_REALTIME_FIX_REPORT.md` and Music Noise reports first.

## Streamer Mode Rules

Streamer Mode is practical, dry, close, clear, and usable for livestream/OBS.

Rules:

- Clarity and penetration are more important than beauty.
- Keep reverb/delay/space very small unless preset specifically requires more.
- No obvious music-style wet vocal.
- Strong intelligibility.
- Controlled low-mid body.
- No harshness, boominess, swallowed words, or hard gate.
- Do not boost 2 kHz in streamer presets.
- De-essing/noise control should monitor roughly 3 kHz to 10 kHz where needed.
- Low Latency / Zero Lag Game must keep low-latency mode enabled.

## Preset System Rules

Preset interaction lives inside the existing preset selector/dropdown only.

Do not add:

- New preset panel.
- New permanent Save button.
- New visible UI module.
- Layout changes for preset saving.

Allowed menu items:

- `Save Current As User Preset...`
- `Open Preset Folder...`
- `Factory Presets`
- `User Presets`

Factory menu item text:

- Opened menu can show `Name | Suitability | Description`.
- Closed selector must show only the localized preset name.

User presets:

- Closed selector shows only user preset name.
- Save opens a small modal/native name dialog.
- Same-name save in the same mode folder must prompt Replace / Cancel.
- Replace overwrites only the user preset in the current mode.
- Cancel must not save or silently duplicate.
- Same-name Music and Streamer user presets are separate.
- Factory preset files/names must never be overwritten.
- `Open Preset Folder...` opens/creates the current mode user preset folder.

User preset folders:

- Streamer: `~/Library/Super Audio/Super Vox/Presets/Streamer/`
- Music: `~/Library/Super Audio/Super Vox/Presets/Music/`

## Factory Preset List

Streamer Mode:

| ID | Chinese | English | Suitability | Description |
|---|---|---|---|---|
| `streamer_live_ready` | 一键开播 | Live Ready | 通用 / All | 直播连麦，插麦即用 / Go live with one click |
| `streamer_pure_voice` | 清透原声 | Pure Voice | 通用 / All | 保留原声，轻微美化 / Natural voice, lightly polished |
| `streamer_radio_body` | 厚声电台 | Radio Body | 男声 / Male | 更厚更近，电台质感 / Thicker, closer broadcast tone |
| `streamer_bright_cut` | 亮声穿透 | Bright Cut | 通用 / All | 声音更亮，更清楚 / Clearer voice with more presence |
| `streamer_noise_safe` | 嘈杂稳播 | Noise Safe | 通用 / All | 降低杂音，不吞字 / Cleaner sound without cutting words |
| `streamer_zero_lag_game` | 游戏低延迟 | Zero Lag Game | 通用 / All | 游戏连麦，低延迟稳定 / Low-latency voice for gaming |

Music Mode:

| ID | Chinese | English | Suitability | Description |
|---|---|---|---|---|
| `music_hit_vocal` | 爆款主唱 | Hit Vocal | 通用 / All | 流行翻唱，成品感强 / Polished pop vocal, ready fast |
| `music_viral_pop` | 网感热歌 | Viral Pop | 女声 / Female | 更甜更抓耳，网感更足 / Sweet, catchy viral vocal |
| `music_sweet_air` | 甜嗓空气 | Sweet Air | 女声 / Female | 高频更甜，更通透 / Sweeter top end, more air |
| `music_close_emotion` | 贴脸情歌 | Close Emotion | 通用 / All | 更近更细腻，情绪感强 / Intimate vocal with more emotion |
| `music_rap_forward` | 说唱硬顶 | Rap Forward | 男声 / Male | 人声靠前，更有冲击 / Forward vocal with more impact |
| `music_hype_shout` | 喊麦炸场 | Hype Shout | 男声 / Male | 直播热场，气势更足 / Big energy for live hype |
| `music_wide_anthem` | 大空间主唱 | Wide Anthem | 女声 / Female | 空间更宽，氛围更大 / Wide space and bigger atmosphere |
| `music_vintage_glue` | 复古胶水 | Vintage Glue | 通用 / All | 更厚更稳，模拟质感 / Thicker tone with analog glue |

## Current Preset Mapping Notes

Important current mappings and refinements:

- Fresh instance opens `Streamer Mode -> Live Ready`.
- First entry to Music loads `Music Mode -> Hit Vocal`.
- `Live Ready / 一键开播`: very dry; Space around 1%.
- `Hit Vocal / 爆款主唱`: xlee-based tone, Space around 10%.
- `Viral Pop / 网感热歌`: GO 85%; Tube fixed to `0.177` in the later Music noise effectiveness pass.
- `Zero Lag Game / 游戏低延迟`: actual low-latency / Beast path enabled.
- `Close Emotion / 贴脸情歌`: replaced by xlee preset 6 in the refinement pass.
- `Hype Shout / 喊麦炸场`: replaced by xlee preset 7 in the refinement pass.
- `Radio Body / 厚声电台`: should be thick/magnetic, less poking in 2 kHz area.
- `Pure Voice / 清透原声`: slightly more transparent/airy, not harsh.

Historical xlee mappings:

- xlee preset 1 -> `Hit Vocal / 爆款主唱`
- xlee preset 2 -> `Close Emotion / 贴脸情歌` during bugfix pass, later replaced by xlee preset 6
- xlee preset 3 -> `Viral Pop / 网感热歌`
- xlee preset 4 -> `Rap Forward / 说唱硬顶`
- xlee preset 5 -> `Vintage Glue / 复古胶水`
- xlee preset 6 -> `Close Emotion / 贴脸情歌`
- xlee preset 7 -> `Hype Shout / 喊麦炸场`

## Known Fixed Super Vox Bugs

Fixed or addressed:

- Logic stereo track input 1-2 with mic on input 2: right-only dry vocal now centers.
- Left-only mic input now centers.
- One-sided mic lock holds through quiet gaps and does not revert to one side.
- True stereo input is preserved.
- Music Mode right-only input left-ear electrical noise investigated/fixed.
- Low-buffer/live monitoring bitcrush artifact pass completed.
- Smart Mic Level startup jump avoided.
- Smart Mic Level is independent of AI Enhanced and also works before Low Latency.
- `Zero Lag Game` enables low-latency mode.
- AI Enhanced / Low Latency button highlight mapping fixed.
- Preset closed label shows only preset name.
- User preset same-name replacement prompt added.
- Factory preset names cannot be overwritten by user preset save.
- Wet tails protected from dry-referenced AutoGain / cleanup-style pulls.

## Super Vox Validation Commands

Build:

```bash
make -C Builds/Mac -j8
```

AU validation:

```bash
auval -v aufx SVox SuAu
```

Use the project-local CMake path recorded in `Builds/Mac/CMakeCache.txt` if CMake is not available globally.

Important probes:

```bash
Builds/Mac/SuperVoxSmartMicLevelProbe
Builds/Mac/SuperVoxWetTailGainProbe
Builds/Mac/SuperVoxLowBufferProbe
Builds/Mac/SuperVoxLowBufferRealtimeStressProbe
Builds/Mac/SuperVoxRealtimeBitcrushArtifactProbe
Builds/Mac/SuperVoxMusicDenoiseEffectivenessProbe
Builds/Mac/SuperVoxMusicNoiseAssistProbe
Builds/Mac/SuperVoxMusicExtremeNoiseAssistProbe
Builds/Mac/SuperVoxAdaptiveHighCutProbe
Builds/Mac/SuperVoxRightOnlyInputMusicNoiseProbe
Builds/Mac/SuperVoxOneSidedMicHoldProbe
Builds/Mac/SuperVoxChannelRoutingProbe
Builds/Mac/SuperVoxUserPresetProbe
Builds/Mac/SuperVoxZeroLagPresetProbe
Builds/Mac/SuperVoxSpaceTailAiProbe
Builds/Mac/SuperVoxPresetBugfixSanityProbe
```

Factory render pass:

```bash
Builds/Mac/SuperVoxFactoryPresetRenders
```

Some old probes may fail if their old thresholds no longer match the new intended behavior. If so, inspect reports before changing sound.

## Important Super Vox Reports

Latest and high-priority reports:

- `Docs/Phase4/LowBufferRealtimeFix/LOW_BUFFER_REALTIME_FIX_REPORT.md`
- `Docs/Phase4/MusicNoiseEffectiveness/MUSIC_NOISE_EFFECTIVENESS_REPORT.md`
- `Docs/Phase4/MusicDenoiseFix/MUSIC_DENOISE_FIX_REPORT.md`
- `Docs/Phase4/MusicThicknessExtremeNoise/MUSIC_THICKNESS_EXTREME_NOISE_REPORT.md`
- `Docs/Phase4/MusicRightOnlyInputNoise/MUSIC_RIGHT_ONLY_INPUT_NOISE_REPORT.md`
- `Docs/Phase4/OneSidedMicHold/ONE_SIDED_MIC_HOLD_REPORT.md`
- `Docs/Phase4/AdaptiveHighCut/ADAPTIVE_HIGH_CUT_REPORT.md`
- `Docs/Phase4/DryReferencedAutoGain/DRY_REFERENCED_AUTOGAIN_REPORT.md`
- `Docs/Phase4/PresetRefinementPass/PRESET_REFINEMENT_PASS_REPORT.md`
- `Docs/Phase4/PresetBugfixPass/PRESET_BUGFIX_PASS_REPORT.md`
- `Docs/Phase4/FinalPresetStatePass/FINAL_PRESET_STATE_PASS_REPORT.md`
- `Docs/Phase4/FACTORY_PRESET_SYSTEM_REPORT.md`
- `Docs/Phase4/PRESET_SAVE_SYSTEM_REPORT.md`
- `Docs/OBS/SUPER_VOX_VST2_OBS_TEST_REPORT.md`

Render paths:

- Latest factory renders: `Docs/Phase4/FactoryPresets/Renders/`
- Low-buffer JSON: `Docs/Phase4/LowBufferRealtimeFix/`
- Visual handoff screenshots: `Docs/VisualHandoff/screenshots/`
- Visual references: `Docs/VisualHandoff/refs/`

## Super Vox Versions

V1:

- Early access / first playable version.
- Core sound, presets, AI, Smart Mic, OBS/plugin base experience, final UI polish.

V2:

- Official license-key version.
- Add online license activation system.
- Add basic special streamer DSP effects inside Streamer Mode presets.
- Do not redesign main UI.
- Use DSP + presets to expose special effects.

V3:

- Subscription / platform version.
- Add monthly subscription.
- Open third-party AI voice changer / Voice Mod integration.
- Support user-importable compatible voice packs through controlled `.svmod`-style system.

## Super Vox Licensing Notes For V2

V2 should use simple buyout license-key activation, not subscription.

Flow:

```text
purchase
-> generate license key
-> user enters key in plugin
-> plugin verifies over HTTPS
-> binds current device
-> stores signed/encrypted local activation token
-> offline grace 7-14 days
-> later revalidation
```

Suggested server endpoints:

- `POST /activate`
- `POST /validate`
- `POST /deactivate`

Suggested tables:

- `licenses`
- `devices`
- `orders`

Do not require internet on every launch.

## Super Vox Future Ideas

Future AI Super Mode:

- Full-chain realtime decision system.
- EQ frequency decisions.
- Compression speed/amount decisions.
- Reverb/delay frequency avoidance against dry vocal.

Future V2 special FX:

- phone
- walkie-talkie
- robot
- radio distortion
- monster
- cartoon
- future/electro voice
- hype/shout effects

Future V3 Voice Mod:

- `.svmod` internal format.
- ONNX / RVC-ONNX compatibility first.
- No arbitrary executable code.
- No unauthorized real-person impersonation.
- User-importable voice packs.

## Super Vox Final UI Polish Next

UI final pass must not touch DSP, AI, presets, routing, APVTS IDs, or sound.

Do not redesign. Do not invent new layouts. Do not move modules without approval.

Goal: refinement, not redesign.

UI polish order:

1. Typography.
2. Alignment.
3. Spacing.
4. Scaling.
5. UI1 polish.
6. UI2 polish.
7. Meter polish.
8. GO ball polish.
9. Animation polish.
10. Screenshot validation.

Before touching UI:

- Create `Docs/UI/UI_FINAL_POLISH_AUDIT_REPORT.md`.
- Take screenshots before/after.
- Build and run `auval`.

UI pass must not touch:

- DSP.
- AI.
- Presets.
- Routing.
- APVTS IDs.
- Sound.

## SuperBass Context

SuperBass is a Super Audio low-frequency plugin project.

Core sound goal:

- UK bass / low-end enhancement.
- Big, thick, controlled, clean low-end.
- Punchy, weighty, wide/deep when needed.
- References include RBass / InfiniBase / Gold Clip / TrueVerb / Serum FX Diffusor style ideas.
- Target market can include UK Garage / Bass / House / Rap / Electronic producers.

Remembered main structure:

```text
Input -9 dB
-> Open
-> Space
-> Master
-> Output +9 dB
```

Open:

- Sub / Body parallel.
- SubHz / BodyHz.
- Punch / BassHead / Boom.
- Goal: volume, impact, harmonic low-end, transient body.

Space:

- Depth.
- Diffusor.
- Wide.
- Delay/all-pass/diffusion style depth/width.
- Should not smear low-end badly.

Master:

- Compressor / transient / clipper / EQ.
- Clipper should keep transient while controlling height.
- Reference Gold Clip / Standard Clip behavior.

Important SuperBass rules:

- Preserve module gain matching.
- Input/output loudness should stay balanced.
- Avoid harsh/fuzzy artifacts.
- Low end must feel big but controlled.
- UI should stay simple and not be randomly redesigned.
- VU should be traditional with 0 and +3 dB markings.
- Standard VU timing around 19-21 ms.
- Smile/global macro should control overall amount.
- UI layout should not be changed without user approval.

Known user preference:

- User cares heavily about texture, depth, width, transient, body, and polished UI.
- Do not over-simplify sound.
- Do not randomly change layout.
- Give Codex copy-pasteable instructions.

## What Not To Touch In The Next Super Vox Task

For final UI polish, do not touch:

- DSP algorithms.
- AI algorithms.
- Smart Mic Level algorithm.
- Factory preset snapshots.
- User preset save/load behavior.
- Routing.
- APVTS IDs or parameter ranges.
- Preset names/descriptions.
- OBS Native Filter work.
- VST2/OBS work.
- Licensing system.

## Next Step For New Codex

1. Read this handoff.
2. Read all latest Phase4 reports.
3. Do not modify DSP.
4. Generate UI audit report first:
   `Docs/UI/UI_FINAL_POLISH_AUDIT_REPORT.md`
5. Start UI final polish from typography/fonts.
6. Take screenshots before/after.
7. Never change sound during UI work.

Tomorrow begins the UI Final Polish phase. Do not continue DSP development from this handoff unless the user explicitly asks for a critical bug fix.

Suggested first prompt for the new Codex:

```text
Continue Super Vox from local files only.

Project path:
/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/super-vox

Read:
Docs/HANDOFF_TO_NEW_CODEX.md
Docs/Phase4/LowBufferRealtimeFix/LOW_BUFFER_REALTIME_FIX_REPORT.md
Docs/Phase4/FinalPresetStatePass/FINAL_PRESET_STATE_PASS_REPORT.md
Docs/UI_Visual_Guidelines.md

Task:
Create Docs/UI/UI_FINAL_POLISH_AUDIT_REPORT.md first. Then begin final UI polish from typography/fonts only. Do not change DSP, AI, presets, routing, APVTS IDs, or sound. Take screenshots before/after, build, run auval, and report short results.
```

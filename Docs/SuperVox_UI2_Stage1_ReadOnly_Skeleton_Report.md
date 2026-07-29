# SuperVox UI2 Stage 1 Read-Only Skeleton Report

## Baseline

- Branch: `ui/v2-ui2-stage1-readonly-skeleton`
- Stage 0 baseline: `ef391b20b5c00ac7591f301541ad8d9c242333c1`
- Non-UI authority: v2.003 DSP, AI, APVTS, preset/state and processor sources
- Scope: read-only UI2 skeleton only; no parameter writes, routing edits or host automation

## Implementation

Added 20 files under `WebUI/src/ui2/`:

- Shell/header: `ProPanelShell.tsx`, `AdvancedHeader.tsx`
- Data: `UI2ParameterSchema.ts`, `UI2ReadOnlyContext.tsx`
- Shared read-only controls: `ModuleCapsule`, `ParameterValue`, `ReadOnlyGlassKnob`, `ReadOnlyToggle`, `ReadOnlyChoice`
- Modules: EQ, compressor, air, smart correction, tape, parallel sends, space/delay/reverb, routing preview, width/tube and output utility
- UI2-only styling: `ui2.css`

Updated:

- `WebUI/src/App.tsx`: UI1/UI2 page state in one React application
- `WebUI/src/components/SignatureVisualPlaceholder.tsx`: one persistent shared SignatureScene for both pages
- `WebUI/src/bridge/superVoxNativeBridge.ts`: typed read-only UI2 snapshot
- `WebUI/src/i18n/zh.json`, `WebUI/src/i18n/en.json`: UI2 text in the existing locale system
- `Source/PluginEditor.cpp`, `Source/PluginEditor.h`: grouped APVTS plain/normalized snapshot generation

The UI follows the approved two-row Pro workstation structure. Blue and gold use identical geometry. The shared Orb and Wave remain visible behind dark glass modules.

## Parameter Schema

`UI2ParameterSchema` is derived from the existing v2.003 parameter declarations. It records ID, type, range, default, unit, formatter, module, preset persistence and `readOnlyStage: true`.

Special rules retained:

- `TUBE_MOD1` and `TUBE_MOD2` are displayed as one exclusive Tube state.
- Tube and Parallel views read the same `CRUSH_AMOUNT`.
- Space Macro, Delay Mix and Reverb Mix remain separate.
- Routing displays the real five-module order and cannot be dragged.
- Legacy `EQ_FREQUENCY` and `EQ_GAIN` remain in schema/snapshot but outside the main layout.
- Deleted Special FX modes are not reintroduced.

## Snapshot Bridge

C++ reads a coherent group of APVTS plain and normalized values and sends one `ui2Snapshot` with the existing UI-state payload. WebUI receives it through one read-only context.

There are no UI2 calls to `beginChangeGesture`, `setValueNotifyingHost`, `endChangeGesture` or any parameter-write bridge. The only UI2 button is Back, which changes page only.

Standalone verification showed live native values and the current preset (`热单主唱` / `Hit Vocal`), proving the panel is not rendering preset guesses or browser mock values.

## UI1 Regression

- Shared Orb shader SHA-256 unchanged: `6c97d004de5fe6110603a4806d7ab4f14ac2ab4b07febacbea0313f2125a4621`
- Shared Wave shader unchanged: `bcc6eb376028fbdb03e87a96150666e6c79a708260fbefbce6d2505287af1f5b`
- BorderBeam unchanged: `0183d2ca54c74c207e47fe3d9c10a0dd0f4e87e4f24fbe99da86a3ed5c14baef`
- Blue/Gold theme and MotionClock hashes unchanged
- Gold UI1 pixel difference: `0`
- Blue UI1 static-region difference: `0`; full-frame difference `162 / 2,073,600` pixels (`0.0078125%`) from the moving beam phase
- After 100 UI1/UI2 round trips, UI1 returned correctly with the same canvas

`Source/AI`, `Source/DSP`, `Source/Core`, `Source/Parameters`, `PluginProcessor.cpp` and `PluginProcessor.h` have zero diff from the Stage 0 baseline.

## Renderer And Performance

- Canvas count: `1`
- WebGL context count: `1`
- Canvas additions during 100 round trips: `0`
- Renderer/uTime continuity: same mounted SignatureScene
- Measured FPS: `120.19`
- Long Tasks: `0`
- Heap after warm-up and three 100-switch rounds:
  - `6,471,028`
  - `7,053,636`
  - `7,153,052`
  - `7,151,316` bytes
- Result: heap reached a plateau; no sustained growth

## Scale Validation

- DPR 1.0: CSS `1872 x 468`, backing store `1872 x 468`
- DPR 1.5: CSS `1872 x 468`, backing store `2808 x 702`
- Host 125% simulation: scale `0.8`, no body overflow
- Host 150% simulation: scale `0.666667`, no body overflow
- Module geometry remains fixed and scale-to-fit; no responsive reflow

## Build And Evidence

- TypeScript: PASS
- Production Web build: PASS
- AU: PASS, ad-hoc signature verified
- VST3: PASS, ad-hoc signature verified
- Standalone: PASS, ad-hoc signature verified
- Standalone was tested only with `Pro Tools Audio Bridge 2-A`; MacBook input/output was never enabled
- The original Standalone audio settings were restored byte-for-byte after validation

Screenshots:

- `/Volumes/XLee备份/AI Main/01_Outputs/SuperVox_UI2_Stage1/`
- Native Standalone proof: `standalone-ui2-gold.png`

## Deferred

- Knob/toggle interaction and APVTS writes
- Host automation gestures
- Routing drag/reorder
- Tube-state editing
- Final UI2 optical polish
- Logic host validation
- Packaging and release

Recommended next stage: first perform human visual review of this read-only skeleton, then add one audited parameter-write path at a time without changing the shared Visual Engine.

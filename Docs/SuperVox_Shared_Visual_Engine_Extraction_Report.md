# SuperVox Shared Visual Engine Extraction Report

## Scope

- Date: 2026-07-29
- Frozen UI1 baseline: `e34c3f60aea55f405ee82146e3d2d63ed3f16486`
- Baseline tag: `ui1-visual-frozen-e34c3f6`
- Working branch: `ui/shared-visual-engine-stage0`
- Result: UI1 visual implementation was moved into one shared Visual Engine. No UI2 layout or UI2 feature work was started.
- Protected scope: `Source/`, DSP, AI, APVTS, Preset, Processor, host state logic, build configuration, and plugin identity have zero diff from the frozen baseline.

## Original Structure

```text
WebUI/src/
├── components/
│   ├── BorderBeam.tsx
│   ├── GlassPanel.tsx
│   └── signature/
│       ├── SuperVoxSignatureCanvas.tsx
│       ├── signatureShaders.ts
│       ├── signatureState.ts
│       ├── signatureTheme.ts
│       ├── waveFlowGeometry.ts
│       └── waveFlowShaders.ts
└── App.tsx
```

The Orb, Wave, motion smoothing, theme values, renderer lifecycle, and native meter adapter were concentrated in `SuperVoxSignatureCanvas.tsx`. The footer Border Beam owned a separate RAF loop.

## New Structure

```text
WebUI/src/visual-engine/
├── SignatureScene/
│   └── SignatureScene.tsx
├── Orb/
│   ├── OrbRenderer.ts
│   ├── OrbShader.ts
│   └── OrbTypes.ts
├── EnergyWave/
│   ├── WaveRenderer.ts
│   ├── WaveShader.ts
│   ├── WaveGeometry.ts
│   └── WaveTypes.ts
├── BorderBeam/
│   └── BorderBeam.tsx
├── Glass/
│   ├── GlassPanel.tsx
│   └── GlassTokens.ts
├── Theme/
│   ├── ThemeProvider.tsx
│   ├── BlueTheme.ts
│   └── GoldTheme.ts
├── Motion/
│   ├── MotionClock.ts
│   ├── VisualEnvelope.ts
│   └── MotionTokens.ts
├── types.ts
└── index.ts
```

UI1 now consumes these shared modules. The former implementation files were removed, so there is no second Orb, Wave, Border Beam, or Glass implementation.

## Migration Record

| Original | Shared Visual Engine destination | Result |
|---|---|---|
| `components/signature/SuperVoxSignatureCanvas.tsx` | `SignatureScene/SignatureScene.tsx`, `Orb/OrbRenderer.ts`, `EnergyWave/WaveRenderer.ts`, `Motion/VisualEnvelope.ts` | Split by responsibility; one renderer and identical draw order retained |
| `components/signature/signatureShaders.ts` | `Orb/OrbShader.ts` | Byte-identical shader source |
| `components/signature/waveFlowShaders.ts` | `EnergyWave/WaveShader.ts` | Byte-identical shader source |
| `components/signature/waveFlowGeometry.ts` | `EnergyWave/WaveGeometry.ts` | Geometry math unchanged; only module names/imports changed |
| `components/signature/signatureState.ts` | `types.ts`, `EnergyWave/WaveTypes.ts`, `Motion/VisualEnvelope.ts`, `Motion/MotionTokens.ts` | State, tuning, and smoothing responsibilities separated |
| `components/signature/signatureTheme.ts` | `Theme/BlueTheme.ts`, `Theme/GoldTheme.ts`, `Theme/ThemeProvider.tsx` | Exact shader colors retained; shared CSS/glass tokens added |
| `components/BorderBeam.tsx` | `BorderBeam/BorderBeam.tsx` | Markup/CSS contract retained; footer animation moved to shared clock |
| `components/GlassPanel.tsx` | `Glass/GlassPanel.tsx` | Markup and class contract retained |
| `App.tsx` and UI1 consumers | Visual Engine imports and `ThemeProvider` | Data wiring only; no UI layout or product behavior change |

## Shared State And Motion

The shared input contract is:

```ts
type VisualState = {
  theme: "blue" | "gold"
  goAmount: number
  audioLevel: number
  audioPeak: number
  powerOn: boolean
  muted: boolean
  reducedMotion: boolean
}
```

- UI1 provides one `VisualState` through `ThemeProvider`.
- Orb and Wave read the same state and the same `VisualEnvelope`.
- Orb, Wave, and the JS-driven footer Border Beam subscribe to one `sharedMotionClock`.
- Only `Motion/MotionClock.ts` calls `requestAnimationFrame()` inside the Visual Engine.
- Existing compositor-only mask beams remain CSS animations to preserve the frozen rendering exactly; they create no JavaScript RAF loop.
- Audio attack/release, peak, idle, power, tuning, rotation, and flow constants are unchanged.

## Hash Record

| Asset | Baseline SHA-256 | Extracted SHA-256 | Status |
|---|---|---|---|
| Orb shader | `6c97d004de5fe6110603a4806d7ab4f14ac2ab4b07febacbea0313f2125a4621` | `6c97d004de5fe6110603a4806d7ab4f14ac2ab4b07febacbea0313f2125a4621` | Exact |
| Wave shader | `bcc6eb376028fbdb03e87a96150666e6c79a708260fbefbce6d2505287af1f5b` | `bcc6eb376028fbdb03e87a96150666e6c79a708260fbefbce6d2505287af1f5b` | Exact |
| Wave geometry, normalized implementation | `512c57baa604a1cf2946425551306538257d523b81c5284b6c83fa7f1f71a398` | `512c57baa604a1cf2946425551306538257d523b81c5284b6c83fa7f1f71a398` | Exact |
| Production CSS | `index-6p2Aozay.css` | `index-6p2Aozay.css` | Exact content-addressed asset |
| Production CSS file | n/a | `9097c209a5072386c02c76b1dbcf5c2d70b05b2f6977e2ab7b42c0dbd4fc29e2` | Recorded |

Expected source-file hash changes:

- `BorderBeam.tsx`: changed because its private RAF and private reduced-motion listener were replaced by `sharedMotionClock` and shared `VisualState`.
- `GlassPanel.tsx`: changed only because of its new shared import/export location.
- `SuperVoxSignatureCanvas.tsx`: intentionally has no one-file hash successor because it was separated into scene, renderers, envelope, clock, tokens, and types.

## UI1 Visual Regression

Production screenshots were captured at 1920 x 1080 before and after extraction.

| Theme | Full-frame PSNR | Full-frame MAE | Non-Canvas exact pixels | Result |
|---|---:|---:|---:|---|
| Blue | 52.765 dB | 0.0408 / 255 | 99.731% | PASS |
| Gold | 63.885 dB | 0.0123 / 255 | 99.758% | PASS |

The small nonzero difference is the expected sampling offset of continuously moving Orb/Wave/Border Beam animation. Static layout, glass, typography, colors, geometry, and control placement are visually unchanged. Orb and Wave source hashes and the production CSS asset provide deterministic confirmation beyond screenshot timing.

Additional visual/runtime checks:

- Blue theme: PASS
- Gold theme: PASS
- Orb texture and draw order: PASS
- Wave flow and three-pass layering: PASS
- Border Beam path, direction, and rate: PASS
- GlassPanel markup and CSS contract: PASS
- Reduced-motion state: PASS
- Power-off animation stop and power-on wake: PASS
- WebGL context loss/restore: PASS

## Performance And Lifecycle

| Check | Baseline | Extracted | Result |
|---|---:|---:|---|
| Average FPS, 20 s | 123.02 | 123.53 | PASS, no regression |
| Instrumented FPS, 20 s | n/a | 122.78 | PASS |
| Long Tasks, 20 s | 0 | 0 | PASS |
| Canvas count | 1 | 1 | PASS |
| WebGL context count | 1 | 1 | PASS |
| Draw passes | 4 | 4 | PASS |

Forced-GC lifecycle test:

- 20-second live animation heap delta: `-134,121` bytes.
- 30 full page reloads: all restored exactly one Canvas and one ready WebGL context.
- Initial/settled DOM: `1` document, `309` nodes, `610` listeners in both samples.
- Initial/settled live JS heap: `3,984,532` / `4,029,340` bytes; no monotonic accumulation.
- Browser console errors: `0`.

## Build And Protection Results

- `pnpm typecheck`: PASS
- `pnpm build`: PASS
- Production modules transformed: `2353`
- Existing Vite chunk-size advisory remains unchanged in nature.
- Diff against the frozen baseline is limited to `WebUI/src/` and this report.
- `Source/`, DSP, AI, APVTS, Preset, Processor, plugin wrappers, and build configuration: zero diff.
- UI2 files, UI2 layout, UI2 controls, and UI2 parameter wiring: not created.

## Final Status

- Visual Engine created: PASS
- UI1 migrated: PASS
- UI1 visual output preserved: PASS
- Single Canvas preserved: PASS
- Single WebGL Context preserved: PASS
- Performance and lifecycle checks: PASS
- Stage stopped before UI2 development: CONFIRMED

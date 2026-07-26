# SuperVox v2.003 UI Handoff Baseline

## Current Status

The DSP freeze includes the verified low-buffer performance fix documented in
the freeze report. UI work must use the annotated tag below rather than an
uncommitted working tree or branch tip.

## Required Base

All subsequent UI work must branch from the annotated Git tag:

`v2.003-dsp-freeze`

The tag is the approved DSP and state-compatibility baseline. It is not the
final UI release tag.

## Frozen Interfaces

The following are frozen and must not be changed by UI development:

- DSP algorithms, routing, gain staging, and sound parameters
- AI Frontend behavior and decision logic
- APVTS public parameter IDs, names, ranges, and defaults
- Factory preset parameter data
- Plug-in identity: product name, Bundle ID, AU codes, and VST3 class identity
- State serialization format and backward-compatibility behavior
- Telephone processing and removed-special-mode fallback behavior

## UI Development Sequence

After the external UI handoff arrives:

1. Audit the current UI and the handoff assets before editing.
2. Create a dedicated UI branch from `v2.003-dsp-freeze`.
3. Preserve a recoverable copy of the current UI implementation.
4. Replace or simplify UI implementation only after the handoff is understood.
5. Build reusable components and production-quality motion effects without
   changing processor behavior or parameter contracts.
6. Re-run AU, VST3, Standalone, state, lifecycle, and sound-regression checks.

## Current-Stage Rule

Do not delete the current UI during the DSP freeze. Do not import the external
UI handoff into the freeze branch.

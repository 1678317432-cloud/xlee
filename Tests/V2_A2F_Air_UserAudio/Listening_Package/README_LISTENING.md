# Super Vox V2 A2-F Air Listening Package

This package is for user listening checks only. It does not claim final listening approval.

Input source: `Tests/V2_A2B_UserAudio/Input`

Rendered output: `Tests/V2_A2F_Air_UserAudio/Listening_Package/Rendered`

Each source file has these variants:

- `__AI_OFF_RAW.wav`: raw reference copy.
- `__A2F_AIR0.wav`: A2-F DSP path with Air at 0.
- `__A2F_AIR25.wav`: A2-F DSP path with Air at 25.
- `__A2F_AIR50.wav`: A2-F DSP path with Air at 50.
- `__A2F_AIR75.wav`: A2-F DSP path with Air at 75.
- `__A2F_AIR100.wav`: A2-F DSP path with Air at 100 and hidden Air-linked de-esser active.
- `__A2F_AI_NATURAL_ONLY.wav`: A2-F Natural/Music AI frontend only.
- `__A2F_AI_NATURAL_AIR100.wav`: A2-F Natural/Music AI frontend followed by Air 100.

Suggested listening checks:

- Air 0 to 100 progression should become clearly more open and penetrating.
- Air 100 may have obvious "zi" air, but S/T/SH spikes should not clamp the whole vocal.
- Non-sibilant attacks should keep their front edge.
- 10k+ air should remain present after hidden de-essing.
- Body and low mids should not collapse.
- Natural/Music AI should preserve slightly more clean high-air than A2-E-style behavior while still cleaning noisy examples.

Notes:

- Exact previous A2-E renders were not regenerated from a frozen A2-E binary in this package.
- Use the older A2-D/A2-B packages only as historical references, not exact A2-F A/B binaries.

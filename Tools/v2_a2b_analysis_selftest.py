from __future__ import annotations

import math
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "Tools"))

from v2_a2b_prepare_user_audio import analyze_pair_metrics, detect_sibilance_bursts


def sine(sr: int, hz: float, start: float, stop: float, gain: float, samples: int) -> np.ndarray:
    out = np.zeros(samples, dtype=np.float32)
    start_i = int(start * sr)
    stop_i = min(samples, int(stop * sr))
    t = np.arange(stop_i - start_i, dtype=np.float32) / float(sr)
    env = np.sin(np.linspace(0.0, math.pi, stop_i - start_i, dtype=np.float32)) ** 2
    out[start_i:stop_i] = np.sin(2.0 * math.pi * hz * t) * env * gain
    return out


def main() -> int:
    sr = 48_000
    samples = sr * 2
    voice = sine(sr, 220.0, 0.10, 1.90, 0.12, samples)
    s_burst = sine(sr, 7_000.0, 0.70, 0.82, 0.08, samples)
    air_only = sine(sr, 13_500.0, 1.25, 1.45, 0.035, samples)
    reference_mono = voice + s_burst + air_only
    processed_mono = voice + s_burst * 0.45 + air_only * 0.98

    reference = np.stack([reference_mono, reference_mono])
    processed = np.stack([processed_mono, processed_mono])

    bursts = detect_sibilance_bursts(reference_mono, sr)
    assert len(bursts) == 1, f"expected one sibilance burst, got {bursts}"
    assert 0.65 <= bursts[0]["start_seconds"] <= 0.75, bursts[0]
    assert 0.78 <= bursts[0]["end_seconds"] <= 0.88, bursts[0]

    metrics = analyze_pair_metrics(reference, processed, sr)
    assert metrics["sibilance_burst_count"] == 1, metrics
    assert metrics["average_sibilance_band_change_db"] < -4.0, metrics
    assert metrics["air_12k_plus_retention_outside_bursts_db"] > -0.35, metrics
    assert abs(metrics["broadband_vocal_level_change_db"]) < 0.75, metrics
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

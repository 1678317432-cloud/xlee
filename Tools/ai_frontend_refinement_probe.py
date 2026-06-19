from __future__ import annotations

import json
import math
from pathlib import Path

import numpy as np

from real_vocal_ai_ab import SR_TARGET, ai_frontend_process, rms_db, peak_db, band_energy_db


ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "Docs" / "Phase4" / "VocalTests" / "Reports"


def db_to_gain(db: float) -> float:
    return 10.0 ** (db / 20.0)


def make_quiet_phrase(level_db: float, noise_db: float = -66.0) -> tuple[np.ndarray, np.ndarray, np.ndarray]:
    dur = 3.0
    n = int(SR_TARGET * dur)
    t = np.arange(n) / SR_TARGET
    rng = np.random.default_rng(9917)
    noise = rng.normal(0.0, db_to_gain(noise_db), n).astype(np.float32)
    voice = np.zeros(n, dtype=np.float32)
    start = int(0.85 * SR_TARGET)
    stop = int(2.10 * SR_TARGET)
    vt = t[: stop - start]
    env = np.ones_like(vt, dtype=np.float32)
    attack = int(0.018 * SR_TARGET)
    release = int(0.180 * SR_TARGET)
    env[:attack] = np.linspace(0.0, 1.0, attack)
    env[-release:] = np.linspace(1.0, 0.0, release)
    vowel = (np.sin(2 * np.pi * 175 * vt)
             + 0.42 * np.sin(2 * np.pi * 350 * vt)
             + 0.21 * np.sin(2 * np.pi * 700 * vt)).astype(np.float32)
    consonant = np.zeros_like(vt, dtype=np.float32)
    consonant[: int(0.055 * SR_TARGET)] = np.hanning(int(0.055 * SR_TARGET)) * np.sin(2 * np.pi * 4200 * vt[: int(0.055 * SR_TARGET)])
    phrase = (vowel * 0.75 + consonant * 0.25) * env
    phrase *= db_to_gain(level_db) / max(float(np.sqrt(np.mean(phrase * phrase))), 1.0e-9)
    voice[start:stop] = phrase.astype(np.float32)
    audio = np.vstack([voice + noise, voice + noise]).astype(np.float32)
    speech_mask = np.zeros(n, dtype=bool)
    speech_mask[start:stop] = True
    start50 = np.zeros(n, dtype=bool)
    start50[start:start + int(0.050 * SR_TARGET)] = True
    start100 = np.zeros(n, dtype=bool)
    start100[start:start + int(0.100 * SR_TARGET)] = True
    ending = np.zeros(n, dtype=bool)
    ending[stop - int(0.180 * SR_TARGET):stop] = True
    long_pause = np.zeros(n, dtype=bool)
    long_pause[int(2.35 * SR_TARGET):] = True
    return audio, speech_mask, start50 | start100, ending | long_pause


def region_delta(before: np.ndarray, after: np.ndarray, mask: np.ndarray) -> float:
    if np.count_nonzero(mask) < 32:
        return 0.0
    return rms_db(after[:, mask]) - rms_db(before[:, mask])


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    rows = []
    for level in (-48.0, -54.0, -60.0):
        audio, speech, starts, tail_pause = make_quiet_phrase(level)
        after = ai_frontend_process(audio, False)
        beast = ai_frontend_process(audio, True)
        start50 = np.zeros(audio.shape[1], dtype=bool)
        start = int(0.85 * SR_TARGET)
        start50[start:start + int(0.050 * SR_TARGET)] = True
        start100 = np.zeros(audio.shape[1], dtype=bool)
        start100[start:start + int(0.100 * SR_TARGET)] = True
        ending = np.zeros(audio.shape[1], dtype=bool)
        stop = int(2.10 * SR_TARGET)
        ending[stop - int(0.180 * SR_TARGET):stop] = True
        pause = np.zeros(audio.shape[1], dtype=bool)
        pause[int(2.35 * SR_TARGET):] = True
        rows.append({
            "case": f"quiet_speech_{int(level)}db",
            "speech_region_delta_db": region_delta(audio, after, speech),
            "first_50ms_delta_db": region_delta(audio, after, start50),
            "first_100ms_delta_db": region_delta(audio, after, start100),
            "word_ending_delta_db": region_delta(audio, after, ending),
            "long_pause_delta_db": region_delta(audio, after, pause),
            "rms_delta_db": rms_db(after) - rms_db(audio),
            "peak_delta_db": peak_db(after) - peak_db(audio),
            "sibilance_5k5_10k5_delta_db": band_energy_db(after, 5500, 10500, SR_TARGET) - band_energy_db(audio, 5500, 10500, SR_TARGET),
            "beast_rms_delta_db": rms_db(beast) - rms_db(audio),
            "beast_peak_delta_db": peak_db(beast) - peak_db(audio),
        })
    path = OUT / "ai_frontend_refinement_probe.json"
    path.write_text(json.dumps(rows, indent=2), encoding="utf-8")
    print(json.dumps(rows, indent=2))


if __name__ == "__main__":
    main()

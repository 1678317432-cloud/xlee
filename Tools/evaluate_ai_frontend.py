from __future__ import annotations

import json
import math
import sys
from dataclasses import dataclass
from pathlib import Path

import numpy as np


ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "Docs" / "Phase4"
SR = 48_000
BLOCK = 512
DURATION = 4.0


@dataclass
class AiState:
    detail_gain: float = 1.0


def rms_db(x: np.ndarray) -> float:
    rms = float(np.sqrt(np.mean(np.square(x), dtype=np.float64)))
    return 20.0 * math.log10(max(rms, 1.0e-12))


def peak_db(x: np.ndarray) -> float:
    return 20.0 * math.log10(max(float(np.max(np.abs(x))), 1.0e-12))


def band_energy_db(x: np.ndarray, lo: float, hi: float, sr: int = SR) -> float:
    mono = np.mean(x, axis=0)
    win = np.hanning(len(mono))
    spec = np.fft.rfft(mono * win)
    freqs = np.fft.rfftfreq(len(mono), 1.0 / sr)
    mask = (freqs >= lo) & (freqs <= hi)
    energy = float(np.mean(np.abs(spec[mask]) ** 2)) if np.any(mask) else 0.0
    return 10.0 * math.log10(max(energy, 1.0e-24))


def spectral_centroid(x: np.ndarray, sr: int = SR) -> float:
    mono = np.mean(x, axis=0)
    spec = np.abs(np.fft.rfft(mono * np.hanning(len(mono))))
    freqs = np.fft.rfftfreq(len(mono), 1.0 / sr)
    denom = float(np.sum(spec))
    return float(np.sum(freqs * spec) / denom) if denom > 1.0e-12 else 0.0


def crest_db(x: np.ndarray) -> float:
    return peak_db(x) - rms_db(x)


def transient_ratio(x: np.ndarray) -> float:
    mono = np.mean(x, axis=0)
    diff = np.diff(mono, prepend=mono[0])
    return float(np.max(np.abs(diff)) / max(np.sqrt(np.mean(mono * mono)), 1.0e-9))


def ai_frontend_process(input_signal: np.ndarray, beast_mode: bool) -> np.ndarray:
    state = AiState()
    out = np.copy(input_signal)
    if beast_mode:
        return out

    for start in range(0, out.shape[1], BLOCK):
        block = out[:, start:start + BLOCK]
        if block.size == 0:
            continue
        rms = float(np.sqrt(np.mean(block * block, dtype=np.float64)))
        previous = state.detail_gain
        voice_presence = min(1.0, max(0.0, (rms - 0.004) / (0.018 - 0.004)))
        target_detail_gain = 1.0 - (1.0 - voice_presence) * 0.42
        smoothing = 0.150 if target_detail_gain < state.detail_gain else 0.030
        state.detail_gain += (target_detail_gain - state.detail_gain) * smoothing
        mono = np.mean(block, axis=0)
        ess_ratio = float(np.sqrt(np.mean(np.diff(mono, prepend=mono[0]) ** 2)) / max(np.sqrt(np.mean(mono * mono)), 1.0e-6))
        sibilance_safety = 1.0 - min(1.0, max(0.0, (ess_ratio - 0.18) / 0.42)) * 0.10 * 0.15
        n = block.shape[1]
        ramp = np.linspace(0.0, 1.0, n, dtype=np.float32) if n > 1 else np.ones(1, dtype=np.float32)
        detail_gain = previous + (state.detail_gain - previous) * ramp
        dry = np.copy(block)
        wet = dry * detail_gain[None, :] * sibilance_safety
        block[:] = dry * 0.85 + wet * 0.15
        out_rms = float(np.sqrt(np.mean(block * block, dtype=np.float64)))
        if rms > 0.004 and out_rms > 1.0e-6:
            block *= min(1.0, max(10 ** (-0.55 / 20), rms / out_rms))
        np.clip(block, -0.98, 0.98, out=block)
    return out


def make_inputs() -> dict[str, np.ndarray]:
    n = int(SR * DURATION)
    t = np.arange(n, dtype=np.float64) / SR
    rng = np.random.default_rng(4107)

    silence = np.zeros((2, n), dtype=np.float32)
    low_noise = (rng.normal(0.0, 10 ** (-60 / 20), (2, n))).astype(np.float32)
    room_noise = (rng.normal(0.0, 10 ** (-42 / 20), (2, n))).astype(np.float32)

    vowel = (0.075 * np.sin(2 * np.pi * 145 * t)
             + 0.034 * np.sin(2 * np.pi * 290 * t)
             + 0.018 * np.sin(2 * np.pi * 580 * t)
             + 0.010 * np.sin(2 * np.pi * 1160 * t))
    envelope = np.clip(np.sin(np.pi * t / DURATION), 0.0, 1.0)
    voiced = (vowel * envelope).astype(np.float32)

    ess_noise = rng.normal(0.0, 1.0, n)
    spec = np.fft.rfft(ess_noise)
    freqs = np.fft.rfftfreq(n, 1.0 / SR)
    spec *= ((freqs > 5_500) & (freqs < 10_500))
    ess = np.fft.irfft(spec, n)
    ess = ess / max(np.max(np.abs(ess)), 1.0e-9) * 0.055
    sibilant_voice = voiced + ess.astype(np.float32) * ((np.sin(2 * np.pi * 2.7 * t) > 0.58).astype(np.float32))

    transient = np.zeros(n, dtype=np.float32)
    for pos in np.linspace(0.35, DURATION - 0.35, 9):
        i = int(pos * SR)
        length = int(0.012 * SR)
        burst_t = np.arange(length) / SR
        burst = 0.28 * np.exp(-burst_t * 260.0) * np.sin(2 * np.pi * 2_600 * burst_t)
        transient[i:i + length] += burst.astype(np.float32)
    transient += (0.025 * np.sin(2 * np.pi * 170 * t)).astype(np.float32)

    voice_gate = (np.sin(2 * np.pi * 0.85 * t) > -0.18).astype(np.float32)
    voice_gate = np.convolve(voice_gate, np.ones(2400) / 2400, mode="same").astype(np.float32)
    voiced_with_noise = voiced * voice_gate + low_noise[0] * 2.5
    sibilant_with_noise = sibilant_voice * voice_gate + room_noise[0] * 0.22
    phrase = (voiced + 0.35 * sibilant_voice + transient * 0.18) * voice_gate + room_noise[0] * 0.35

    return {
        "silence": silence,
        "low_noise_-60db": np.vstack([low_noise[0], low_noise[0]]),
        "room_noise_-42db": np.vstack([room_noise[0], room_noise[0]]),
        "voiced_vowel": np.vstack([voiced, voiced]),
        "sibilant_voice": np.vstack([sibilant_voice, sibilant_voice]),
        "transient_voice": np.vstack([transient, transient]),
        "pseudo_voice_phrase": np.vstack([phrase.astype(np.float32), phrase.astype(np.float32)]),
        "snr_voiced_low_noise": np.vstack([voiced_with_noise.astype(np.float32), voiced_with_noise.astype(np.float32)]),
        "snr_sibilant_room_noise": np.vstack([sibilant_with_noise.astype(np.float32), sibilant_with_noise.astype(np.float32)]),
    }


def voice_mask_for_case(name: str, x: np.ndarray) -> np.ndarray | None:
    if not name.startswith("snr_") and name != "pseudo_voice_phrase":
        return None
    mono = np.mean(np.abs(x), axis=0)
    threshold = max(float(np.percentile(mono, 70)) * 0.42, 0.006)
    return mono > threshold


def region_rms_db(x: np.ndarray, mask: np.ndarray, invert: bool) -> float:
    region = ~mask if invert else mask
    if np.count_nonzero(region) < 16:
        return -240.0
    return rms_db(x[:, region])


def measure_case(name: str, x: np.ndarray) -> dict[str, float | str]:
    bypass = ai_frontend_process(x, beast_mode=True)
    ai = ai_frontend_process(x, beast_mode=False)
    diff = ai - bypass
    result: dict[str, float | str] = {
        "case": name,
        "in_rms_db": rms_db(x),
        "ai_rms_db": rms_db(ai),
        "rms_delta_db": rms_db(ai) - rms_db(bypass),
        "peak_delta_db": peak_db(ai) - peak_db(bypass),
        "crest_delta_db": crest_db(ai) - crest_db(bypass),
        "sibilance_5k5_10k5_delta_db": band_energy_db(ai, 5_500, 10_500) - band_energy_db(bypass, 5_500, 10_500),
        "presence_2k_5k_delta_db": band_energy_db(ai, 2_000, 5_000) - band_energy_db(bypass, 2_000, 5_000),
        "low_mid_180_800_delta_db": band_energy_db(ai, 180, 800) - band_energy_db(bypass, 180, 800),
        "centroid_delta_hz": spectral_centroid(ai) - spectral_centroid(bypass),
        "transient_ratio_delta_pct": (transient_ratio(ai) / max(transient_ratio(bypass), 1.0e-9) - 1.0) * 100.0,
        "artifact_diff_rms_db": rms_db(diff),
    }
    mask = voice_mask_for_case(name, x)
    if mask is not None:
        before_voice = region_rms_db(bypass, mask, invert=False)
        after_voice = region_rms_db(ai, mask, invert=False)
        before_noise = region_rms_db(bypass, mask, invert=True)
        after_noise = region_rms_db(ai, mask, invert=True)
        result.update({
            "voice_region_rms_delta_db": after_voice - before_voice,
            "noise_floor_region_delta_db": after_noise - before_noise,
            "estimated_snr_delta_db": (after_voice - after_noise) - (before_voice - before_noise),
        })
    return result


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    results = [measure_case(name, signal) for name, signal in make_inputs().items()]
    (OUT / "ai_frontend_probe_results.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    print(json.dumps(results, indent=2))

    failures: list[str] = []
    by_case = {str(item["case"]): item for item in results}
    for name in ("silence", "low_noise_-60db", "room_noise_-42db"):
        if by_case[name]["rms_delta_db"] > 0.10:
            failures.append(f"{name}: noise/room tone lifted by {by_case[name]['rms_delta_db']:.2f} dB")
    for name in ("voiced_vowel", "sibilant_voice", "pseudo_voice_phrase", "snr_voiced_low_noise", "snr_sibilant_room_noise"):
        if abs(by_case[name]["rms_delta_db"]) > 0.50:
            failures.append(f"{name}: RMS delta {by_case[name]['rms_delta_db']:.2f} dB exceeds +/-0.5 dB")
    for name in ("sibilant_voice", "pseudo_voice_phrase", "snr_sibilant_room_noise"):
        if by_case[name]["sibilance_5k5_10k5_delta_db"] > 0.75:
            failures.append(f"{name}: sibilance delta {by_case[name]['sibilance_5k5_10k5_delta_db']:.2f} dB exceeds +0.75 dB")
    for name in ("pseudo_voice_phrase", "snr_voiced_low_noise", "snr_sibilant_room_noise"):
        if by_case[name]["noise_floor_region_delta_db"] > 0.10:
            failures.append(f"{name}: noise floor region lifted by {by_case[name]['noise_floor_region_delta_db']:.2f} dB")
    if abs(by_case["transient_voice"]["peak_delta_db"]) > 1.0:
        failures.append(f"transient_voice: peak delta {by_case['transient_voice']['peak_delta_db']:.2f} dB exceeds +/-1.0 dB")

    if "--check" in sys.argv and failures:
        print("\nAI frontend probe threshold failures:")
        for failure in failures:
            print(f"- {failure}")
        raise SystemExit(1)


if __name__ == "__main__":
    main()

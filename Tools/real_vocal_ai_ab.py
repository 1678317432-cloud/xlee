from __future__ import annotations

import csv
import json
import math
import shutil
import subprocess
import wave
from dataclasses import dataclass
from pathlib import Path

import numpy as np


ROOT = Path(__file__).resolve().parents[1]
TEST_ROOT = ROOT / "Docs" / "Phase4" / "VocalTests"
INPUT_DIR = TEST_ROOT / "Input"
RENDER_DIR = TEST_ROOT / "Renders"
REPORT_DIR = TEST_ROOT / "Reports"
TMP_DIR = TEST_ROOT / "_tmp"
SR_TARGET = 48_000
BLOCK = 512
MAX_ANALYSIS_SECONDS = 75.0


SOURCES = {
    "dry_close_mic_male": Path("/Volumes/xlee1/xwars 1/混音单子/2025/2025.11.27 留 Mix/留 干音 mono.wav"),
    "streamer_or_demo_voice": Path("/Volumes/xlee1/xwars 1/合作/2026.5.15 with axer Heavy/vv demo.wav"),
    "male_spoken_voice_lxc": Path("/Volumes/xlee1/xwars 1/xlee recording/2026.3.30 lxc rec/二叔-廖行臣.wav"),
}


@dataclass
class AiState:
    detail_gain: float = 1.0
    noise_floor: float = 0.001
    short_env: float = 0.0
    long_env: float = 0.0
    motion_env: float = 0.0
    expander_gain: float = 1.0
    loudness_safety_trim: float = 1.0
    hold_samples: int = 0
    gate_open: bool = False


def ensure_dirs() -> None:
    for path in (INPUT_DIR, RENDER_DIR, REPORT_DIR, TMP_DIR):
        path.mkdir(parents=True, exist_ok=True)


def make_input_links() -> dict[str, str]:
    manifest: dict[str, str] = {}
    for name, source in SOURCES.items():
        link = INPUT_DIR / f"{name}.wav"
        if link.exists() or link.is_symlink():
            link.unlink()
        link.symlink_to(source)
        manifest[name] = str(source)
    (INPUT_DIR / "manifest.json").write_text(json.dumps(manifest, indent=2, ensure_ascii=False), encoding="utf-8")
    return manifest


def convert_to_float_wav(source: Path, target: Path) -> None:
    subprocess.run([
        "afconvert",
        "-f", "WAVE",
        "-d", "LEI32@48000",
        str(source),
        str(target),
    ], check=True)


def read_float_wav(path: Path) -> tuple[np.ndarray, int]:
    with wave.open(str(path), "rb") as wav:
        channels = wav.getnchannels()
        sr = wav.getframerate()
        frames = wav.getnframes()
        sampwidth = wav.getsampwidth()
        raw = wav.readframes(frames)
    if sampwidth != 4:
        raise ValueError(f"Expected 32-bit PCM WAV after conversion, got sample width {sampwidth}")
    data = (np.frombuffer(raw, dtype="<i4").reshape(-1, channels).T.astype(np.float32)
            / float(2 ** 31))
    return data, sr


def write_float_wav(path: Path, audio: np.ndarray, sr: int) -> None:
    audio = np.asarray(audio, dtype=np.float32)
    interleaved = (np.clip(audio.T, -1.0, 1.0) * float(2 ** 31 - 1)).astype("<i4").tobytes()
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(audio.shape[0])
        wav.setsampwidth(4)
        wav.setframerate(sr)
        wav.writeframes(interleaved)


def rms_db(x: np.ndarray) -> float:
    return 20.0 * math.log10(max(float(np.sqrt(np.mean(x * x, dtype=np.float64))), 1.0e-12))


def peak_db(x: np.ndarray) -> float:
    return 20.0 * math.log10(max(float(np.max(np.abs(x))), 1.0e-12))


def band_energy_db(x: np.ndarray, lo: float, hi: float, sr: int) -> float:
    mono = np.mean(x, axis=0)
    if mono.size < 32:
        return -240.0
    win = np.hanning(mono.size)
    spec = np.fft.rfft(mono * win)
    freqs = np.fft.rfftfreq(mono.size, 1.0 / sr)
    mask = (freqs >= lo) & (freqs <= hi)
    energy = float(np.mean(np.abs(spec[mask]) ** 2)) if np.any(mask) else 0.0
    return 10.0 * math.log10(max(energy, 1.0e-24))


def detect_voice_mask(audio: np.ndarray, sr: int) -> np.ndarray:
    mono = np.mean(np.abs(audio), axis=0)
    frame = max(1, int(sr * 0.020))
    hop = max(1, int(sr * 0.010))
    env = np.zeros_like(mono)
    for start in range(0, len(mono), hop):
        stop = min(len(mono), start + frame)
        value = float(np.sqrt(np.mean(mono[start:stop] * mono[start:stop], dtype=np.float64))) if stop > start else 0.0
        env[start:stop] = value
    threshold = max(float(np.percentile(env, 62)) * 0.58, float(np.percentile(env, 20)) * 2.2, 10 ** (-58 / 20))
    return env > threshold


def region_rms_db(audio: np.ndarray, mask: np.ndarray, invert: bool) -> float:
    region = ~mask if invert else mask
    if int(np.count_nonzero(region)) < 256:
        return -240.0
    return rms_db(audio[:, region])


def pause_masks(voice_mask: np.ndarray, sr: int) -> tuple[np.ndarray, np.ndarray]:
    non_voice = ~voice_mask
    short_pause = np.zeros_like(non_voice)
    long_pause = np.zeros_like(non_voice)
    min_short = int(0.060 * sr)
    max_short = int(0.450 * sr)
    min_long = int(0.700 * sr)
    start: int | None = None
    for i, value in enumerate(non_voice):
        if value and start is None:
            start = i
        if (not value or i == len(non_voice) - 1) and start is not None:
            stop = i + 1 if value and i == len(non_voice) - 1 else i
            length = stop - start
            if min_short <= length <= max_short:
                short_pause[start:stop] = True
            elif length >= min_long:
                long_pause[start:stop] = True
            start = None
    return short_pause, long_pause


def transient_peak_delta(before: np.ndarray, after: np.ndarray, mask: np.ndarray) -> float:
    if int(np.count_nonzero(mask)) < 256:
        return 0.0
    b = before[:, mask]
    a = after[:, mask]
    return peak_db(a) - peak_db(b)


def ai_frontend_process(input_signal: np.ndarray, beast_mode: bool) -> np.ndarray:
    state = AiState()
    out = np.copy(input_signal)
    if beast_mode:
        return out

    desired_lookahead = int(SR_TARGET * 0.016)
    lookahead = desired_lookahead
    hold_samples = int(SR_TARGET * 0.100)
    short_attack = math.exp(-1.0 / max(1.0, SR_TARGET * 0.003))
    short_release = math.exp(-1.0 / max(1.0, SR_TARGET * 0.070))
    long_attack = math.exp(-1.0 / max(1.0, SR_TARGET * 0.055))
    long_release = math.exp(-1.0 / max(1.0, SR_TARGET * 0.180))
    motion_coeff = math.exp(-1.0 / max(1.0, SR_TARGET * 0.024))
    open_coeff = math.exp(-1.0 / max(1.0, SR_TARGET * 0.003))
    preopen_coeff = math.exp(-1.0 / max(1.0, SR_TARGET * 0.008))
    release_coeff = math.exp(-1.0 / max(1.0, SR_TARGET * 0.300))
    speech_limit = math.exp(-1.0 / max(1.0, SR_TARGET * 0.140))
    active_floor = 0.985
    uncertain_floor = 0.07
    nonspeech_floor = 0.025

    for start in range(0, out.shape[1], BLOCK):
        block = out[:, start:start + BLOCK]
        if block.size == 0:
            continue
        rms = float(np.sqrt(np.mean(block * block, dtype=np.float64)))
        previous = state.detail_gain
        adaptive_open = min(0.0040, max(0.0010, state.noise_floor * 2.8 + rms * 0.035))
        voice_presence = min(1.0, max(0.0, (rms - state.noise_floor) / max(0.0008, adaptive_open - state.noise_floor)))
        target_detail_gain = 1.0 - (1.0 - voice_presence) * 0.28
        detail_time = 0.065 if target_detail_gain < state.detail_gain else 0.320
        smoothing = 1.0 - math.exp(-block.shape[1] / max(1.0, SR_TARGET * detail_time))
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
        mono_power = np.mean(block * block, axis=0, dtype=np.float64)
        mono_motion = np.abs(np.diff(np.mean(block, axis=0), prepend=float(np.mean(block[:, 0]))))
        prefix = np.concatenate(([0.0], np.cumsum(mono_power)))
        motion_prefix = np.concatenate(([0.0], np.cumsum(mono_motion)))
        for i in range(block.shape[1]):
            block_lookahead = min(block.shape[1], lookahead)
            stop = min(block.shape[1], i + block_lookahead)
            detector = float(np.sqrt((prefix[stop] - prefix[i]) / max(1, stop - i))) if stop > i else 0.0
            if block.shape[1] < desired_lookahead:
                detector = max(detector, rms * 0.92)
            motion = float((motion_prefix[stop] - motion_prefix[i]) / max(1, stop - i)) if stop > i else 0.0
            sc = short_attack if detector > state.short_env else short_release
            lc = long_attack if detector > state.long_env else long_release
            state.short_env = detector + sc * (state.short_env - detector)
            state.long_env = detector + lc * (state.long_env - detector)
            state.motion_env = motion + motion_coeff * (state.motion_env - motion)
            if not state.gate_open and state.hold_samples <= 0:
                noise_coeff = 0.0008 if detector > state.noise_floor else 0.0060
                state.noise_floor += (min(0.0032, max(0.00020, detector)) - state.noise_floor) * noise_coeff
            level_bias = min(0.0140, max(0.0, rms * 0.060))
            speech_open = min(0.0160, max(0.00075, state.noise_floor * 2.20 + level_bias))
            speech_close = min(0.0068, max(0.00045, state.noise_floor * 1.35 + level_bias * 0.18))
            motion_threshold = min(0.000150, max(0.000018, state.noise_floor * 0.070))
            relative_motion = state.motion_env / max(0.00008, state.short_env)
            above_noise = state.short_env > state.noise_floor * 1.18 or state.long_env > state.noise_floor * 1.10
            speech_motion = above_noise and (state.motion_env > motion_threshold or relative_motion > 0.024)
            strong_speech_level = state.short_env > speech_open * 1.60
            clear_speech_motion = speech_motion and state.short_env > speech_close * 1.05
            if state.gate_open:
                if state.short_env < speech_close and state.long_env < speech_close * 1.20:
                    state.gate_open = False
            elif strong_speech_level or (state.short_env > speech_close and state.long_env > speech_open * 0.58) or (state.short_env > speech_open * 0.42 and clear_speech_motion):
                state.gate_open = True
            raw_preopen = min(1.0, max(0.0, (state.short_env - speech_close * 0.82) / max(0.0004, speech_open - speech_close * 0.82)))
            preopen = raw_preopen if clear_speech_motion or strong_speech_level or state.short_env > speech_open * 0.86 else 0.0
            motion_presence = 0.42 if speech_motion and state.short_env > speech_close * 1.20 else (0.18 if speech_motion else 0.0)
            presence = min(1.0, max(preopen, motion_presence))
            active_speech = state.short_env > speech_open * 0.88 or (clear_speech_motion and state.short_env > speech_open * 0.62)
            confident_speech = state.gate_open and active_speech and (clear_speech_motion or strong_speech_level)
            if confident_speech:
                state.hold_samples = hold_samples
            elif state.hold_samples > 0:
                state.hold_samples -= 1
            sustained_silence = state.long_env < speech_close * 1.10 and state.hold_samples <= 0
            held_speech_tail = state.hold_samples > 0 and state.short_env > speech_close * 1.80 and state.long_env > speech_open * 0.65
            target_floor = active_floor if confident_speech or held_speech_tail else (nonspeech_floor if sustained_silence else uncertain_floor)
            target_gain = min(1.0, max(nonspeech_floor, target_floor + (1.0 - target_floor) * presence))
            coeff = (open_coeff if state.gate_open else preopen_coeff) if target_gain > state.expander_gain else release_coeff
            state.expander_gain = target_gain + coeff * (state.expander_gain - target_gain)
            if confident_speech or held_speech_tail:
                state.expander_gain = max(state.expander_gain, active_floor)
            elif state.short_env > speech_close:
                state.expander_gain = state.expander_gain * speech_limit + uncertain_floor * (1.0 - speech_limit)
            block[:, i] *= state.expander_gain
        out_rms = float(np.sqrt(np.mean(block * block, dtype=np.float64)))
        if rms > 0.0010 and out_rms > 1.0e-6:
            target_trim = min(1.0, max(10 ** (-0.55 / 20), rms / out_rms))
            trim_coeff = math.exp(-1.0 / max(1.0, SR_TARGET * (0.006 if target_trim < state.loudness_safety_trim else 0.060)))
            if target_trim < 0.999 or state.loudness_safety_trim < 0.999:
                for i in range(block.shape[1]):
                    state.loudness_safety_trim = target_trim + trim_coeff * (state.loudness_safety_trim - target_trim)
                    block[:, i] *= state.loudness_safety_trim
        np.clip(block, -0.98, 0.98, out=block)
    return out


def measure_pair(name: str, before: np.ndarray, after: np.ndarray, sr: int) -> dict[str, float | str]:
    mask = detect_voice_mask(before, sr)
    short_pause, long_pause = pause_masks(mask, sr)
    before_voice = region_rms_db(before, mask, invert=False)
    after_voice = region_rms_db(after, mask, invert=False)
    before_noise = region_rms_db(before, mask, invert=True)
    after_noise = region_rms_db(after, mask, invert=True)
    return {
        "file": name,
        "rms_delta_db": rms_db(after) - rms_db(before),
        "peak_delta_db": peak_db(after) - peak_db(before),
        "sibilance_5k5_10k5_delta_db": band_energy_db(after, 5_500, 10_500, sr) - band_energy_db(before, 5_500, 10_500, sr),
        "voice_region_rms_delta_db": after_voice - before_voice,
        "noise_floor_region_delta_db": after_noise - before_noise,
        "short_pause_rms_delta_db": region_rms_db(after, short_pause, invert=False) - region_rms_db(before, short_pause, invert=False),
        "long_pause_rms_delta_db": region_rms_db(after, long_pause, invert=False) - region_rms_db(before, long_pause, invert=False),
        "estimated_snr_delta_db": (after_voice - after_noise) - (before_voice - before_noise),
        "transient_peak_delta_db": transient_peak_delta(before, after, mask),
        "voice_mask_coverage_pct": float(np.count_nonzero(mask) / max(1, mask.size) * 100.0),
    }


def main() -> None:
    ensure_dirs()
    make_input_links()
    if TMP_DIR.exists():
        shutil.rmtree(TMP_DIR)
    TMP_DIR.mkdir(parents=True, exist_ok=True)

    rows: list[dict[str, float | str]] = []
    for name, source in SOURCES.items():
        converted = TMP_DIR / f"{name}.float.wav"
        convert_to_float_wav(source, converted)
        audio, sr = read_float_wav(converted)
        if sr != SR_TARGET:
            raise ValueError(f"{source} converted to unexpected sample rate {sr}")
        max_samples = int(sr * MAX_ANALYSIS_SECONDS)
        if audio.shape[1] > max_samples:
            audio = audio[:, :max_samples]

        ai_off = np.copy(audio)
        ai_on = ai_frontend_process(audio, beast_mode=False)
        beast = ai_frontend_process(audio, beast_mode=True)

        write_float_wav(RENDER_DIR / f"{name}__A_ai_off.wav", ai_off, sr)
        write_float_wav(RENDER_DIR / f"{name}__B_ai_on_frontend_only.wav", ai_on, sr)
        write_float_wav(RENDER_DIR / f"{name}__D_beast_bypass_frontend_only.wav", beast, sr)

        ai_row = measure_pair(name, ai_off, ai_on, sr)
        ai_row["comparison"] = "AI ON frontend-only vs AI OFF"
        rows.append(ai_row)
        beast_row = measure_pair(name, ai_off, beast, sr)
        beast_row["comparison"] = "Beast bypass vs AI OFF"
        rows.append(beast_row)

    json_path = REPORT_DIR / "real_vocal_ai_frontend_metrics.json"
    csv_path = REPORT_DIR / "real_vocal_ai_frontend_metrics.csv"
    json_path.write_text(json.dumps(rows, indent=2, ensure_ascii=False), encoding="utf-8")
    with csv_path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        writer.writeheader()
        writer.writerows(rows)
    print(json.dumps(rows, indent=2, ensure_ascii=False))


if __name__ == "__main__":
    main()

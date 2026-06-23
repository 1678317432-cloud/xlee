from __future__ import annotations

import json
import math
import os
import shutil
import subprocess
import wave
from pathlib import Path
from typing import Any

import numpy as np


ROOT = Path(__file__).resolve().parents[1]
TEST_ROOT = ROOT / "Tests" / "V2_A2B_UserAudio"
INPUT_DIR = TEST_ROOT / "Input"
RENDER_DIR = TEST_ROOT / "Rendered"
PACKAGE_DIR = TEST_ROOT / "Listening_Package"
PACKAGE_RENDER_DIR = PACKAGE_DIR / "Rendered"
REPORT_PATH = ROOT / "Docs" / "V2" / "V2_A2B_BLACKBOX_AI_LISTENING_EXPERIMENT_REPORT.md"
RESEARCH_NOTES_PATH = ROOT / "Docs" / "V2" / "V2_A2B_AI_DENOISE_RESEARCH_NOTES.md"
RENDER_SECONDS = 60.0


AUDIO_SOURCES: list[dict[str, str]] = [
    {
        "id": "streamer_clean_dry_2_gansheng",
        "role": "Streamer clean/dry close mic",
        "profile": "streamer",
        "path": "/Users/warsx/X-Lee/plugin design by xlee/Super Vox/测试黑盒/2-干声.wav",
    },
    {
        "id": "streamer_demo_vv_demo",
        "role": "Streamer/demo voice",
        "profile": "streamer",
        "path": "/Volumes/xlee1/xwars 1/合作/2026.5.15 with axer Heavy/vv demo.wav",
    },
    {
        "id": "music_unfixed_zhi_ai_yu_shi",
        "role": "Music noisy/unfixed vocal",
        "profile": "natural",
        "path": "/Users/warsx/X-Lee/X-Lee project/止爱于世/修音/未修_1.wav",
    },
    {
        "id": "music_main_voice_yongsheng",
        "role": "Music main vocal",
        "profile": "natural",
        "path": "/Users/warsx/X-Lee/X-Lee project/永生永世都要在一起 /永生永世都要在一起  人声 分轨/主voice_1.wav",
    },
    {
        "id": "music_drop_main_vocal_yongyuan",
        "role": "Music drop main vocal / sibilance check",
        "profile": "natural",
        "path": "/Users/warsx/X-Lee/X-Lee project/永远不会忘记/永远不会忘记 人声分轨/drop main vocal_1.wav",
    },
]


REFERENCE_ZIP = Path("/Users/warsx/X-Lee/plugin design by xlee/Super Vox/reference/归档.zip")


def db_from_rms(value: float) -> float:
    return 20.0 * math.log10(max(value, 1.0e-12))


def db_from_power(value: float) -> float:
    return 10.0 * math.log10(max(value, 1.0e-24))


def ensure_dirs() -> None:
    for path in (INPUT_DIR, RENDER_DIR, PACKAGE_DIR, PACKAGE_RENDER_DIR, REPORT_PATH.parent):
        path.mkdir(parents=True, exist_ok=True)


def read_wav(path: Path) -> tuple[np.ndarray, int]:
    with wave.open(str(path), "rb") as wav:
        channels = wav.getnchannels()
        sample_rate = wav.getframerate()
        frames = wav.getnframes()
        sample_width = wav.getsampwidth()
        raw = wav.readframes(frames)

    if sample_width == 2:
        data = np.frombuffer(raw, dtype="<i2").astype(np.float32) / float(2**15)
    elif sample_width == 3:
        u8 = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3)
        values = (u8[:, 0].astype(np.int32)
                  | (u8[:, 1].astype(np.int32) << 8)
                  | (u8[:, 2].astype(np.int32) << 16))
        values = np.where(values & 0x800000, values - 0x1000000, values)
        data = values.astype(np.float32) / float(2**23)
    elif sample_width == 4:
        data = np.frombuffer(raw, dtype="<i4").astype(np.float32) / float(2**31)
    else:
        raise ValueError(f"Unsupported WAV sample width {sample_width}: {path}")

    return data.reshape(-1, channels).T.astype(np.float32, copy=False), sample_rate


def mono(audio: np.ndarray) -> np.ndarray:
    return np.mean(audio, axis=0).astype(np.float32, copy=False)


def band_power_db(samples: np.ndarray, sample_rate: int, low_hz: float, high_hz: float) -> float:
    if samples.size < 64:
        return -240.0
    window = np.hanning(samples.size).astype(np.float32)
    spectrum = np.fft.rfft(samples * window)
    freqs = np.fft.rfftfreq(samples.size, 1.0 / sample_rate)
    mask = (freqs >= low_hz) & (freqs < high_hz)
    if not np.any(mask):
        return -240.0
    return db_from_power(float(np.mean(np.abs(spectrum[mask]) ** 2)))


def band_rms_db(audio: np.ndarray, sample_rate: int, low_hz: float, high_hz: float, mask: np.ndarray | None = None) -> float:
    x = mono(audio)
    if mask is not None:
        x = x[mask]
    return band_power_db(x, sample_rate, low_hz, high_hz)


def rms_db(audio: np.ndarray, mask: np.ndarray | None = None) -> float:
    x = audio if mask is None else audio[:, mask]
    if x.size == 0:
        return -240.0
    return db_from_rms(float(np.sqrt(np.mean(x * x, dtype=np.float64))))


def peak_db(audio: np.ndarray, mask: np.ndarray | None = None) -> float:
    x = audio if mask is None else audio[:, mask]
    if x.size == 0:
        return -240.0
    return db_from_rms(float(np.max(np.abs(x))))


def crest_db(audio: np.ndarray, mask: np.ndarray | None = None) -> float:
    return peak_db(audio, mask) - rms_db(audio, mask)


def frame_band_levels(x: np.ndarray, sample_rate: int, start: int, frame: int) -> tuple[float, float, float, float, float]:
    segment = x[start:start + frame]
    if segment.size < frame:
        segment = np.pad(segment, (0, frame - segment.size))
    window = np.hanning(frame).astype(np.float32)
    spectrum = np.fft.rfft(segment * window)
    freqs = np.fft.rfftfreq(frame, 1.0 / sample_rate)
    power = np.abs(spectrum) ** 2

    def band(low: float, high: float) -> float:
        mask = (freqs >= low) & (freqs < high)
        return math.sqrt(float(np.mean(power[mask])) + 1.0e-24) if np.any(mask) else 0.0

    return (
        band(300.0, 4000.0),
        band(4000.0, 6000.0),
        band(6000.0, 9000.0),
        band(9000.0, 12000.0),
        band(12000.0, min(22000.0, sample_rate * 0.49)),
    )


def detect_sibilance_bursts(x: np.ndarray, sample_rate: int) -> list[dict[str, float]]:
    frame = 2048
    hop = 512
    active_frames: list[tuple[int, float]] = []
    for start in range(0, max(1, x.size - frame + 1), hop):
        low, b46, b69, b912, air = frame_band_levels(x, sample_rate, start, frame)
        sibilance = math.sqrt(b46 * b46 + b69 * b69)
        broad = math.sqrt(low * low + b46 * b46 + b69 * b69 + b912 * b912 + air * air)
        ratio_to_low = sibilance / max(low, 1.0e-9)
        ratio_to_air = sibilance / max(air, 1.0e-9)
        ratio_to_broad = sibilance / max(broad, 1.0e-9)
        score = min(ratio_to_low / 0.18, ratio_to_air / 1.25, ratio_to_broad / 0.28)
        if sibilance > 0.004 and score > 1.0:
            active_frames.append((start, score))

    bursts: list[dict[str, float]] = []
    current_start: int | None = None
    current_stop = 0
    current_score = 0.0
    for start, score in active_frames:
        stop = start + frame
        if current_start is None or start > current_stop + hop:
            if current_start is not None and current_stop - current_start >= int(0.030 * sample_rate):
                bursts.append({
                    "start_seconds": current_start / sample_rate,
                    "end_seconds": current_stop / sample_rate,
                    "score": current_score,
                })
            current_start = start
            current_score = score
        else:
            current_score = max(current_score, score)
        current_stop = max(current_stop, stop)

    if current_start is not None and current_stop - current_start >= int(0.030 * sample_rate):
        bursts.append({
            "start_seconds": current_start / sample_rate,
            "end_seconds": current_stop / sample_rate,
            "score": current_score,
        })

    return bursts


def mask_from_bursts(length: int, sample_rate: int, bursts: list[dict[str, float]], pad_seconds: float = 0.015) -> np.ndarray:
    mask = np.zeros(length, dtype=bool)
    pad = int(pad_seconds * sample_rate)
    for burst in bursts:
        start = max(0, int(burst["start_seconds"] * sample_rate) - pad)
        stop = min(length, int(burst["end_seconds"] * sample_rate) + pad)
        mask[start:stop] = True
    return mask


def detect_voice_mask(audio: np.ndarray, sample_rate: int) -> np.ndarray:
    x = np.abs(mono(audio))
    frame = int(sample_rate * 0.020)
    hop = int(sample_rate * 0.010)
    env = np.zeros_like(x, dtype=np.float32)
    frame_values: list[float] = []
    for start in range(0, x.size, hop):
        stop = min(x.size, start + frame)
        value = float(np.sqrt(np.mean(x[start:stop] * x[start:stop], dtype=np.float64))) if stop > start else 0.0
        env[start:stop] = value
        frame_values.append(value)
    values = np.asarray(frame_values, dtype=np.float32)
    threshold = max(float(np.percentile(values, 62)) * 0.48,
                    float(np.percentile(values, 20)) * 2.0,
                    10.0 ** (-58.0 / 20.0))
    mask = env > threshold
    if np.count_nonzero(mask) < mask.size * 0.05:
        mask[:] = True
    return mask


def detect_onset_tail_masks(audio: np.ndarray, sample_rate: int) -> tuple[np.ndarray, np.ndarray]:
    x = np.abs(mono(audio))
    frame = int(sample_rate * 0.010)
    hop = int(sample_rate * 0.005)
    frame_env: list[float] = []
    starts: list[int] = []
    for start in range(0, x.size, hop):
        stop = min(x.size, start + frame)
        frame_env.append(float(np.sqrt(np.mean(x[start:stop] * x[start:stop], dtype=np.float64))) if stop > start else 0.0)
        starts.append(start)
    env = np.asarray(frame_env, dtype=np.float32)
    delta = np.diff(env, prepend=env[:1])
    threshold = max(float(np.percentile(delta, 94)), 10.0 ** (-54.0 / 20.0))
    onset = np.zeros_like(x, dtype=bool)
    tail = np.zeros_like(x, dtype=bool)
    for i, value in enumerate(delta):
        if value > threshold:
            start = starts[i]
            onset[start:min(x.size, start + int(0.050 * sample_rate))] = True
        if i > 0 and env[i] < env[i - 1] * 0.72 and env[i] > 10.0 ** (-58.0 / 20.0):
            start = starts[i]
            tail[start:min(x.size, start + int(0.090 * sample_rate))] = True
    return onset, tail


def analyze_pair_metrics(reference: np.ndarray, processed: np.ndarray, sample_rate: int) -> dict[str, float | int]:
    ref_mono = mono(reference)
    bursts = detect_sibilance_bursts(ref_mono, sample_rate)
    burst_mask = mask_from_bursts(ref_mono.size, sample_rate, bursts)
    outside_burst = ~burst_mask
    voice_mask = detect_voice_mask(reference, sample_rate)
    onset_mask, tail_mask = detect_onset_tail_masks(reference, sample_rate)

    if not np.any(burst_mask):
        burst_mask = voice_mask

    metrics: dict[str, float | int] = {
        "sibilance_burst_count": int(len(bursts)),
        "peak_sibilance_reduction_db": peak_db(processed, burst_mask) - peak_db(reference, burst_mask),
        "average_sibilance_band_change_db": band_rms_db(processed, sample_rate, 4000.0, 9000.0, burst_mask)
        - band_rms_db(reference, sample_rate, 4000.0, 9000.0, burst_mask),
        "band_4_6k_change_db": band_rms_db(processed, sample_rate, 4000.0, 6000.0, burst_mask)
        - band_rms_db(reference, sample_rate, 4000.0, 6000.0, burst_mask),
        "band_6_9k_change_db": band_rms_db(processed, sample_rate, 6000.0, 9000.0, burst_mask)
        - band_rms_db(reference, sample_rate, 6000.0, 9000.0, burst_mask),
        "band_9_12k_change_db": band_rms_db(processed, sample_rate, 9000.0, 12000.0, burst_mask)
        - band_rms_db(reference, sample_rate, 9000.0, 12000.0, burst_mask),
        "air_12k_plus_retention_outside_bursts_db": band_rms_db(processed, sample_rate, 12000.0, min(22000.0, sample_rate * 0.49), outside_burst)
        - band_rms_db(reference, sample_rate, 12000.0, min(22000.0, sample_rate * 0.49), outside_burst),
        "broadband_vocal_level_change_db": rms_db(processed, voice_mask) - rms_db(reference, voice_mask),
        "overall_rms_change_db": rms_db(processed) - rms_db(reference),
        "crest_change_db": crest_db(processed, voice_mask) - crest_db(reference, voice_mask),
        "onset_attenuation_db": rms_db(processed, onset_mask) - rms_db(reference, onset_mask) if np.any(onset_mask) else 0.0,
        "tail_attenuation_db": rms_db(processed, tail_mask) - rms_db(reference, tail_mask) if np.any(tail_mask) else 0.0,
    }
    return metrics


def renderer_binary() -> Path:
    path = ROOT / "Builds" / "Mac" / "SuperVoxV2A2BBlackboxRenderer"
    if not path.exists():
        raise FileNotFoundError(f"Renderer not built: {path}")
    return path


def copy_input_files() -> list[dict[str, str]]:
    copied: list[dict[str, str]] = []
    for item in AUDIO_SOURCES:
        source = Path(item["path"])
        if not source.exists():
            raise FileNotFoundError(source)
        target = INPUT_DIR / f"{item['id']}.wav"
        shutil.copy2(source, target)
        copied_item = dict(item)
        copied_item["copied_path"] = str(target)
        copied.append(copied_item)
    (TEST_ROOT / "input_manifest.json").write_text(json.dumps({
        "reference_zip": str(REFERENCE_ZIP),
        "render_seconds_per_long_clip": RENDER_SECONDS,
        "audio": copied,
    }, indent=2, ensure_ascii=False), encoding="utf-8")
    return copied


def run_renderer(copied: list[dict[str, str]]) -> None:
    binary = renderer_binary()
    env = dict(os.environ)
    env["SUPERVOX_A2B_MAX_SECONDS"] = str(RENDER_SECONDS)
    for item in copied:
        subprocess.run([
            str(binary),
            item["copied_path"],
            str(RENDER_DIR),
            item["id"],
            item["profile"],
        ], cwd=ROOT, env=env, check=True)


def rendered_variants(stem: str) -> dict[str, Path]:
    return {
        "AI_ON_A2": RENDER_DIR / f"{stem}__AI_ON_A2.wav",
        "AI_ON_A2_SIBILANCE_SAFE": RENDER_DIR / f"{stem}__AI_ON_A2_SIBILANCE_SAFE.wav",
        "AI_ON_A2_MUSIC_SMOOTH": RENDER_DIR / f"{stem}__AI_ON_A2_MUSIC_SMOOTH.wav",
        "AI_ON_A2_STREAMER_STRONG": RENDER_DIR / f"{stem}__AI_ON_A2_STREAMER_STRONG.wav",
    }


def analyze_outputs(copied: list[dict[str, str]]) -> list[dict[str, Any]]:
    rows: list[dict[str, Any]] = []
    for item in copied:
        reference_path = RENDER_DIR / f"{item['id']}__AI_OFF.wav"
        reference, sample_rate = read_wav(reference_path)
        for comparison, output_path in rendered_variants(item["id"]).items():
            processed, processed_rate = read_wav(output_path)
            if processed_rate != sample_rate:
                raise ValueError(f"Sample rate mismatch: {reference_path} vs {output_path}")
            metrics = analyze_pair_metrics(reference, processed, sample_rate)
            rows.append({
                "id": item["id"],
                "role": item["role"],
                "profile": item["profile"],
                "comparison": comparison,
                "reference": str(reference_path),
                "processed": str(output_path),
                **metrics,
            })
    return rows


def fmt(value: Any) -> str:
    if isinstance(value, float):
        return f"{value:.3f}"
    return str(value)


def write_analysis(rows: list[dict[str, Any]]) -> None:
    json_path = TEST_ROOT / "analysis_summary.json"
    md_path = TEST_ROOT / "analysis_summary.md"
    json_path.write_text(json.dumps(rows, indent=2, ensure_ascii=False), encoding="utf-8")

    lines = [
        "# Super Vox V2 A2-B User Audio Analysis Summary",
        "",
        "All metrics compare rendered AI variants against the level-matched `AI_OFF` reference for the same source clip.",
        "",
        "| Clip | Comparison | S bursts | Sib avg dB | 12k+ air dB | Vocal dB | Crest dB | Onset dB | Tail dB |",
        "| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for row in rows:
        lines.append(
            f"| {row['id']} | {row['comparison']} | {row['sibilance_burst_count']} | "
            f"{fmt(row['average_sibilance_band_change_db'])} | "
            f"{fmt(row['air_12k_plus_retention_outside_bursts_db'])} | "
            f"{fmt(row['broadband_vocal_level_change_db'])} | "
            f"{fmt(row['crest_change_db'])} | "
            f"{fmt(row['onset_attenuation_db'])} | "
            f"{fmt(row['tail_attenuation_db'])} |"
        )
    lines.extend([
        "",
        "Interpretation notes:",
        "",
        "- Negative sibilance-band numbers mean the rendered version has less 4-9 kHz energy during detected S/T/SH-like bursts.",
        "- 12k+ air should stay near 0 dB outside detected sibilance bursts; large negative values suggest dulling.",
        "- Vocal, onset, tail, and crest deltas are measurement aids only. Final approval still requires user listening.",
    ])
    md_path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def link_or_copy(source: Path, target: Path) -> None:
    if target.exists():
        target.unlink()
    try:
        os.link(source, target)
    except OSError:
        shutil.copy2(source, target)


def write_readme() -> None:
    text = """# Super Vox V2 A2-B Listening Package

This package is for human A/B listening only. It does not mean A2-B is approved.

## Files

- `Rendered/*__AI_OFF.wav`: AI frontend bypass reference.
- `Rendered/*__AI_ON_A2.wav`: current A2 AI frontend behavior.
- `Rendered/*__AI_ON_A2_SIBILANCE_SAFE.wav`: offline-only de-ess safety candidate.
- `Rendered/*__AI_ON_A2_MUSIC_SMOOTH.wav`: offline-only smoother Music candidate.
- `Rendered/*__AI_ON_A2_STREAMER_STRONG.wav`: offline-only stronger noise-safe Streamer candidate.
- `analysis_summary.md` and `analysis_summary.json`: measurement aids.

## Streamer Checklist

1. Is noise lower?
2. Does voice tone stay the same?
3. Does high-frequency brightness change?
4. Does it feel more compressed?
5. Are consonants natural?

## Music Checklist

1. Does noisy material clean up more?
2. Are breath, onset, and tails preserved?
3. Does vocal expression stay clear?
4. Does AI ON sound smoother and natural?
5. Does high air stay intact?

## Sibilance Checklist

1. Are S/T/SH less painful?
2. Is the vocal still open?
3. Is 12k+ air preserved?
4. Is there lisp or dullness?
5. Is there pumping?
"""
    (PACKAGE_DIR / "README_LISTENING.md").write_text(text, encoding="utf-8")


def build_package() -> None:
    for wav in sorted(RENDER_DIR.glob("*.wav")):
        link_or_copy(wav, PACKAGE_RENDER_DIR / wav.name)
    for path in (TEST_ROOT / "analysis_summary.json", TEST_ROOT / "analysis_summary.md", TEST_ROOT / "input_manifest.json"):
        link_or_copy(path, PACKAGE_DIR / path.name)
    write_readme()


def summarize_rows(rows: list[dict[str, Any]], comparison: str) -> dict[str, float]:
    selected = [row for row in rows if row["comparison"] == comparison]
    if not selected:
        return {}
    keys = [
        "average_sibilance_band_change_db",
        "air_12k_plus_retention_outside_bursts_db",
        "broadband_vocal_level_change_db",
        "crest_change_db",
        "onset_attenuation_db",
        "tail_attenuation_db",
    ]
    return {key: float(np.mean([float(row[key]) for row in selected])) for key in keys}


def write_report(copied: list[dict[str, str]], rows: list[dict[str, Any]]) -> None:
    a2 = summarize_rows(rows, "AI_ON_A2")
    sibilance = summarize_rows(rows, "AI_ON_A2_SIBILANCE_SAFE")
    music = summarize_rows(rows, "AI_ON_A2_MUSIC_SMOOTH")
    streamer = summarize_rows(rows, "AI_ON_A2_STREAMER_STRONG")
    rendered_files = sorted(str(path) for path in RENDER_DIR.glob("*.wav"))
    lines = [
        "# Super Vox V2 A2-B Blackbox AI Listening Experiment Report",
        "",
        "## 1. User Audio Files Processed",
        "",
    ]
    for item in copied:
        lines.append(f"- `{item['id']}`: {item['role']} ({item['profile']}) from `{item['path']}`")
    lines.extend([
        "",
        f"Reference zip inspected/listed: `{REFERENCE_ZIP}`.",
        "",
        "## 2. Rendered Comparison Files",
        "",
        f"- Rendered WAV count: {len(rendered_files)}",
        f"- Render folder: `{RENDER_DIR}`",
        f"- Listening package: `{PACKAGE_DIR}`",
        "",
        "## 3. Level Matching Method",
        "",
        "The renderer builds a voice-active mask from the AI_OFF input, then matches each AI/candidate render to the reference voice-region RMS with gain limited to +/-1.5 dB. This avoids loudness bias without mastering, limiting, or broadband enhancement.",
        "",
        "## 4. Sibilance Analysis Method",
        "",
        "The analysis detects S/T/SH-like bursts by comparing 4-9 kHz energy against low-band, broadband, and 12k+ air energy. It reports 4-6, 6-9, 9-12, and 12k+ changes, plus vocal RMS, crest, onset, and tail deltas.",
        "",
        "## 5. Streamer AI Observations",
        "",
        f"- Current A2 average vocal change: {a2.get('broadband_vocal_level_change_db', 0.0):.3f} dB.",
        f"- Streamer-strong candidate average sibilance-band change: {streamer.get('average_sibilance_band_change_db', 0.0):.3f} dB.",
        "Streamer-strong is an offline audition target only; it uses existing noiseSafe profile rendering and does not change the plugin.",
        "",
        "## 6. Music AI Observations",
        "",
        f"- Current A2 average onset change: {a2.get('onset_attenuation_db', 0.0):.3f} dB.",
        f"- Music-smooth candidate average onset change: {music.get('onset_attenuation_db', 0.0):.3f} dB.",
        "Music-smooth reduces the effective A2 wet difference for listening, intended to audition less high-frequency/compression-feel movement.",
        "",
        "## 7. Sibilance / Air Retention Observations",
        "",
        f"- Current A2 average sibilance-band change: {a2.get('average_sibilance_band_change_db', 0.0):.3f} dB.",
        f"- Sibilance-safe candidate average sibilance-band change: {sibilance.get('average_sibilance_band_change_db', 0.0):.3f} dB.",
        f"- Sibilance-safe candidate average 12k+ outside-burst air change: {sibilance.get('air_12k_plus_retention_outside_bursts_db', 0.0):.3f} dB.",
        "",
        "## 8. Candidate Variants",
        "",
        "- `AI_ON_A2_SIBILANCE_SAFE`: offline dynamic de-ess candidate, 4-9 kHz event-only attenuation.",
        "- `AI_ON_A2_MUSIC_SMOOTH`: offline dry-protected smoother candidate.",
        "- `AI_ON_A2_STREAMER_STRONG`: offline stronger noise-safe candidate.",
        "",
        "## 9. Recommended Next Action",
        "",
        "User should audition AI_OFF vs AI_ON_A2 first, then compare candidate variants only where current A2 feels too bright, compressed, noisy, or sibilant. Do not merge any candidate into production until the listening notes are explicit.",
        "",
        "## 10. Whether Production AI Code Changed",
        "",
        "NO. `Source/AI/AiFrontend.cpp` and `.h` were not changed in A2-B.",
        "",
        "## 11. Build / AU Result",
        "",
        "Production DSP was not changed, so AU validation was not required by the A2-B instruction. The offline renderer target was built and used for this package.",
        "",
        "## Analysis Outputs",
        "",
        f"- `{TEST_ROOT / 'analysis_summary.json'}`",
        f"- `{TEST_ROOT / 'analysis_summary.md'}`",
        f"- `{RESEARCH_NOTES_PATH}`",
    ])
    REPORT_PATH.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main() -> int:
    ensure_dirs()
    copied = copy_input_files()
    run_renderer(copied)
    rows = analyze_outputs(copied)
    write_analysis(rows)
    build_package()
    write_report(copied, rows)
    print(json.dumps({
        "processed_clips": [item["id"] for item in copied],
        "rendered_wavs": len(list(RENDER_DIR.glob("*.wav"))),
        "analysis_summary_json": str(TEST_ROOT / "analysis_summary.json"),
        "analysis_summary_md": str(TEST_ROOT / "analysis_summary.md"),
        "listening_package": str(PACKAGE_DIR),
        "report": str(REPORT_PATH),
    }, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

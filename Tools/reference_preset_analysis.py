#!/usr/bin/env python3
import csv
import json
import math
import os
import struct
import wave
from pathlib import Path

import numpy as np


ROOT = Path("Docs/Phase4/ReferencePresetTuning")
REFERENCE_ROOT = Path("/Users/warsx/X-Lee/plugin design by xlee/Super Vox/reference")
BEFORE_DIR = ROOT / "Renders" / "before_raw"


BANDS = {
    "warmth_120_300": (120.0, 300.0),
    "body_mud_300_800": (300.0, 800.0),
    "focus_1k_3k": (1000.0, 3000.0),
    "presence_3k_6k": (3000.0, 6000.0),
    "sibilance_5k5_10k5": (5500.0, 10500.0),
    "air_10k_16k": (10000.0, 16000.0),
}


def read_wav(path: Path, max_seconds: float = 45.0):
    with wave.open(str(path), "rb") as w:
        channels = w.getnchannels()
        sr = w.getframerate()
        sampwidth = w.getsampwidth()
        frames = min(w.getnframes(), int(sr * max_seconds))
        raw = w.readframes(frames)

    if sampwidth == 2:
        data = np.frombuffer(raw, dtype="<i2").astype(np.float32) / 32768.0
    elif sampwidth == 3:
        b = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3)
        vals = (b[:, 0].astype(np.int32)
                | (b[:, 1].astype(np.int32) << 8)
                | (b[:, 2].astype(np.int32) << 16))
        vals = np.where(vals & 0x800000, vals - 0x1000000, vals)
        data = vals.astype(np.float32) / 8388608.0
    elif sampwidth == 4:
        data = np.frombuffer(raw, dtype="<i4").astype(np.float32) / 2147483648.0
    else:
        raise ValueError(f"unsupported sample width {sampwidth}: {path}")

    if channels > 1:
        data = data.reshape(-1, channels)
    else:
        data = data.reshape(-1, 1)
    return data, sr


def db(x):
    return 20.0 * math.log10(max(float(x), 1.0e-12))


def band_db(mono, sr, lo, hi):
    if len(mono) < 2048:
        return -240.0
    n = min(len(mono), sr * 45)
    x = mono[:n].astype(np.float64)
    x = x - np.mean(x)
    win = np.hanning(len(x))
    spec = np.fft.rfft(x * win)
    freqs = np.fft.rfftfreq(len(x), 1.0 / sr)
    mask = (freqs >= lo) & (freqs < hi)
    if not np.any(mask):
        return -240.0
    energy = np.mean(np.abs(spec[mask]) ** 2)
    return 10.0 * math.log10(max(float(energy), 1.0e-24))


def envelope_metrics(mono, sr):
    frame = max(256, int(sr * 0.050))
    hop = max(128, int(sr * 0.010))
    if len(mono) < frame:
        return {"short_rms_std_db": 0.0, "tail_proxy_db": -240.0}
    vals = []
    for start in range(0, len(mono) - frame + 1, hop):
        chunk = mono[start:start + frame]
        vals.append(db(np.sqrt(np.mean(chunk * chunk))))
    vals = np.array(vals)
    active = vals[vals > np.percentile(vals, 70)]
    short_std = float(np.std(active)) if len(active) else 0.0
    tail_proxy = float(np.percentile(vals, 25) - np.percentile(vals, 75))
    return {"short_rms_std_db": short_std, "tail_proxy_db": tail_proxy}


def metrics_for(path: Path):
    audio, sr = read_wav(path)
    mono = audio.mean(axis=1)
    peak = float(np.max(np.abs(audio))) if audio.size else 0.0
    rms = float(np.sqrt(np.mean(audio * audio))) if audio.size else 0.0
    left = audio[:, 0]
    right = audio[:, 1] if audio.shape[1] > 1 else audio[:, 0]
    corr = 0.0
    if np.std(left) > 1.0e-9 and np.std(right) > 1.0e-9:
        corr = float(np.corrcoef(left, right)[0, 1])
    bands = {name: band_db(mono, sr, lo, hi) for name, (lo, hi) in BANDS.items()}
    total_band = band_db(mono, sr, 80.0, 18000.0)
    rel_bands = {name + "_rel": val - total_band for name, val in bands.items()}
    env = envelope_metrics(mono, sr)
    return {
        "path": str(path),
        "folder": path.parent.name,
        "file": path.name,
        "sample_rate": sr,
        "duration_seconds": round(len(mono) / sr, 3),
        "rms_db": round(db(rms), 3),
        "peak_db": round(db(peak), 3),
        "crest_db": round(db(peak) - db(rms), 3),
        "stereo_correlation": round(corr, 4),
        **{k: round(v, 3) for k, v in rel_bands.items()},
        **{k: round(v, 3) for k, v in env.items()},
    }


def folder_character(rows):
    out = {}
    for folder in sorted(set(r["folder"] for r in rows)):
        group = [r for r in rows if r["folder"] == folder]
        numeric = {}
        for key in group[0]:
            if isinstance(group[0][key], (int, float)):
                numeric[key] = round(float(np.mean([g[key] for g in group])), 3)
        out[folder] = {
            "files": len(group),
            "mean": numeric,
        }
    return out


def main():
    (ROOT / "Reports").mkdir(parents=True, exist_ok=True)
    (ROOT / "Metrics").mkdir(parents=True, exist_ok=True)
    (ROOT / "ReferenceInventory").mkdir(parents=True, exist_ok=True)

    refs = sorted(p for p in REFERENCE_ROOT.rglob("*.wav") if p.is_file())
    ref_rows = [metrics_for(p) for p in refs]
    before_rows = [metrics_for(p) for p in sorted(BEFORE_DIR.glob("*.wav"))]

    inv_path = ROOT / "ReferenceInventory" / "reference_file_inventory.csv"
    with inv_path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(ref_rows[0].keys()))
        writer.writeheader()
        writer.writerows(ref_rows)

    preset_map = {
        "streamer_live_ready": {"folders": ["主播"], "references": ["开播 1.wav", "开播 2.wav", "开播 3.wav"], "direction": "dry close stable streamer"},
        "streamer_pure_voice": {"folders": ["主播"], "references": ["开播 1.wav", "开播 2.wav"], "direction": "cleanest natural streamer"},
        "streamer_radio_body": {"folders": ["主播"], "references": ["主播-电台.wav"], "direction": "warm magnetic radio body"},
        "streamer_bright_cut": {"folders": ["主播"], "references": ["开播 3.wav", "游戏.wav"], "direction": "brighter penetration"},
        "streamer_noise_safe": {"folders": ["主播"], "references": ["开播 1.wav", "开播 2.wav", "开播 3.wav"], "direction": "dry cleanup, no word cutting"},
        "streamer_zero_lag_game": {"folders": ["主播"], "references": ["游戏.wav"], "direction": "dry low latency game voice"},
        "music_hit_vocal": {"folders": ["流行 男", "流行 女"], "references": ["attention 流行男.wav", "after last night 流行男.wav", "please please please 流行女.wav", "thank u next 流行女.wav"], "direction": "modern pop/R&B anchor"},
        "music_viral_pop": {"folders": ["流行 女"], "references": ["please please please 流行女.wav", "thank u next 流行女.wav", "hypntized 流行女.wav"], "direction": "sweet catchy online pop"},
        "music_sweet_air": {"folders": ["流行 女"], "references": ["tears  流行女.wav", "brides of the feather 流行女.wav", "光年之外 流行女.wav"], "direction": "airy female premium top"},
        "music_close_emotion": {"folders": ["流行 男", "流行 女"], "references": ["out of time 流行男.wav", "愿与愁 流行男.wav", "chihro 流行女.wav"], "direction": "close emotional detailed"},
        "music_rap_forward": {"folders": ["说唱"], "references": ["luther 说唱.wav", "not like us 说唱.wav", "被你骗和你吻 说唱.wav"], "direction": "forward controlled rap"},
        "music_hype_shout": {"folders": ["主播"], "references": ["喊麦主播.wav"], "direction": "dry hype/shout impact"},
        "music_wide_anthem": {"folders": ["流行 女", "流行 男"], "references": ["光年之外 流行女.wav", "beautiful pepole 流行男.wav", "fragment of time 流行男.wav"], "direction": "bigger emotional space"},
        "music_vintage_glue": {"folders": ["复古"], "references": ["tack a chance 复古.wav", "the hills 复古.wav", "pilot 复古.wav"], "direction": "warm analog glue"},
    }

    out = {
        "reference_root": str(REFERENCE_ROOT),
        "reference_count": len(ref_rows),
        "folder_character": folder_character(ref_rows),
        "preset_reference_map": preset_map,
        "before_render_metrics": before_rows,
        "ignored_references": [],
    }
    (ROOT / "Metrics" / "preset_reference_map.json").write_text(json.dumps(out, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps({"reference_count": len(ref_rows), "folders": sorted(out["folder_character"].keys())}, ensure_ascii=False))


if __name__ == "__main__":
    main()

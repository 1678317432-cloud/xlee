#!/usr/bin/env python3
"""Generate Super Vox Phase 3 premium motion assets.

This creates external transparent RGBA frame sequences for the UI motion layer.
The source images are generated as scene-space light paths, not plugin paint code.
"""

from __future__ import annotations

import math
import shutil
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

try:
    import numpy as np
except Exception:  # pragma: no cover - fallback only for local tool portability
    np = None


PROJECT_ROOT = Path(__file__).resolve().parents[1]
MOTION_ROOT = PROJECT_ROOT / "Resources" / "UI" / "Motion"
FRAME_COUNT = 60
GLOBAL_SIZE = (1672, 941)
ORB_SIZE = (768, 768)
TAU = math.tau


PALETTES = {
    "Music": {
        "primary": (255, 197, 79),
        "secondary": (255, 230, 169),
        "accent": (255, 146, 35),
        "soft": (255, 215, 120),
    },
    "Streamer": {
        "primary": (50, 174, 255),
        "secondary": (128, 226, 255),
        "accent": (18, 108, 255),
        "soft": (99, 210, 255),
    },
}


def smoothstep(edge0: float, edge1: float, value):
    if np is not None:
        x = np.clip((value - edge0) / (edge1 - edge0), 0.0, 1.0)
        return x * x * (3.0 - 2.0 * x)
    if value <= edge0:
        return 0.0
    if value >= edge1:
        return 1.0
    x = (value - edge0) / (edge1 - edge0)
    return x * x * (3.0 - 2.0 * x)


def reset_frame_dir(path: Path) -> None:
    path.mkdir(parents=True, exist_ok=True)
    for child in path.iterdir():
        if not child.is_file():
            continue
        if not child.name.startswith("frame_") or child.suffix.lower() != ".png":
            continue
        child.unlink()


def rgba(color: tuple[int, int, int], alpha: int) -> tuple[int, int, int, int]:
    return (color[0], color[1], color[2], alpha)


def multiply_alpha(image: Image.Image, mask: Image.Image) -> Image.Image:
    if np is None:
        r, g, b, a = image.split()
        a = Image.eval(Image.composite(a, Image.new("L", a.size, 0), mask), lambda v: v)
        image.putalpha(a)
        return image

    arr = np.asarray(image.convert("RGBA")).astype(np.float32)
    mask_arr = np.asarray(mask.convert("L")).astype(np.float32) / 255.0
    arr[..., 3] *= mask_arr
    return Image.fromarray(np.clip(arr, 0, 255).astype(np.uint8), "RGBA")


def scene_edge_mask(size: tuple[int, int], x_fade: float = 0.042, y_fade: float = 0.05) -> Image.Image:
    w, h = size
    if np is None:
        mask = Image.new("L", size, 0)
        draw = ImageDraw.Draw(mask)
        inset_x = int(w * x_fade)
        inset_y = int(h * y_fade)
        draw.rounded_rectangle((inset_x, inset_y, w - inset_x, h - inset_y), radius=32, fill=255)
        return mask.filter(ImageFilter.GaussianBlur(max(inset_x, inset_y) * 0.45))

    yy, xx = np.mgrid[0:h, 0:w]
    dx = np.minimum(xx, (w - 1) - xx) / max(1.0, w * x_fade)
    dy = np.minimum(yy, (h - 1) - yy) / max(1.0, h * y_fade)
    m = smoothstep(0.0, 1.0, np.minimum(dx, dy))
    return Image.fromarray(np.clip(m * 255.0, 0, 255).astype(np.uint8), "L")


def soft_circle_mask(size: tuple[int, int], radius_fraction: float = 0.492) -> Image.Image:
    w, h = size
    cx = (w - 1) * 0.5
    cy = (h - 1) * 0.5
    radius = min(w, h) * radius_fraction

    if np is None:
        mask = Image.new("L", size, 0)
        draw = ImageDraw.Draw(mask)
        pad = min(w, h) * (0.5 - radius_fraction)
        draw.ellipse((pad, pad, w - pad, h - pad), fill=255)
        return mask.filter(ImageFilter.GaussianBlur(2.2))

    yy, xx = np.mgrid[0:h, 0:w]
    dist = np.sqrt((xx - cx) ** 2 + (yy - cy) ** 2)
    edge = radius * 0.035
    m = 1.0 - smoothstep(radius - edge, radius + edge, dist)
    return Image.fromarray(np.clip(m * 255.0, 0, 255).astype(np.uint8), "L")


def add_line_layer(
    base: Image.Image,
    points: list[tuple[float, float]],
    color: tuple[int, int, int],
    glow_width: int,
    glow_alpha: int,
    core_width: int,
    core_alpha: int,
    blur: float,
) -> None:
    glow = Image.new("RGBA", base.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow, "RGBA")
    gd.line(points, fill=rgba(color, glow_alpha), width=glow_width, joint="curve")
    glow = glow.filter(ImageFilter.GaussianBlur(blur))
    base.alpha_composite(glow)

    core = Image.new("RGBA", base.size, (0, 0, 0, 0))
    cd = ImageDraw.Draw(core, "RGBA")
    cd.line(points, fill=rgba(color, core_alpha), width=core_width, joint="curve")
    core = core.filter(ImageFilter.GaussianBlur(max(0.8, blur * 0.12)))
    base.alpha_composite(core)


def global_ribbon_points(
    size: tuple[int, int],
    y_base: float,
    amp: float,
    phase: float,
    seed: float,
    drift: float,
    samples: int = 190,
) -> list[tuple[float, float]]:
    w, h = size
    points: list[tuple[float, float]] = []
    for i in range(samples):
        x = -w * 0.055 + (w * 1.11) * (i / (samples - 1))
        n = x / w
        y = (
            y_base
            + math.sin((n * 1.22 + phase * drift + seed) * TAU) * amp
            + math.sin((n * 2.65 - phase * (drift * 0.42) + seed * 0.73) * TAU) * amp * 0.27
            + math.sin((n * 4.2 + phase * 0.17 + seed * 1.61) * TAU) * amp * 0.09
        )
        y += h * 0.022 * math.sin((n * 0.72 + seed * 0.23) * TAU)
        points.append((x, y))
    return points


def render_global_flow(mode: str, out_dir: Path) -> None:
    if np is None:
        raise SystemExit("numpy is required for premium field-based GlobalFlow generation")

    reset_frame_dir(out_dir)
    palette = PALETTES[mode]
    w, h = GLOBAL_SIZE
    yy, xx = np.mgrid[0:h, 0:w]
    xn = xx / float(w)
    yn = yy / float(h)
    edge = np.asarray(scene_edge_mask(GLOBAL_SIZE)).astype(np.float32) / 255.0
    speed = 0.22 if mode == "Music" else 0.30
    primary = np.array(palette["primary"], dtype=np.float32)
    secondary = np.array(palette["secondary"], dtype=np.float32)
    accent = np.array(palette["accent"], dtype=np.float32)

    for frame in range(FRAME_COUNT):
        t = frame / FRAME_COUNT
        field = np.zeros((h, w), dtype=np.float32)
        chroma = np.zeros((h, w), dtype=np.float32)

        # Broad, slow, scene-space light bands. This is intentionally a field,
        # not a moving texture patch or local line overlay.
        ribbon_specs = [
            (0.485, 0.076, 0.078, 0.00, 0.82),
            (0.535, 0.060, 0.064, 0.34, 0.54),
            (0.425, 0.050, 0.086, 0.68, 0.34),
        ]

        for base, amp, width, seed, strength in ribbon_specs:
            center = (
                base
                + np.sin((xn * 1.12 - t * speed + seed) * TAU) * amp
                + np.sin((xn * 2.04 - t * speed * 0.46 + seed * 1.7) * TAU) * amp * 0.22
            )
            band = np.exp(-((yn - center) ** 2) / (2.0 * width * width))
            inner = np.exp(-((yn - center) ** 2) / (2.0 * (width * 0.42) ** 2))
            specular = np.exp(-((yn - (center - width * 0.30)) ** 2) / (2.0 * (width * 0.15) ** 2))
            luster = 0.76 + 0.24 * np.sin((xn * 0.82 + seed * 0.37 + t * 0.10) * TAU)
            caustic_local = (
                np.sin((xn * 6.6 + yn * 2.1 - t * speed * 0.95 + seed) * TAU)
                + np.sin((xn * 3.8 - yn * 2.8 + t * speed * 0.55 + seed * 1.9) * TAU)
            ) * 0.5
            caustic_local = np.clip((caustic_local + 1.0) * 0.5, 0.0, 1.0)
            field += (band * 0.48 + inner * 0.18 + specular * (0.13 + caustic_local * 0.07)) * luster * strength
            chroma += (inner * 0.82 + specular * 0.45) * strength

        veil_center = 0.505 + 0.022 * np.sin((xn * 0.72 + t * 0.08) * TAU)
        veil = np.exp(-((yn - veil_center) ** 2) / (2.0 * 0.185 * 0.185))
        field += veil * (0.055 if mode == "Music" else 0.064)

        # Subtle glass caustic, wide and blurred, to avoid a plain sine-band look.
        caustic = (
            np.sin((xn * 3.0 + yn * 1.2 - t * speed * 0.65) * TAU)
            * np.sin((xn * 1.45 - yn * 1.7 + t * speed * 0.38) * TAU)
        )
        field += np.maximum(caustic, 0.0) * veil * 0.075

        field = np.clip(field * edge, 0.0, 0.72)
        chroma = np.clip(chroma, 0.0, 1.0)
        alpha = np.clip(field * (174 if mode == "Music" else 168), 0, 178).astype(np.uint8)
        mix = np.clip(0.30 + chroma[..., None] * 0.62 + (xn[..., None] * 0.08), 0.0, 1.0)
        rgb = primary * (1.0 - mix) + secondary * mix
        rgb = rgb * (0.84 + field[..., None] * 0.38) + accent * (field[..., None] * 0.10)
        arr = np.zeros((h, w, 4), dtype=np.uint8)
        arr[..., :3] = np.clip(rgb, 0, 255).astype(np.uint8)
        arr[..., 3] = alpha

        image = Image.fromarray(arr, "RGBA").filter(ImageFilter.GaussianBlur(1.8))
        image = multiply_alpha(image, Image.fromarray((edge * 255.0).astype(np.uint8), "L"))
        image.save(out_dir / f"frame_{frame:04d}.png", optimize=True)


def orb_flow_points(
    size: tuple[int, int],
    lane: float,
    amp: float,
    phase: float,
    seed: float,
    samples: int = 150,
) -> list[tuple[float, float]]:
    w, h = size
    cx = w * 0.5
    cy = h * 0.5
    radius = min(w, h) * 0.47
    points: list[tuple[float, float]] = []
    for i in range(samples):
        x = cx - radius * 1.02 + radius * 2.04 * (i / (samples - 1))
        nx = (x - (cx - radius)) / (radius * 2.0)
        y = (
            cy
            + lane * radius
            + math.sin((nx * 1.38 - phase + seed) * TAU) * amp
            + math.sin((nx * 2.86 - phase * 0.58 + seed * 0.49) * TAU) * amp * 0.34
        )
        # Curve inside the orb volume instead of a flat overlay.
        arch = 1.0 - min(1.0, abs((x - cx) / radius)) ** 2
        y += arch * radius * 0.050 * math.sin(TAU * (phase + seed * 0.2))
        points.append((x, y))
    return points


def render_go_orb_flow(mode: str, out_dir: Path) -> None:
    if np is None:
        raise SystemExit("numpy is required for premium field-based GoOrbFlow generation")

    reset_frame_dir(out_dir)
    palette = PALETTES[mode]
    w, h = ORB_SIZE
    yy, xx = np.mgrid[0:h, 0:w]
    x = (xx - (w - 1) * 0.5) / (min(w, h) * 0.47)
    y = (yy - (h - 1) * 0.5) / (min(w, h) * 0.47)
    radius = np.sqrt(x * x + y * y)
    circle = np.asarray(soft_circle_mask(ORB_SIZE, 0.455)).astype(np.float32) / 255.0
    primary = np.array(palette["primary"], dtype=np.float32)
    secondary = np.array(palette["secondary"], dtype=np.float32)
    accent = np.array(palette["accent"], dtype=np.float32)
    speed = 0.34 if mode == "Music" else 0.46

    for frame in range(FRAME_COUNT):
        t = frame / FRAME_COUNT
        phase = t * speed
        field = np.zeros((h, w), dtype=np.float32)
        chroma = np.zeros((h, w), dtype=np.float32)

        radial_glow = np.exp(-(radius ** 2) / (2.0 * 0.58 * 0.58))
        field += radial_glow * (0.075 if mode == "Music" else 0.085)

        for lane, amp, width, seed, strength in [
            (-0.23, 0.105, 0.125, 0.04, 0.56),
            (0.00, 0.125, 0.145, 0.31, 1.00),
            (0.22, 0.092, 0.120, 0.71, 0.70),
        ]:
            center = (
                lane
                + np.sin((x * 0.94 - phase + seed) * TAU) * amp
                + np.sin((x * 1.72 - phase * 0.52 + seed * 1.33) * TAU) * amp * 0.28
            )
            band = np.exp(-((y - center) ** 2) / (2.0 * width * width))
            liquid = 0.80 + 0.20 * np.sin((x * 0.65 + seed + t * 0.10) * TAU)

            # Soft travelling lobe: wraps from left to right and makes direction
            # visible without adding HUD-like arrows or hard marks.
            lobe_x = -0.92 + 1.84 * ((t * (0.42 if mode == "Music" else 0.56) + seed) % 1.0)
            lobe = np.exp(-((x - lobe_x) ** 2) / (2.0 * 0.22 * 0.22))
            energy = band * (0.48 + lobe * 0.70) * liquid * strength
            field += energy
            chroma += band * lobe * strength

        comet_x = -0.86 + 1.72 * ((t * (0.50 if mode == "Music" else 0.64) + 0.17) % 1.0)
        comet_y = 0.03 + 0.12 * np.sin((comet_x * 0.45 + t * 0.20) * TAU)
        right_side = np.maximum(x - comet_x, 0.0)
        left_side = np.maximum(comet_x - x, 0.0)
        comet_tail = np.exp(-(left_side ** 2) / (2.0 * 0.48 * 0.48)) * np.exp(-(right_side ** 2) / (2.0 * 0.13 * 0.13))
        comet_body = np.exp(-((x - comet_x) ** 2) / (2.0 * 0.19 * 0.19))
        comet_cross = np.exp(-((y - comet_y) ** 2) / (2.0 * 0.21 * 0.21))
        comet = (comet_tail * 0.38 + comet_body * 0.42) * comet_cross
        field += comet
        chroma += comet * 0.82

        lower_pool = np.exp(-((y - 0.34) ** 2) / (2.0 * 0.18 * 0.18)) * np.exp(-(x ** 2) / (2.0 * 0.86 * 0.86))
        field += lower_pool * (0.070 if mode == "Music" else 0.080)

        field = np.clip(field * circle, 0.0, 0.72)
        chroma = np.clip(chroma, 0.0, 1.0)
        alpha = np.clip(field * (185 if mode == "Music" else 178), 0, 192).astype(np.uint8)
        mix = np.clip(0.25 + chroma[..., None] * 0.70 + (x[..., None] + 1.0) * 0.045, 0.0, 1.0)
        rgb = primary * (1.0 - mix) + secondary * mix
        rgb = rgb * (0.82 + field[..., None] * 0.42) + accent * (field[..., None] * 0.10)
        arr = np.zeros((h, w, 4), dtype=np.uint8)
        arr[..., :3] = np.clip(rgb, 0, 255).astype(np.uint8)
        arr[..., 3] = alpha

        image = Image.fromarray(arr, "RGBA").filter(ImageFilter.GaussianBlur(2.0))
        image = multiply_alpha(image, Image.fromarray((circle * 255.0).astype(np.uint8), "L"))
        image.save(out_dir / f"frame_{frame:04d}.png", optimize=True)


def clean_old_sheets() -> None:
    for sheet in [
        "music_global_flow_sheet.png",
        "music_go_orb_flow_sheet.png",
        "streamer_global_flow_sheet.png",
        "streamer_go_orb_flow_sheet.png",
    ]:
        path = MOTION_ROOT / sheet
        if path.exists():
            path.unlink()


def prune_noncanonical_frames(path: Path) -> None:
    for child in path.iterdir():
        if not child.is_file():
            continue
        if not child.name.startswith("frame_") or child.suffix.lower() != ".png":
            continue
        stem = child.stem
        if len(stem) != 10 or not stem[6:].isdigit():
            child.unlink()


def main() -> None:
    clean_old_sheets()
    targets = [
        ("Music", "GlobalFlow", render_global_flow),
        ("Streamer", "GlobalFlow", render_global_flow),
        ("Music", "GoOrbFlow", render_go_orb_flow),
        ("Streamer", "GoOrbFlow", render_go_orb_flow),
    ]

    for mode, family, renderer in targets:
        out_dir = MOTION_ROOT / mode / family
        print(f"Generating {mode}/{family} -> {out_dir}")
        renderer(mode, out_dir)
        prune_noncanonical_frames(out_dir)

    # Clear optional slots from earlier failed experiments, if any, without
    # creating replacement placeholders.
    for optional in [
        MOTION_ROOT / "Music" / "CoreGlow",
        MOTION_ROOT / "Streamer" / "CoreGlow",
        MOTION_ROOT / "Music" / "Sparkle",
        MOTION_ROOT / "Streamer" / "Sparkle",
    ]:
        if optional.exists() and not any(optional.glob("frame_*.png")):
            shutil.rmtree(optional)

    print("Generated 4 priority motion frame sequences.")


if __name__ == "__main__":
    main()

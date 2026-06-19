#!/usr/bin/env python3
"""Validate Super Vox transparent motion assets against the manifest.

This script is intentionally conservative. Disabled/missing manifest slots are
reported as missing, while enabled/ready slots must pass alpha, dimension, frame
count, and naming checks.
"""

from __future__ import annotations

import argparse
import json
import re
from pathlib import Path
from typing import Any

from PIL import Image


def has_transparent_border(image: Image.Image, min_transparent_ratio: float = 0.92) -> tuple[bool, float]:
    rgba = image.convert("RGBA")
    width, height = rgba.size
    if width == 0 or height == 0:
        return False, 0.0

    alpha = rgba.getchannel("A")
    coords = []
    coords.extend((x, 0) for x in range(width))
    coords.extend((x, height - 1) for x in range(width))
    coords.extend((0, y) for y in range(height))
    coords.extend((width - 1, y) for y in range(height))
    transparent = sum(1 for x, y in coords if alpha.getpixel((x, y)) <= 4)
    ratio = transparent / max(1, len(coords))
    return ratio >= min_transparent_ratio, ratio


def validate_image(path: Path, expected_width: int, expected_height: int) -> list[str]:
    errors: list[str] = []
    if not path.exists():
        return [f"missing file: {path}"]

    with Image.open(path) as image:
        if image.size != (expected_width, expected_height):
            errors.append(f"dimension mismatch: {image.size[0]}x{image.size[1]}, expected {expected_width}x{expected_height}")

        if "A" not in image.getbands():
            errors.append("missing alpha channel")
            return errors

        alpha = image.convert("RGBA").getchannel("A")
        amin, amax = alpha.getextrema()
        if amin >= 250:
            errors.append("alpha is fully opaque; likely matte/rectangle")
        if amax <= 4:
            errors.append("alpha is fully transparent; empty asset")

        border_ok, border_ratio = has_transparent_border(image)
        if not border_ok:
            errors.append(f"border transparency too low: {border_ratio:.3f}")

    return errors


def sequence_frames(folder: Path) -> list[Path]:
    canonical = re.compile(r"^frame_\d{4}\.png$")
    return sorted(frame for frame in folder.glob("frame_*.png") if canonical.match(frame.name))


def validate_sequence(slot: str, root: Path, cfg: dict[str, Any]) -> dict[str, Any]:
    expected = root / cfg["expectedPath"]
    folder = expected.parent
    frame_count = int(cfg.get("frameCount", 0))
    expected_width = int(cfg.get("frameWidth", 0))
    expected_height = int(cfg.get("frameHeight", 0))
    frames = sequence_frames(folder)
    errors: list[str] = []

    if not folder.exists():
        errors.append(f"missing folder: {folder}")
    if frame_count <= 0:
        errors.append("manifest frameCount is 0")
    if frames and frame_count > 0 and len(frames) != frame_count:
        errors.append(f"frame count mismatch: found {len(frames)}, manifest {frame_count}")

    for index, frame in enumerate(frames[: max(frame_count, len(frames))]):
        expected_name = f"frame_{index:04d}.png"
        if frame.name != expected_name:
            errors.append(f"non-contiguous sequence at index {index}: {frame.name}, expected {expected_name}")
        errors.extend(f"{frame.name}: {err}" for err in validate_image(frame, expected_width, expected_height))

    return {
        "slot": slot,
        "type": "png_sequence",
        "path": str(folder),
        "framesFound": len(frames),
        "status": "pass" if not errors else "fail",
        "errors": errors,
    }


def validate_sprite_sheet(slot: str, root: Path, cfg: dict[str, Any]) -> dict[str, Any]:
    path = root / cfg["expectedPath"]
    frame_count = int(cfg.get("frameCount", 0))
    frame_width = int(cfg.get("frameWidth", 0))
    frame_height = int(cfg.get("frameHeight", 0))
    errors: list[str] = []
    if not path.exists():
        errors.append(f"missing file: {path}")

    if path.exists():
        with Image.open(path) as image:
            if "A" not in image.getbands():
                errors.append("missing alpha channel")
            else:
                alpha = image.convert("RGBA").getchannel("A")
                amin, amax = alpha.getextrema()
                if amin >= 250:
                    errors.append("alpha is fully opaque; likely matte/rectangle")
                if amax <= 4:
                    errors.append("alpha is fully transparent; empty asset")

            if frame_width <= 0 or frame_height <= 0:
                errors.append("manifest frame dimensions must be positive")
            else:
                columns = max(1, image.size[0] // frame_width)
                rows = max(1, image.size[1] // frame_height)
                capacity = columns * rows
                if frame_count <= 0:
                    errors.append("manifest frameCount is 0")
                elif capacity < frame_count:
                    errors.append(f"sprite sheet capacity {capacity} is smaller than frameCount {frame_count}")

    return {
        "slot": slot,
        "type": "sprite_sheet",
        "path": str(path),
        "status": "pass" if not errors else "fail",
        "errors": errors,
    }


def validate_manifest(manifest_path: Path) -> dict[str, Any]:
    root = manifest_path.parents[3]
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    results = []

    for slot, cfg in manifest.get("slots", {}).items():
        enabled = bool(cfg.get("enabled", False))
        status = str(cfg.get("status", "missing"))
        if not enabled or status != "ready":
            results.append({
                "slot": slot,
                "status": "missing" if status == "missing" else "disabled",
                "errors": [],
                "notes": cfg.get("notes", ""),
            })
            continue

        asset_type = cfg.get("assetType")
        if asset_type == "png_sequence":
            results.append(validate_sequence(slot, root, cfg))
        elif asset_type == "sprite_sheet":
            results.append(validate_sprite_sheet(slot, root, cfg))
        else:
            results.append({
                "slot": slot,
                "status": "fail",
                "errors": [f"unsupported assetType: {asset_type}"],
            })

    summary = {
        "manifest": str(manifest_path),
        "readyPassed": sum(1 for result in results if result["status"] == "pass"),
        "failed": sum(1 for result in results if result["status"] == "fail"),
        "missingOrDisabled": sum(1 for result in results if result["status"] in {"missing", "disabled"}),
        "results": results,
    }
    return summary


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--manifest", default="Resources/UI/Motion/manifest.json")
    parser.add_argument("--json", action="store_true")
    args = parser.parse_args()

    report = validate_manifest(Path(args.manifest).resolve())
    if args.json:
        print(json.dumps(report, indent=2))
    else:
        print(f"manifest: {report['manifest']}")
        print(f"readyPassed: {report['readyPassed']}")
        print(f"failed: {report['failed']}")
        print(f"missingOrDisabled: {report['missingOrDisabled']}")
        for result in report["results"]:
            print(f"- {result['slot']}: {result['status']}")
            for error in result.get("errors", []):
                print(f"  error: {error}")

    return 1 if report["failed"] else 0


if __name__ == "__main__":
    raise SystemExit(main())

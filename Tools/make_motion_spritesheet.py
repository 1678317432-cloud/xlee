#!/usr/bin/env python3
"""Create an alpha-preserving sprite sheet from a PNG sequence."""

from __future__ import annotations

import argparse
import json
import math
import re
from pathlib import Path

from PIL import Image


def sequence_frames(folder: Path) -> list[Path]:
    canonical = re.compile(r"^frame_\d{4}\.png$")
    return sorted(frame for frame in folder.glob("frame_*.png") if canonical.match(frame.name))


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("sequence_dir")
    parser.add_argument("output")
    parser.add_argument("--columns", type=int, default=8)
    parser.add_argument("--scale", type=float, default=1.0)
    parser.add_argument("--metadata-out")
    args = parser.parse_args()

    sequence_dir = Path(args.sequence_dir)
    output = Path(args.output)
    frames = sequence_frames(sequence_dir)
    if not frames:
        raise SystemExit(f"no frame_*.png files found in {sequence_dir}")

    if args.columns <= 0:
        raise SystemExit("--columns must be positive")
    if args.scale <= 0:
        raise SystemExit("--scale must be positive")

    images = [Image.open(frame).convert("RGBA") for frame in frames]
    frame_size = images[0].size
    for frame, image in zip(frames, images):
        if image.size != frame_size:
            raise SystemExit(f"frame size mismatch: {frame} is {image.size}, expected {frame_size}")
        if "A" not in image.getbands():
            raise SystemExit(f"missing alpha: {frame}")

    if args.scale != 1.0:
        scaled_size = (max(1, round(frame_size[0] * args.scale)),
                       max(1, round(frame_size[1] * args.scale)))
        images = [image.resize(scaled_size, Image.Resampling.LANCZOS) for image in images]
        frame_size = scaled_size

    columns = min(args.columns, len(images))
    rows = math.ceil(len(images) / columns)
    sheet = Image.new("RGBA", (frame_size[0] * columns, frame_size[1] * rows), (0, 0, 0, 0))

    for index, image in enumerate(images):
        x = (index % columns) * frame_size[0]
        y = (index // columns) * frame_size[1]
        sheet.paste(image, (x, y), image)

    output.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(output)

    metadata = {
        "spriteSheet": str(output),
        "frameWidth": frame_size[0],
        "frameHeight": frame_size[1],
        "frameCount": len(images),
        "columns": columns,
        "rows": rows,
        "alphaPremultiplied": False,
    }

    if args.metadata_out:
        Path(args.metadata_out).write_text(json.dumps(metadata, indent=2), encoding="utf-8")
    else:
        print(json.dumps(metadata, indent=2))

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

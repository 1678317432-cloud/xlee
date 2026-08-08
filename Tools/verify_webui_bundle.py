#!/usr/bin/env python3
"""Fail-closed provenance and embedding checks for the production WebUI."""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path


BUILD_ID_INPUTS = (
    "index.html",
    "package.json",
    "pnpm-lock.yaml",
    "tsconfig.json",
    "vite.config.ts",
)


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    return sha256_bytes(path.read_bytes())


def current_commit(source_root: Path) -> str:
    try:
        result = subprocess.run(
            ["/usr/bin/git", "rev-parse", "HEAD"],
            cwd=source_root,
            check=True,
            capture_output=True,
            text=True,
        )
        return result.stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return "unreported"


def webui_build_id(webui_root: Path) -> str:
    inputs = [path for path in (webui_root / "src").rglob("*") if path.is_file()]
    inputs.extend(
        path for path in (webui_root / name for name in BUILD_ID_INPUTS)
        if path.exists()
    )
    digest = hashlib.sha256()
    for path in sorted(inputs):
        digest.update(path.relative_to(webui_root).as_posix().encode())
        digest.update(b"\0")
        digest.update(path.read_bytes())
        digest.update(b"\0")
    return f"webui-{digest.hexdigest()[:16]}"


def expected_archive_files(source_root: Path, dist: Path) -> dict[str, bytes]:
    files = {
        path.relative_to(dist).as_posix(): path.read_bytes()
        for path in dist.rglob("*")
        if path.is_file()
    }
    files["licenses/THIRD_PARTY_LICENSES.md"] = (
        source_root / "WebUI" / "THIRD_PARTY_LICENSES.md"
    ).read_bytes()
    files["licenses/COMPONENTS_USED.md"] = (
        source_root / "WebUI" / "COMPONENTS_USED.md"
    ).read_bytes()
    return files


def normalized_zip_name(name: str) -> str:
    while name.startswith("./"):
        name = name[2:]
    return name.rstrip("/")


def archive_files(archive: Path) -> dict[str, bytes]:
    files: dict[str, bytes] = {}
    with zipfile.ZipFile(archive) as bundle:
        for member in bundle.infolist():
            if member.is_dir():
                continue
            name = normalized_zip_name(member.filename)
            if not name or name in files:
                raise RuntimeError(f"duplicate or empty WebUI archive member: {name!r}")
            files[name] = bundle.read(member)
    return files


def referenced_asset(index_html: str, suffix: str) -> str:
    matches = re.findall(r"(?:src|href)=[\"']/?([^\"']+\.%s)[\"']" % suffix, index_html)
    if len(matches) != 1:
        raise RuntimeError(
            f"expected exactly one main {suffix.upper()} asset in index.html, found {len(matches)}"
        )
    return matches[0]


def binary_architectures(binary: Path) -> list[str]:
    """Return Mach-O architectures, or an empty list for a non-fat binary."""
    try:
        result = subprocess.run(
            ["/usr/bin/lipo", "-archs", str(binary)],
            check=True,
            capture_output=True,
            text=True,
        )
    except (OSError, subprocess.CalledProcessError):
        return []
    return result.stdout.split()


def verified_archive_occurrences(binary: Path, archive_data: bytes) -> dict[str, int]:
    """Count the archive once per Mach-O slice, never across a fat container."""
    architectures = binary_architectures(binary)
    if len(architectures) <= 1:
        return {architectures[0] if architectures else "native": binary.read_bytes().count(archive_data)}

    occurrences: dict[str, int] = {}
    with tempfile.TemporaryDirectory(prefix="supervox-webui-") as temporary_directory:
        temporary_root = Path(temporary_directory)
        for architecture in architectures:
            slice_path = temporary_root / architecture
            subprocess.run(
                ["/usr/bin/lipo", str(binary), "-extract", architecture, "-output", str(slice_path)],
                check=True,
                capture_output=True,
            )
            occurrences[architecture] = slice_path.read_bytes().count(archive_data)
    return occurrences


def verify(args: argparse.Namespace) -> None:
    source_root = args.source_root.resolve()
    webui_root = source_root / "WebUI"
    dist = args.dist.resolve()
    archive = args.archive.resolve()
    provenance_path = dist / "runtime-provenance.json"
    if not provenance_path.is_file():
        raise RuntimeError("runtime-provenance.json is missing from WebUI/dist")

    provenance = json.loads(provenance_path.read_text(encoding="utf-8"))
    commit = current_commit(source_root)
    build_id = webui_build_id(webui_root)
    if provenance.get("sourceCommit") != commit:
        raise RuntimeError(
            "WebUI sourceCommit is stale: "
            f"dist={provenance.get('sourceCommit')} current={commit}; run pnpm --dir WebUI build"
        )
    if provenance.get("webUiBuildId") != build_id:
        raise RuntimeError(
            "WebUI source content is newer than dist: "
            f"dist={provenance.get('webUiBuildId')} current={build_id}; run pnpm --dir WebUI build"
        )
    if provenance.get("buildType") != "production":
        raise RuntimeError(
            f"WebUI buildType must be production, got {provenance.get('buildType')!r}"
        )

    expected = expected_archive_files(source_root, dist)
    embedded = archive_files(archive)
    if expected.keys() != embedded.keys():
        missing = sorted(expected.keys() - embedded.keys())
        extra = sorted(embedded.keys() - expected.keys())
        raise RuntimeError(f"WebUI archive member mismatch: missing={missing} extra={extra}")
    changed = [name for name in expected if expected[name] != embedded[name]]
    if changed:
        raise RuntimeError(f"WebUI archive content mismatch: {changed}")

    archive_data = archive.read_bytes()
    archive_sha = sha256_bytes(archive_data)
    if args.archive_sha256 and archive_sha != args.archive_sha256:
        raise RuntimeError(
            f"WebUI archive SHA mismatch: actual={archive_sha} configured={args.archive_sha256}"
        )

    index_html = (dist / "index.html").read_text(encoding="utf-8")
    main_js = referenced_asset(index_html, "js")
    main_css = referenced_asset(index_html, "css")
    print(f"webui_source_commit={commit}")
    print(f"webui_build_id={build_id}")
    print(f"webui_archive_sha256={archive_sha}")
    print(f"webui_main_js={main_js}")
    print(f"webui_main_js_sha256={sha256_file(dist / main_js)}")
    print(f"webui_main_css={main_css}")
    print(f"webui_main_css_sha256={sha256_file(dist / main_css)}")

    for binary_argument in args.binary:
        label, separator, filename = binary_argument.partition("=")
        if not separator or not label or not filename:
            raise RuntimeError(f"invalid --binary value: {binary_argument!r}")
        binary = Path(filename).resolve()
        binary_data = binary.read_bytes()
        occurrences_by_architecture = verified_archive_occurrences(binary, archive_data)
        if any(occurrences != 1 for occurrences in occurrences_by_architecture.values()):
            raise RuntimeError(
                f"{label} must embed exactly one verified WebUI archive per architecture, "
                f"found {occurrences_by_architecture}: {binary}"
            )
        print(f"{label}_path={binary}")
        print(f"{label}_sha256={sha256_bytes(binary_data)}")
        print(f"{label}_webui_archive_occurrences={occurrences_by_architecture}")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--dist", type=Path, required=True)
    parser.add_argument("--archive", type=Path, required=True)
    parser.add_argument("--archive-sha256", default="")
    parser.add_argument("--binary", action="append", default=[])
    return parser.parse_args()


def main() -> int:
    try:
        verify(parse_args())
    except Exception as error:
        print(f"SuperVox WebUI verification failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

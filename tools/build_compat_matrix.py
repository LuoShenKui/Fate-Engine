#!/usr/bin/env python3
"""基于 lockfile + manifest 生成 machine-readable 兼容矩阵。"""

from __future__ import annotations

import argparse
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_PACKAGES_DIR = ROOT / "systems" / "brick" / "packages"
DEFAULT_LOCKFILE = DEFAULT_PACKAGES_DIR / "brick.lock.json"
DEFAULT_OUT = ROOT / "docs" / "releases" / "compat_matrix.json"


def load_json(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as f:
        return json.load(f)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--lockfile", type=Path, default=DEFAULT_LOCKFILE)
    parser.add_argument("--packages-dir", type=Path, default=DEFAULT_PACKAGES_DIR)
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT)
    args = parser.parse_args()

    lockfile = load_json(args.lockfile)
    manifests_by_id: dict[str, tuple[Path, dict]] = {}
    for manifest_path in sorted(args.packages_dir.resolve().glob("*/manifest.json")):
        manifest = load_json(manifest_path)
        package_id = manifest["id"]
        if package_id in manifests_by_id:
            parser.error(f"duplicate Brick package ID {package_id}: {manifests_by_id[package_id][0]} and {manifest_path}")
        manifests_by_id[package_id] = (manifest_path, manifest)

    matrix_entries: list[dict] = []
    for package in lockfile.get("packages", []):
        package_id = package["package"]
        package_version = package["version"]
        if package_id not in manifests_by_id:
            parser.error(f"manifest not found for Brick package {package_id} under {args.packages_dir}")
        manifest_path, manifest = manifests_by_id[package_id]

        matrix_entries.append(
            {
                "package": package_id,
                "package_version": package_version,
                "engine": manifest.get("engine_compat"),
                "contract": manifest.get("contract_version"),
                "manifest": str(manifest_path.relative_to(ROOT)),
            }
        )

    payload = {
        "version": 1,
        "generated_by": "tools/build_compat_matrix.py",
        "entries": sorted(matrix_entries, key=lambda x: x["package"]),
    }

    out_path = args.out if args.out.is_absolute() else ROOT / args.out
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(payload, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(out_path.relative_to(ROOT) if out_path.is_relative_to(ROOT) else out_path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Find Horizon J6 OpenExplorer model convert samples by task or name."""

from __future__ import annotations

import argparse
import json
import os
import sys
from pathlib import Path
from typing import Any


def discover_sample_root(start: Path | None = None) -> Path | None:
    """Find a horizon_model_convert_sample root without relying on host-specific paths."""
    env_root = os.environ.get("OE_SAMPLE_ROOT")
    if env_root:
        root = Path(env_root).expanduser()
        return root if root.exists() else root

    current = (start or Path.cwd()).resolve()
    candidates: list[Path] = []
    for parent in (current, *current.parents):
        if parent.name == "horizon_model_convert_sample":
            candidates.append(parent)
        candidates.extend(
            [
                parent / "horizon_model_convert_sample",
                parent / "samples" / "ai_toolchain" / "horizon_model_convert_sample",
            ]
        )

    for candidate in candidates:
        if candidate.exists():
            return candidate
    return None

TASK_DIRS = {
    "classification": "03_classification",
    "detection": "04_detection",
    "segmentation": "07_segmentation",
}

INTERESTING_NAMES = [
    "00_init.sh",
    "01_check.sh",
    "02_preprocess.sh",
    "03_build.sh",
    "04_inference.sh",
    "05_evaluate.sh",
    "preprocess.py",
    "postprocess.py",
]


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--root",
        type=Path,
        default=None,
        help="Sample root directory. Defaults to OE_SAMPLE_ROOT or auto-discovery from cwd.",
    )
    parser.add_argument("--task", choices=sorted(TASK_DIRS), help="Filter by task family.")
    parser.add_argument("--name", default="", help="Case-insensitive substring filter for sample directory names.")
    parser.add_argument("--json", action="store_true", help="Emit JSON instead of text.")
    parser.add_argument("--include-generated", action="store_true", help="Include generated model_output/debug dirs.")
    return parser.parse_args()


def is_sample_dir(path: Path) -> bool:
    return path.is_dir() and any((path / name).exists() for name in ("03_build.sh", "preprocess.py", "01_check.sh"))


def interesting_files(path: Path) -> list[str]:
    files = []
    for name in INTERESTING_NAMES:
        if (path / name).exists():
            files.append(name)
    files.extend(sorted(p.name for p in path.glob("*config*.yaml")))
    files.extend(sorted(p.name for p in path.glob("quant_config*.json")))
    files.extend(sorted(p.name for p in path.glob("*node_info*.csv")))
    return sorted(dict.fromkeys(files))


def generated_dirs(path: Path) -> list[str]:
    prefixes = ("model_output", "debug", "quant_loop", "sweep", "map_eval", "segment")
    return sorted(p.name for p in path.iterdir() if p.is_dir() and p.name.startswith(prefixes))


def collect(root: Path, task: str | None, name: str, include_generated: bool) -> list[dict[str, Any]]:
    if task:
        task_roots = [(task, root / TASK_DIRS[task])]
    else:
        task_roots = [(key, root / value) for key, value in TASK_DIRS.items()]

    needle = name.lower()
    rows = []
    for task_name, task_root in task_roots:
        if not task_root.exists():
            continue
        for sample in sorted(task_root.iterdir()):
            if not is_sample_dir(sample):
                continue
            if needle and needle not in sample.name.lower():
                continue
            row: dict[str, Any] = {
                "task": task_name,
                "name": sample.name,
                "path": str(sample),
                "files": interesting_files(sample),
            }
            if include_generated:
                row["generated_dirs"] = generated_dirs(sample)
            rows.append(row)
    return rows


def print_text(rows: list[dict[str, Any]]) -> None:
    for row in rows:
        print(f"[{row['task']}] {row['name']}")
        print(f"  path: {row['path']}")
        if row["files"]:
            print(f"  files: {', '.join(row['files'])}")
        if row.get("generated_dirs"):
            print(f"  generated_dirs: {', '.join(row['generated_dirs'])}")


def main() -> int:
    args = parse_args()
    root = args.root.expanduser() if args.root else discover_sample_root()
    if root is None:
        print(
            "Could not find horizon_model_convert_sample. Set OE_SAMPLE_ROOT or pass --root.",
            file=sys.stderr,
        )
        return 2
    if not root.exists():
        print(f"Sample root does not exist: {root}", file=sys.stderr)
        return 2

    rows = collect(root, args.task, args.name, args.include_generated)
    if args.json:
        print(json.dumps(rows, indent=2, ensure_ascii=False, sort_keys=True))
    else:
        print_text(rows)
        print(f"total: {len(rows)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

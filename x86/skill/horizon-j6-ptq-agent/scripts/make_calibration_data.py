#!/usr/bin/env python3
"""Generate calibration npy files by applying a user preprocess function."""

from __future__ import annotations

import argparse
import importlib.util
import json
import random
import re
import sys
from pathlib import Path
from typing import Any

import numpy as np


DEFAULT_EXTENSIONS = ".jpg,.jpeg,.png,.bmp,.webp,.npy"


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Sample input files, run a preprocess function, and save npy calibration data."
    )
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--input-dir", type=Path, help="Directory containing source images or tensors.")
    source.add_argument("--input-list", type=Path, help="Text file with one source path per line.")
    parser.add_argument("--output-dir", type=Path, required=True, help="Directory for generated npy files.")
    parser.add_argument("--preprocess", type=Path, required=True, help="Python file containing the preprocess function.")
    parser.add_argument("--function", default="preprocess", help="Function name to call. Default: preprocess")
    parser.add_argument("--count", type=int, default=0, help="Number of files to sample. 0 means all files.")
    parser.add_argument(
        "--sample",
        choices=("head", "stride", "random"),
        default="stride",
        help="Sampling method. Default: stride",
    )
    parser.add_argument("--seed", type=int, default=2026, help="Random seed for --sample random.")
    parser.add_argument("--extensions", default=DEFAULT_EXTENSIONS, help="Comma-separated file extensions.")
    parser.add_argument(
        "--kwargs-json",
        default="{}",
        help="JSON object passed as keyword arguments to the preprocess function.",
    )
    parser.add_argument(
        "--allow-multi",
        action="store_true",
        help="Allow preprocess to return list/tuple/dict and save each item into a subdirectory.",
    )
    parser.add_argument("--dry-run", action="store_true", help="Print selected files without writing npy data.")
    return parser.parse_args()


def load_function(script: Path, name: str):
    script = script.resolve()
    if not script.exists():
        raise FileNotFoundError(f"preprocess script not found: {script}")
    spec = importlib.util.spec_from_file_location("user_preprocess", script)
    if spec is None or spec.loader is None:
        raise ImportError(f"cannot import preprocess script: {script}")
    module = importlib.util.module_from_spec(spec)
    sys.path.insert(0, str(script.parent))
    try:
        spec.loader.exec_module(module)
    finally:
        try:
            sys.path.remove(str(script.parent))
        except ValueError:
            pass
    func = getattr(module, name, None)
    if not callable(func):
        raise AttributeError(f"{script} has no callable function {name!r}")
    return func


def collect_files(args: argparse.Namespace) -> list[Path]:
    if args.input_list:
        base = args.input_list.resolve().parent
        files = []
        for raw in args.input_list.read_text(encoding="utf-8").splitlines():
            item = raw.strip()
            if not item or item.startswith("#"):
                continue
            path = Path(item)
            files.append(path if path.is_absolute() else base / path)
        return files

    extensions = {
        ext.strip().lower() if ext.strip().startswith(".") else f".{ext.strip().lower()}"
        for ext in args.extensions.split(",")
        if ext.strip()
    }
    return sorted(p for p in args.input_dir.rglob("*") if p.is_file() and p.suffix.lower() in extensions)


def select_files(files: list[Path], count: int, method: str, seed: int) -> list[Path]:
    if count <= 0 or count >= len(files):
        return list(files)
    if method == "head":
        return files[:count]
    if method == "random":
        rng = random.Random(seed)
        return sorted(rng.sample(files, count))

    if count == 1:
        return [files[0]]
    step = (len(files) - 1) / float(count - 1)
    indexes = sorted({round(i * step) for i in range(count)})
    selected = [files[i] for i in indexes]
    return selected[:count]


def safe_name(path: Path, index: int) -> str:
    stem = re.sub(r"[^A-Za-z0-9_.-]+", "_", path.stem).strip("._")
    if not stem:
        stem = f"sample_{index:06d}"
    return f"{index:06d}_{stem}"


def as_arrays(value: Any, allow_multi: bool) -> list[tuple[str, np.ndarray]]:
    if isinstance(value, np.ndarray):
        return [("", value)]
    if not allow_multi:
        raise TypeError(
            "preprocess must return np.ndarray; pass --allow-multi for list, tuple, or dict outputs"
        )
    if isinstance(value, dict):
        return [(str(k), np.asarray(v)) for k, v in value.items()]
    if isinstance(value, (list, tuple)):
        return [(str(i), np.asarray(v)) for i, v in enumerate(value)]
    raise TypeError(f"unsupported preprocess return type: {type(value).__name__}")


def write_array(output_dir: Path, base_name: str, suffix: str, array: np.ndarray) -> Path:
    if suffix:
        suffix = re.sub(r"[^A-Za-z0-9_.-]+", "_", suffix)
        target_dir = output_dir / suffix
        target_dir.mkdir(parents=True, exist_ok=True)
    else:
        target_dir = output_dir
    out_path = target_dir / f"{base_name}.npy"
    np.save(out_path, array)
    return out_path


def stats(array: np.ndarray) -> dict[str, Any]:
    finite = array[np.isfinite(array)]
    if finite.size == 0:
        min_value = max_value = mean_value = None
    else:
        min_value = float(finite.min())
        max_value = float(finite.max())
        mean_value = float(finite.mean())
    return {
        "shape": list(array.shape),
        "dtype": str(array.dtype),
        "min": min_value,
        "max": max_value,
        "mean": mean_value,
    }


def main() -> int:
    args = parse_args()
    files = collect_files(args)
    if not files:
        print("no input files found", file=sys.stderr)
        return 2
    selected = select_files(files, args.count, args.sample, args.seed)

    print(f"found={len(files)} selected={len(selected)} sample={args.sample} seed={args.seed}")
    if args.dry_run:
        for path in selected:
            print(path)
        return 0

    kwargs = json.loads(args.kwargs_json)
    if not isinstance(kwargs, dict):
        raise ValueError("--kwargs-json must decode to a JSON object")

    preprocess = load_function(args.preprocess, args.function)
    args.output_dir.mkdir(parents=True, exist_ok=True)

    manifest: dict[str, Any] = {
        "preprocess": str(args.preprocess.resolve()),
        "function": args.function,
        "sample": args.sample,
        "seed": args.seed,
        "count": len(selected),
        "items": [],
    }

    for index, path in enumerate(selected):
        value = preprocess(str(path), **kwargs)
        arrays = as_arrays(value, args.allow_multi)
        base_name = safe_name(path, index)
        outputs = []
        for suffix, array in arrays:
            out_path = write_array(args.output_dir, base_name, suffix, array)
            outputs.append({"path": str(out_path), **stats(array)})
        manifest["items"].append({"source": str(path), "outputs": outputs})
        if (index + 1) % 50 == 0 or index + 1 == len(selected):
            print(f"processed {index + 1}/{len(selected)}")

    manifest_path = args.output_dir / "manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2, sort_keys=True), encoding="utf-8")
    print(f"wrote manifest: {manifest_path}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

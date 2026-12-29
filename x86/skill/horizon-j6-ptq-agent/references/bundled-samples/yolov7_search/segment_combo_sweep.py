#!/usr/bin/env python3
"""Run INT16 combination experiments across ordered YOLOv7 segments."""

from __future__ import annotations

import argparse
import json
import shutil
import sys
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path

from segment05_custom_sweep import (
    PREFIX,
    ROOT,
    parse_eval,
    parse_json_perf,
    reference_row,
    run_group,
    write_summary,
)


SEGMENT_SWEEP = ROOT / "segment_sweep_kl_5parts"
CUSTOM_SWEEP = ROOT / "segment05_custom_sweep_kl"


def load_nodes(path: Path) -> list[str]:
    return list(json.loads(path.read_text(encoding="utf-8"))["node_config"])


def load_segment(index: int) -> list[str]:
    return load_nodes(SEGMENT_SWEEP / f"segment_{index:02d}_int16" / "quant_config.json")


def load_model73_77() -> list[str]:
    return load_nodes(CUSTOM_SWEEP / "model73_77_int16" / "quant_config.json")


def ordered_union(*groups: list[str]) -> list[str]:
    seen = set()
    nodes: list[str] = []
    for group in groups:
        for node in group:
            if node not in seen:
                seen.add(node)
                nodes.append(node)
    return nodes


def existing_row(name: str, run_dir: Path) -> dict[str, str]:
    nodes = load_nodes(run_dir / "quant_config.json")
    row = {
        "run": name,
        "node_count": str(len(nodes)),
        "first_node": nodes[0],
        "last_node": nodes[-1],
        "calibration_type": "kl",
    }
    row.update(parse_json_perf(run_dir / "model_output" / f"{PREFIX}.json"))
    row.update(parse_eval(run_dir / "eval.log"))
    return row


def build_groups() -> dict[str, list[str]]:
    model73_77 = load_model73_77()
    segment05 = load_segment(5)
    groups: dict[str, list[str]] = {}
    for idx in range(1, 5):
        segment = load_segment(idx)
        groups[f"model73_77_plus_segment{idx:02d}_int16"] = ordered_union(segment, model73_77)
    for idx in range(1, 5):
        segment = load_segment(idx)
        groups[f"segment05_plus_segment{idx:02d}_int16"] = ordered_union(segment, segment05)
    return groups


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--workers", type=int, default=8)
    parser.add_argument("--max-images", type=int, default=0)
    parser.add_argument("--calibration-type", default="kl")
    parser.add_argument("--force", action="store_true")
    args = parser.parse_args()

    sweep_dir = ROOT / "segment_combo_sweep_kl"
    if args.force and sweep_dir.exists():
        shutil.rmtree(sweep_dir)
    sweep_dir.mkdir(parents=True, exist_ok=True)

    groups = build_groups()
    (sweep_dir / "groups.json").write_text(json.dumps(groups, indent=2) + "\n", encoding="utf-8")

    rows: list[dict[str, str]] = []
    with ThreadPoolExecutor(max_workers=args.workers) as executor:
        futures = {
            executor.submit(run_group, sweep_dir, name, nodes, args.calibration_type, args.max_images, args.force): name
            for name, nodes in groups.items()
        }
        for future in as_completed(futures):
            name = futures[future]
            try:
                row = future.result()
                print(f"[done] {name}: mAP50:95={row.get('map5095', '-')}")
                rows.append(row)
            except Exception as exc:
                print(f"[error] {name}: {exc}", file=sys.stderr)
                rows.append({"run": name, "map5095": f"FAILED: {exc}"})

    rows.extend(
        [
            existing_row("model73_77_reference", CUSTOM_SWEEP / "model73_77_int16"),
            reference_row(),
        ]
    )
    order = {name: idx for idx, name in enumerate(list(groups) + ["model73_77_reference", "segment05_int16_reference"])}
    rows.sort(key=lambda row: order.get(row["run"], 999))
    write_summary(sweep_dir, rows)


if __name__ == "__main__":
    main()

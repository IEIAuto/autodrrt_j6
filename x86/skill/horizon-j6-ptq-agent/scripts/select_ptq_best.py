#!/usr/bin/env python3
"""Select the best row from a PTQ sweep CSV/TSV summary."""

from __future__ import annotations

import argparse
import csv
import json
from pathlib import Path
from typing import Any


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("summary", type=Path, help="CSV/TSV summary file.")
    parser.add_argument("--metric", required=True, help="Metric column to optimize.")
    parser.add_argument("--higher-is-better", action="store_true", default=True)
    parser.add_argument("--lower-is-better", dest="higher_is_better", action="store_false")
    parser.add_argument("--status-column", default="status", help="Status column name. Default: status")
    parser.add_argument("--ok-status", default="ok", help="Status value to keep. Default: ok")
    parser.add_argument("--top", type=int, default=5, help="Number of ranked rows to print.")
    parser.add_argument("--json", action="store_true", help="Emit JSON.")
    return parser.parse_args()


def sniff_dialect(path: Path) -> csv.Dialect:
    sample = path.read_text(encoding="utf-8", errors="replace")[:4096]
    try:
        return csv.Sniffer().sniff(sample, delimiters=",\t")
    except csv.Error:
        return csv.excel_tab if "\t" in sample else csv.excel


def as_float(value: Any) -> float | None:
    if value is None:
        return None
    text = str(value).strip()
    if not text or text == "-":
        return None
    try:
        return float(text)
    except ValueError:
        return None


def load_rows(path: Path) -> list[dict[str, str]]:
    dialect = sniff_dialect(path)
    with path.open("r", encoding="utf-8", errors="replace", newline="") as f:
        return list(csv.DictReader(f, dialect=dialect))


def main() -> int:
    args = parse_args()
    rows = load_rows(args.summary)
    if not rows:
        raise SystemExit(f"no rows in {args.summary}")
    if args.metric not in rows[0]:
        raise SystemExit(f"metric column not found: {args.metric}")

    ranked = []
    for row in rows:
        if args.status_column in row and row.get(args.status_column) != args.ok_status:
            continue
        metric = as_float(row.get(args.metric))
        if metric is None:
            continue
        ranked.append((metric, row))

    if not ranked:
        raise SystemExit("no valid metric rows found")

    ranked.sort(key=lambda item: item[0], reverse=args.higher_is_better)
    result = {
        "metric": args.metric,
        "higher_is_better": args.higher_is_better,
        "best": ranked[0][1],
        "top": [row for _, row in ranked[: args.top]],
    }

    if args.json:
        print(json.dumps(result, indent=2, ensure_ascii=False))
    else:
        print(f"metric={args.metric} higher_is_better={args.higher_is_better}")
        for index, (metric, row) in enumerate(ranked[: args.top], start=1):
            name = row.get("run") or row.get("run_name") or row.get("sample_num") or row.get("name") or "-"
            print(f"{index}\t{metric:.8g}\t{name}\t{row}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

#!/usr/bin/env python3
"""Build the compact runtime dictionary from pinned rime-ice YAML files."""

from __future__ import annotations

import argparse
import heapq
from pathlib import Path


def read_entries(path: Path):
    with path.open("r", encoding="utf-8") as source:
        for raw_line in source:
            line = raw_line.rstrip("\r\n")
            if not line or line.startswith("#"):
                continue
            columns = line.split("\t")
            if len(columns) < 3:
                continue
            text, spaced_reading, raw_weight = columns[:3]
            reading = "".join(character for character in spaced_reading.lower()
                              if "a" <= character <= "z")
            if not reading or not text:
                continue
            try:
                weight = int(raw_weight)
            except ValueError:
                continue
            yield reading, text, weight


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--base", type=Path, required=True)
    parser.add_argument("--characters", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--base-limit", type=int, default=100_000)
    parser.add_argument("--commit", required=True)
    args = parser.parse_args()

    highest_frequency = heapq.nlargest(
        args.base_limit, read_entries(args.base), key=lambda entry: entry[2]
    )
    entries: dict[tuple[str, str], int] = {}
    for reading, text, weight in (*highest_frequency, *read_entries(args.characters)):
        key = (reading, text)
        entries[key] = max(entries.get(key, 0), weight)

    ordered = sorted(
        ((reading, text, weight) for (reading, text), weight in entries.items()),
        key=lambda entry: (entry[0], -entry[2], entry[1]),
    )
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", encoding="utf-8", newline="\n") as destination:
        destination.write("# Compact dictionary derived from iDvel/rime-ice\n")
        destination.write(f"# Upstream commit: {args.commit}\n")
        destination.write("# License: GPL-3.0-only; see third_party/rime-ice/LICENSE\n")
        destination.write("# reading\\ttext\\tfrequency\n")
        for reading, text, weight in ordered:
            destination.write(f"{reading}\t{text}\t{weight}\n")
    print(f"wrote {len(ordered)} entries to {args.output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

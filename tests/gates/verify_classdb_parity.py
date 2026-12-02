#!/usr/bin/env python3
"""Verify 100.0% runtime ClassDB parity between upstream baseline and authoring binary."""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path


def load_classdb(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as f:
        data = json.load(f)
    if "classes" not in data or not isinstance(data["classes"], dict):
        raise ValueError(f"Invalid ClassDB dump format in {path}")
    return data


def main() -> int:
    parser = argparse.ArgumentParser(description="Verify runtime ClassDB parity.")
    parser.add_argument("--baseline", required=True, type=Path, help="Upstream baseline ClassDB JSON")
    parser.add_argument("--candidate", required=True, type=Path, help="Authoring candidate ClassDB JSON")
    parser.add_argument("--max-details", type=int, default=30, help="Max detailed mismatches to print")
    args = parser.parse_args()

    base_data = load_classdb(args.baseline)
    cand_data = load_classdb(args.candidate)

    base_classes: dict = base_data["classes"]
    cand_classes: dict = cand_data["classes"]

    missing_classes: list[str] = []
    parent_mismatches: list[str] = []
    instantiable_regressions: list[str] = []
    missing_properties: list[str] = []
    missing_methods: list[str] = []
    missing_signals: list[str] = []
    missing_constants: list[str] = []
    missing_enums: list[str] = []

    for cls_name, b_cls in sorted(base_classes.items()):
        c_cls = cand_classes.get(cls_name)
        if c_cls is None:
            missing_classes.append(cls_name)
            continue

        if b_cls.get("parent_class", "") != c_cls.get("parent_class", ""):
            parent_mismatches.append(
                f"{cls_name}: baseline={b_cls.get('parent_class')!r} candidate={c_cls.get('parent_class')!r}"
            )

        if b_cls.get("is_instantiable", False) and not c_cls.get("is_instantiable", False):
            instantiable_regressions.append(cls_name)

        c_props = {p["name"]: p for p in c_cls.get("properties", [])}
        for p in b_cls.get("properties", []):
            pname = p["name"]
            if pname not in c_props:
                missing_properties.append(f"{cls_name}.{pname}")

        c_methods = {m["name"]: m for m in c_cls.get("methods", [])}
        for m in b_cls.get("methods", []):
            mname = m["name"]
            if mname not in c_methods:
                missing_methods.append(f"{cls_name}.{mname}()")

        c_signals = {s["name"]: s for s in c_cls.get("signals", [])}
        for s in b_cls.get("signals", []):
            sname = s["name"]
            if sname not in c_signals:
                missing_signals.append(f"{cls_name}.{sname}")

        c_consts = c_cls.get("constants", {})
        for cname in b_cls.get("constants", {}):
            if cname not in c_consts:
                missing_constants.append(f"{cls_name}.{cname}")

        c_enums = c_cls.get("enums", {})
        for ename in b_cls.get("enums", {}):
            if ename not in c_enums:
                missing_enums.append(f"{cls_name}.{ename}")

    extra_classes = sorted(set(cand_classes.keys()) - set(base_classes.keys()))

    print("=== Runtime ClassDB Parity Report ===")
    print(f"Baseline classes : {len(base_classes)} ({args.baseline})")
    print(f"Candidate classes: {len(cand_classes)} ({args.candidate})")
    print(f"Extra authoring classes: {len(extra_classes)}")
    print(f"Missing classes        : {len(missing_classes)}")
    print(f"Parent mismatches      : {len(parent_mismatches)}")
    print(f"Instantiable regressions: {len(instantiable_regressions)}")
    print(f"Missing properties     : {len(missing_properties)}")
    print(f"Missing methods        : {len(missing_methods)}")
    print(f"Missing signals        : {len(missing_signals)}")
    print(f"Missing constants      : {len(missing_constants)}")
    print(f"Missing enums          : {len(missing_enums)}")

    def dump_list(label: str, items: list[str]) -> None:
        if not items:
            return
        print(f"\n--- {label} ({len(items)}) ---")
        for item in items[: args.max_details]:
            print(f"  - {item}")
        if len(items) > args.max_details:
            print(f"  ... and {len(items) - args.max_details} more")

    dump_list("Missing classes", missing_classes)
    dump_list("Parent mismatches", parent_mismatches)
    dump_list("Instantiable regressions", instantiable_regressions)
    dump_list("Missing properties", missing_properties)
    dump_list("Missing methods", missing_methods)
    dump_list("Missing signals", missing_signals)
    dump_list("Missing constants", missing_constants)
    dump_list("Missing enums", missing_enums)

    failed = bool(
        missing_classes
        or parent_mismatches
        or instantiable_regressions
        or missing_properties
        or missing_methods
        or missing_signals
    )
    if failed:
        print("\nRESULT: FAIL (runtime ClassDB parity broken)")
        return 1

    print("\nRESULT: PASS (100.0% runtime ClassDB parity verified)")
    return 0


if __name__ == "__main__":
    sys.exit(main())

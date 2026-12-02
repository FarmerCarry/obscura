#!/usr/bin/env python3
"""
tests/gates/run_all_gates.py

Unified Acceptance Gate 1, Gate 2, and Gate 3 verification harness for godot-agent.
  - Gate 1: Zero-GUI symbol audit (llvm-nm), <1s warm daemon boot (vulkan + dummy,
            0 stray stdout bytes, 0 ObjectDB leaks), 100% Runtime ClassDB Parity.
  - Gate 2: Full Authoring Parity Suite (12/12 PASS, 149/149 parity_matrix.json items).
  - Gate 3: End-to-End Visual & Export Test (2D+3D+UI scene strictly via daemon calls,
            raw .glb/.png/.wav import, VHACD + NavMesh3D bake, 120-tick GPU capture,
            standalone Windows .exe export + headless smoke test).

Zero third-party Python dependencies (pure stdlib).
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import threading
import time
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
DEFAULT_BIN = REPO_ROOT / "bin" / "godot-agent.exe"
DEFAULT_QA_DIR = REPO_ROOT / "qa" / "gate3"
DEFAULT_LLVM_NM = Path(r"C:\Users\nomad\AppData\Local\Godot\toolchains\llvm-mingw\bin\llvm-nm.exe")

FORBIDDEN_GUI_SYMBOLS = (
    "EditorNode::",
    "InspectorDock::",
    "FileSystemDock::",
    "CanvasItemEditor::",
    "Node3DEditor::",
    "EditorThemeManager::",
)


def find_llvm_nm() -> Path:
    if DEFAULT_LLVM_NM.is_file():
        return DEFAULT_LLVM_NM
    found = shutil.which("llvm-nm")
    if found:
        return Path(found)
    raise FileNotFoundError(f"llvm-nm not found at {DEFAULT_LLVM_NM} or PATH")


# ---------------------------------------------------------------------------
# Gate 1: Zero-GUI Symbols, <1s Warm Boot, 100% Runtime ClassDB Parity
# ---------------------------------------------------------------------------


def run_gate1_zero_gui_symbols(binary: Path) -> Dict[str, Any]:
    llvm_nm = find_llvm_nm()
    archives = sorted(REPO_ROOT.rglob("*.windows.authoring.*.a"))
    assert len(archives) > 0, "No *.windows.authoring.*.a archives found!"

    # Batch archives to stay well within Windows command-line limits
    all_lines: List[str] = []
    batch_size = 20
    for i in range(0, len(archives), batch_size):
        batch = archives[i : i + batch_size]
        p = subprocess.run(
            [str(llvm_nm), "-C", "--defined-only", *[str(a) for a in batch]],
            capture_output=True,
            text=True,
            errors="replace",
            timeout=60,
        )
        all_lines.extend(p.stdout.splitlines())

    exe_p = subprocess.run(
        [str(llvm_nm), "-C", "--defined-only", str(binary)],
        capture_output=True,
        text=True,
        errors="replace",
        timeout=30,
    )
    exe_lines = exe_p.stdout.splitlines()

    archive_hits: Dict[str, int] = {}
    exe_hits: Dict[str, int] = {}
    for sym in FORBIDDEN_GUI_SYMBOLS:
        archive_hits[sym] = sum(1 for ln in all_lines if sym in ln)
        exe_hits[sym] = sum(1 for ln in exe_lines if sym in ln)

    total_forbidden = sum(archive_hits.values()) + sum(exe_hits.values())
    assert total_forbidden == 0, f"Forbidden GUI symbols found! archives={archive_hits}, exe={exe_hits}"
    return {
        "ok": True,
        "archive_count": len(archives),
        "archive_defined_symbol_lines": len(all_lines),
        "exe_defined_symbol_lines": len(exe_lines),
        "archive_forbidden_hits": archive_hits,
        "exe_forbidden_hits": exe_hits,
    }


def _measure_single_boot(binary: Path, driver: str) -> Tuple[float, int, bool, int, bool]:
    """Measure process-spawn -> first system.ping JSON response over --daemon-stdio."""
    t0 = time.perf_counter()
    proc = subprocess.Popen(
        [str(binary), "--headless", "--rendering-driver", driver, "--daemon-stdio"],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    stderr_chunks: List[bytes] = []

    def _drain() -> None:
        assert proc.stderr is not None
        while True:
            chunk = proc.stderr.read(4096)
            if not chunk:
                break
            stderr_chunks.append(chunk)

    t_err = threading.Thread(target=_drain, daemon=True)
    t_err.start()

    try:
        assert proc.stdin is not None and proc.stdout is not None
        ping_req = (json.dumps({"id": "ping", "ops": [{"cmd": "system.ping", "args": {}}]}) + "\n").encode("utf-8")
        proc.stdin.write(ping_req)
        proc.stdin.flush()

        first_line = proc.stdout.readline()
        boot_ms = (time.perf_counter() - t0) * 1000.0

        quit_req = (json.dumps({"id": "quit", "ops": [{"cmd": "system.shutdown", "args": {}}]}) + "\n").encode("utf-8")
        proc.stdin.write(quit_req)
        proc.stdin.flush()
        proc.stdin.close()

        remaining_stdout = proc.stdout.read()
        rc = proc.wait(timeout=15)
        t_err.join(timeout=5)
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait(timeout=5)

    stderr_txt = b"".join(stderr_chunks).decode("utf-8", errors="replace")
    first_str = first_line.decode("utf-8", errors="replace").strip()
    resp1 = json.loads(first_str)
    ok1 = bool(resp1.get("ok") is True)

    rem_lines = [ln for ln in remaining_stdout.decode("utf-8", errors="replace").splitlines() if ln.strip()]
    stray_bytes = 0
    if len(rem_lines) != 1:
        stray_bytes = len(remaining_stdout)
    else:
        try:
            resp2 = json.loads(rem_lines[0])
            if resp2.get("ok") is not True:
                stray_bytes = len(rem_lines[0])
        except Exception:
            stray_bytes = len(rem_lines[0])

    leaked = ("objectdb instances were leaked" in stderr_txt.lower()) or ("leaked at exit" in stderr_txt.lower())
    return boot_ms, stray_bytes, ok1, rc, leaked


def run_gate1_boot_latency(binary: Path, runs: int = 3) -> Dict[str, Any]:
    out: Dict[str, Any] = {"ok": True, "drivers": {}}
    for driver in ("vulkan", "dummy"):
        times: List[float] = []
        for _ in range(runs):
            boot_ms, stray_bytes, ok1, rc, leaked = _measure_single_boot(binary, driver)
            assert ok1 is True, f"{driver} system.ping returned ok != true"
            assert stray_bytes == 0, f"{driver} emitted {stray_bytes} stray stdout bytes!"
            assert rc == 0, f"{driver} daemon exited rc={rc}"
            assert not leaked, f"{driver} daemon leaked ObjectDB instances!"
            times.append(round(boot_ms, 1))
        min_ms = min(times)
        avg_ms = round(sum(times) / len(times), 1)
        assert min_ms < 1000.0 and avg_ms < 1000.0, f"{driver} boot exceeded 1000ms: {times}"
        out["drivers"][driver] = {
            "min_ms": min_ms,
            "avg_ms": avg_ms,
            "runs_ms": times,
            "stray_stdout_bytes": 0,
            "objectdb_leaks": 0,
        }
    return out


def run_gate1_classdb_parity(binary: Path, qa_dir: Path) -> Dict[str, Any]:
    qa_dir.mkdir(parents=True, exist_ok=True)
    cand_path = qa_dir / "authoring_runtime_classdb.json"
    baseline_path = REPO_ROOT / ".agents" / "upstream_runtime_classdb.json"
    assert baseline_path.is_file(), f"Missing baseline ClassDB: {baseline_path}"

    p_dump = subprocess.run(
        [
            str(binary),
            "--headless",
            "--rendering-driver",
            "dummy",
            "--script",
            str(REPO_ROOT / "tools" / "dump_runtime_classdb.gd"),
            "--",
            "--out",
            str(cand_path),
        ],
        capture_output=True,
        text=True,
        timeout=30,
    )
    assert p_dump.returncode == 0 and cand_path.is_file(), f"ClassDB dump failed: {p_dump.stdout}\n{p_dump.stderr}"

    p_ver = subprocess.run(
        [
            sys.executable,
            str(REPO_ROOT / "tests" / "gates" / "verify_classdb_parity.py"),
            "--baseline",
            str(baseline_path),
            "--candidate",
            str(cand_path),
        ],
        capture_output=True,
        text=True,
        timeout=30,
    )
    assert p_ver.returncode == 0, f"ClassDB parity FAILED:\n{p_ver.stdout}\n{p_ver.stderr}"

    def _extract_int(label: str) -> int:
        m = re.search(rf"{re.escape(label)}\s*:\s*(\d+)", p_ver.stdout)
        return int(m.group(1)) if m else -1

    res = {
        "ok": True,
        "baseline_classes": _extract_int("Baseline classes"),
        "candidate_classes": _extract_int("Candidate classes"),
        "extra_authoring_classes": _extract_int("Extra authoring classes"),
        "missing_classes": _extract_int("Missing classes"),
        "parent_mismatches": _extract_int("Parent mismatches"),
        "instantiable_regressions": _extract_int("Instantiable regressions"),
        "missing_properties": _extract_int("Missing properties"),
        "missing_methods": _extract_int("Missing methods"),
        "missing_signals": _extract_int("Missing signals"),
        "missing_constants": _extract_int("Missing constants"),
        "missing_enums": _extract_int("Missing enums"),
    }
    for k in (
        "missing_classes",
        "parent_mismatches",
        "instantiable_regressions",
        "missing_properties",
        "missing_methods",
        "missing_signals",
        "missing_constants",
        "missing_enums",
    ):
        assert res[k] == 0, f"ClassDB parity regression on {k}: {res}"
    return res


# ---------------------------------------------------------------------------
# Gate 2: 100% Authoring Parity Audit
# ---------------------------------------------------------------------------


def run_gate2_parity_suite(binary: Path) -> Dict[str, Any]:
    t0 = time.perf_counter()
    p = subprocess.run(
        [sys.executable, str(REPO_ROOT / "tests" / "agent_parity" / "run_parity_suite.py"), "--bin", str(binary)],
        capture_output=True,
        text=True,
        timeout=180,
    )
    dt_ms = (time.perf_counter() - t0) * 1000.0
    assert p.returncode == 0, f"Gate 2 parity suite FAILED (rc={p.returncode}):\n{p.stdout}\n{p.stderr}"

    m_sum = re.search(r"PARITY SUITE SUMMARY:\s*(\d+)/(\d+)\s*PASSED,\s*(\d+)\s*FAILED", p.stdout)
    assert m_sum, f"Could not parse Gate 2 summary from stdout:\n{p.stdout}"
    passed, total, failed = int(m_sum.group(1)), int(m_sum.group(2)), int(m_sum.group(3))
    assert passed == total and failed == 0 and total >= 12, (passed, total, failed)

    m_cov = re.search(r"(\d+)/(\d+)\s*\(100\.0%\)\s*extract_to_authoring_service", p.stdout)
    assert m_cov, f"Could not verify 100.0% parity_matrix.json coverage in stdout:\n{p.stdout}"

    return {
        "ok": True,
        "tests_passed": passed,
        "tests_total": total,
        "tests_failed": failed,
        "parity_matrix_covered": int(m_cov.group(1)),
        "parity_matrix_total": int(m_cov.group(2)),
        "duration_ms": round(dt_ms, 1),
    }


# ---------------------------------------------------------------------------
# Gate 3: Visual & Export End-to-End Test
# ---------------------------------------------------------------------------


def run_gate3_visual_export(binary: Path, qa_dir: Path) -> Dict[str, Any]:
    p = subprocess.run(
        [
            sys.executable,
            str(REPO_ROOT / "tests" / "gates" / "run_gate3_visual_export.py"),
            "--bin",
            str(binary),
            "--qa-dir",
            str(qa_dir),
        ],
        capture_output=True,
        text=True,
        timeout=120,
    )
    assert p.returncode == 0, f"Gate 3 visual/export FAILED (rc={p.returncode}):\n{p.stdout}\n{p.stderr}"
    report_path = qa_dir / "gate3_report.json"
    assert report_path.is_file(), f"Missing {report_path}"
    return json.loads(report_path.read_text(encoding="utf-8"))


# ---------------------------------------------------------------------------
# Main Orchestrator
# ---------------------------------------------------------------------------


def main() -> int:
    parser = argparse.ArgumentParser(description="Run Acceptance Gates 1, 2, and 3 for godot-agent.")
    parser.add_argument("--bin", type=Path, default=DEFAULT_BIN, help="Path to godot-agent.exe")
    parser.add_argument("--qa-dir", type=Path, default=DEFAULT_QA_DIR, help="Output directory (default qa/gate3)")
    args = parser.parse_args()

    binary = args.bin.resolve()
    qa_dir = args.qa_dir.resolve()
    qa_dir.mkdir(parents=True, exist_ok=True)
    assert binary.is_file(), f"Binary not found: {binary}"

    t_all = time.perf_counter()
    print(f"=== Running godot-agent Acceptance Gates 1, 2, 3 against {binary} ===")

    g1_sym = run_gate1_zero_gui_symbols(binary)
    print(
        f"[PASS] Gate 1a Zero-GUI Symbols: {g1_sym['archive_count']} archives "
        f"({g1_sym['archive_defined_symbol_lines']:,} defined symbols) -> 0 forbidden GUI symbols"
    )

    g1_boot = run_gate1_boot_latency(binary, runs=3)
    vk = g1_boot["drivers"]["vulkan"]
    dm = g1_boot["drivers"]["dummy"]
    print(
        f"[PASS] Gate 1b Warm Daemon Boot (<1000ms): "
        f"vulkan min={vk['min_ms']}ms avg={vk['avg_ms']}ms | "
        f"dummy min={dm['min_ms']}ms avg={dm['avg_ms']}ms | stray_stdout=0, leaks=0"
    )

    g1_cdb = run_gate1_classdb_parity(binary, qa_dir)
    print(
        f"[PASS] Gate 1c Runtime ClassDB Parity: {g1_cdb['baseline_classes']} upstream vs "
        f"{g1_cdb['candidate_classes']} authoring (+{g1_cdb['extra_authoring_classes']}) -> 0 missing (100.0%)"
    )

    g2 = run_gate2_parity_suite(binary)
    print(
        f"[PASS] Gate 2 Authoring Parity Suite: {g2['tests_passed']}/{g2['tests_total']} PASS, "
        f"{g2['parity_matrix_covered']}/{g2['parity_matrix_total']} (100.0%) parity_matrix items ({g2['duration_ms']}ms)"
    )

    g3 = run_gate3_visual_export(binary, qa_dir)
    print(
        f"[PASS] Gate 3 Visual & Export E2E: 4 raw assets imported (deterministic uid://), "
        f"2D tiles={g3['tilemap_painted_cells']}, VHACD hulls={g3['vhacd_hull_count']}, "
        f"NavMesh3D polys={g3['navmesh_polygon_count']}, 120 ticks GPU capture={g3['sim_capture_ms']}ms, "
        f"bit-exact mask={len(g3['node_id_mask_visible_nodes'])} nodes (stray_px={g3['node_id_mask_stray_pixels']}), "
        f"exe={g3['export_exe_bytes']:,} B (smoke rc={g3['export_smoke_rc']} in {g3['export_smoke_ms']}ms), leaks=0"
    )

    total_ms = round((time.perf_counter() - t_all) * 1000.0, 1)
    summary = {
        "ok": True,
        "binary": str(binary),
        "binary_bytes": binary.stat().st_size,
        "gate1": {
            "zero_gui_symbols": g1_sym,
            "warm_boot": g1_boot,
            "classdb_parity": g1_cdb,
        },
        "gate2": g2,
        "gate3": g3,
        "total_ms": total_ms,
    }
    report_out = qa_dir / "all_gates_report.json"
    report_out.write_text(json.dumps(summary, indent=2), encoding="utf-8")
    print(f"\n=== ALL ACCEPTANCE GATES (1, 2, 3) PASSED in {total_ms} ms ===")
    print(f"Report written to {report_out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

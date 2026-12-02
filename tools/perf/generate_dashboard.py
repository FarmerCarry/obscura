#!/usr/bin/env python3
"""
Obscura Performance & Deploy Gate Dashboard Generator (3-Wave P0-P8 Edition).

Pure Python 3 standard-library generator producing a 100% offline, single-file
HTML5 + inline SVG + vanilla JS dark-theme engineering observability dashboard
from ``qa/perf/latest_report.json`` and ``qa/perf/history.jsonl``.

CLI:
    python tools/perf/generate_dashboard.py \
        --report qa/perf/latest_report.json \
        --history qa/perf/history.jsonl \
        --out qa/perf/dashboard.html
"""

from __future__ import annotations

import argparse
import html
import json
import math
import sys
from pathlib import Path
from typing import Any, Dict, List, Optional, Sequence, Tuple


# ---------------------------------------------------------------------------
# Safe parsing & formatting utilities
# ---------------------------------------------------------------------------

def safe_float(val: Any, default: float = 0.0) -> float:
    if val is None or isinstance(val, bool):
        return default
    try:
        f = float(val)
        return default if (math.isnan(f) or math.isinf(f)) else f
    except (TypeError, ValueError):
        return default


def safe_int(val: Any, default: int = 0) -> int:
    if val is None or isinstance(val, bool):
        return default
    try:
        return int(float(val))
    except (TypeError, ValueError):
        return default


def esc(val: Any) -> str:
    return html.escape("" if val is None else str(val), quote=True)


def safe_json_for_script(obj: Any) -> str:
    raw = json.dumps(obj, ensure_ascii=False, separators=(",", ":"))
    return (
        raw.replace("</", "<\\/")
        .replace("<!--", "<\\!--")
        .replace("\u2028", "\\u2028")
        .replace("\u2029", "\\u2029")
    )


def fmt_num(val: Optional[float], unit: str = "") -> str:
    if val is None:
        return "—"
    v = safe_float(val)
    if unit in ("count", "symbols", "leaks", "objects", "nodes", "events", ""):
        if abs(v - round(v)) < 1e-6 and abs(v) < 1e12:
            return f"{int(round(v)):,}"
    av = abs(v)
    if av == 0.0:
        return "0"
    if av >= 1000.0:
        return f"{v:,.1f}"
    if av >= 100.0:
        return f"{v:.1f}"
    if av >= 10.0:
        return f"{v:.2f}"
    if av >= 0.1:
        return f"{v:.3f}"
    return f"{v:.4f}"


def fmt_ms_from_usec(usec: float) -> str:
    ms = safe_float(usec) / 1000.0
    if ms == 0.0:
        return "0 ms"
    if ms < 0.01:
        return f"{safe_float(usec):.1f} µs"
    if ms < 1.0:
        return f"{ms:.3f} ms"
    if ms < 100.0:
        return f"{ms:.2f} ms"
    return f"{ms:,.1f} ms"


def fmt_usec(usec: float) -> str:
    u = safe_float(usec)
    if u >= 1_000_000.0:
        return f"{u / 1_000_000.0:.2f} s"
    if u >= 1_000.0:
        return f"{u / 1_000.0:.2f} ms"
    return f"{u:,.1f} µs"


def fmt_mb(byte_count: float) -> str:
    b = safe_float(byte_count)
    if b <= 0.0:
        return "0.0 MB"
    return f"{b / (1024.0 * 1024.0):.1f} MB"


def fmt_pct_delta(pct: Optional[float]) -> str:
    if pct is None:
        return "—"
    v = safe_float(pct)
    if abs(v) < 0.05:
        return "0.0%"
    sign = "+" if v > 0 else ""
    return f"{sign}{v:.1f}%"


def metric_val(m: Optional[Dict[str, Any]]) -> Optional[float]:
    if not isinstance(m, dict):
        return None
    if m.get("p50") is not None:
        return safe_float(m.get("p50"))
    if m.get("value") is not None:
        return safe_float(m.get("value"))
    return None


def metric_is_higher_better(name: str, unit: str) -> bool:
    u = (unit or "").lower().strip()
    n = (name or "").lower()
    if u in ("hz", "fps", "tps", "ticks/s", "ops/s", "req/s", "mb/s", "gb/s"):
        return True
    if any(tok in n for tok in ("_hz", "_fps", "throughput", "ticks_per_sec", "ops_per_sec")):
        return True
    return False


def categorize_metric(name: str) -> str:
    n = name.lower()
    if n.startswith("boot_"):
        return "Boot"
    if any(k in n for k in ("ping_", "batch_", "large_payload", "bulk_tilemap", "rollback", "rpc", "daemon")):
        return "Protocol"
    if any(k in n for k in ("sim_", "capture_", "first_capture", "gpu_", "render_")):
        return "Sim & GPU"
    if any(k in n for k in ("authoring_", "asset_", "geom_", "tile", "bake_", "fs_")):
        return "Authoring"
    if any(k in n for k in ("export_", "pack_")):
        return "Export"
    if any(k in n for k in ("binary_", "rss", "mem", "objectdb", "orphan", "symbol", "leak")):
        return "Hygiene"
    return "Other"


def delta_pct(curr: Optional[float], prev: Optional[float]) -> Optional[float]:
    if curr is None or prev is None:
        return None
    if abs(prev) < 1e-12:
        return None
    return ((curr - prev) / abs(prev)) * 100.0


def status_class(status: str) -> str:
    s = (status or "UNKNOWN").upper()
    if s in ("PASS", "OK", "HEALTHY", "CLEAN", "ACTIVE", "VERIFIED"):
        return "pass"
    if s in ("WARN", "WARNING", "PARTIAL", "DEGRADED"):
        return "warn"
    if s in ("FAIL", "ERROR", "REGRESSION", "LEAK"):
        return "fail"
    return "muted"


def delta_class(pct: Optional[float], higher_better: bool = False) -> str:
    if pct is None or abs(pct) < 1.0:
        return "delta-flat"
    improved = (pct > 0) if higher_better else (pct < 0)
    return "delta-good" if improved else "delta-bad"


# ---------------------------------------------------------------------------
# Data Loading & Multi-Wave History Resolution
# ---------------------------------------------------------------------------

def load_report(path: Path) -> Dict[str, Any]:
    with path.open("r", encoding="utf-8") as f:
        data = json.load(f)
    if not isinstance(data, dict):
        raise ValueError(f"Report at {path} must be a JSON object.")
    return data


def _run_identity(run: Dict[str, Any]) -> Tuple[str, str, str]:
    return (
        str(run.get("timestamp_utc") or ""),
        str(run.get("label") or ""),
        str((run.get("binary") or {}).get("sha256") or ""),
    )


def load_history(
    history_path: Optional[Path],
    latest_report: Dict[str, Any],
) -> Tuple[List[Dict[str, Any]], Optional[Dict[str, Any]], Optional[Dict[str, Any]]]:
    """Return ``(runs, prev_run, first_run)`` across all recorded waves."""
    runs: List[Dict[str, Any]] = []
    if history_path and history_path.exists():
        with history_path.open("r", encoding="utf-8") as f:
            for line in f:
                s = line.strip()
                if not s:
                    continue
                try:
                    obj = json.loads(s)
                    if isinstance(obj, dict):
                        runs.append(obj)
                except json.JSONDecodeError:
                    continue

    latest_id = _run_identity(latest_report)
    if not runs:
        runs = [latest_report]
    elif _run_identity(runs[-1]) != latest_id:
        runs.append(latest_report)
    else:
        runs[-1] = latest_report

    # Choose step-comparison run (`prev_run`): prefer most recent earlier run
    # with a distinct label (so recalibrating & re-running the latest wave
    # preserves wave-over-wave deltas), else fall back to immediate predecessor.
    prev_run: Optional[Dict[str, Any]] = None
    first_run: Optional[Dict[str, Any]] = None
    if len(runs) >= 2:
        curr_label = str(latest_report.get("label") or "")
        for candidate in reversed(runs[:-1]):
            if str(candidate.get("label") or "") != curr_label and curr_label:
                prev_run = candidate
                break
        if prev_run is None:
            prev_run = runs[-2]

        if _run_identity(runs[0]) != latest_id:
            first_run = runs[0]

    return runs, prev_run, first_run


# ---------------------------------------------------------------------------
# Telemetry Health Evaluator (5 Pillars including P4 Chrome Trace)
# ---------------------------------------------------------------------------

def _capture_has_substage(cap: Dict[str, Any]) -> bool:
    for rd in cap.values():
        if not isinstance(rd, dict):
            continue
        for p in ("rgb", "depth", "normal", "node_id_mask"):
            if any(
                safe_float(rd.get(f"{p}_{stage}_usec"), 0.0) > 0.0
                for stage in ("gpu_readback", "encode", "stats")
            ):
                return True
    return False


def evaluate_telemetry_health(report: Dict[str, Any]) -> Dict[str, Any]:
    mem = report.get("memory_snapshot") or {}
    daemon = report.get("daemon_telemetry") or {}
    cap = report.get("capture_breakdown") or {}
    by_cmd = daemon.get("by_command") if isinstance(daemon.get("by_command"), dict) else {}

    # 1. Native RPC Profiling
    ops_total = safe_int(daemon.get("ops_total"), 0)
    reqs_total = safe_int(daemon.get("requests_total"), 0)
    has_rpc_prof = ops_total > 0 and len(by_cmd) > 0

    # 2. OS Process RSS Tracking
    rss_bytes = safe_float(mem.get("process_rss_bytes"), 0.0)
    peak_rss_bytes = safe_float(mem.get("process_peak_rss_bytes"), 0.0)
    static_bytes = safe_float(mem.get("static_bytes"), 0.0)
    has_os_rss = (rss_bytes > 0.0) or (peak_rss_bytes > 0.0)

    # 3. Per-Pass GPU Capture Timing (+ P0/P4 Sub-Stage Attribution)
    has_gpu_passes = False
    for res_data in cap.values():
        if isinstance(res_data, dict):
            if any(
                safe_float(res_data.get(k), 0.0) > 0.0
                for k in ("rgb_usec", "depth_usec", "normal_usec", "node_id_mask_usec")
            ):
                has_gpu_passes = True
                break
    has_substage = _capture_has_substage(cap)

    # 4. Daemon Loop Bypass Awareness
    explicit_bypass = None
    for container_key in ("time", "sim", "telemetry_flags"):
        sub = report.get(container_key)
        if isinstance(sub, dict) and "daemon_loop_bypassed" in sub:
            explicit_bypass = bool(sub.get("daemon_loop_bypassed"))
            break
    if explicit_bypass is not None:
        has_loop_awareness = True
        bypass_detail = (
            "Explicit time.daemon_loop_bypassed=true reported; Performance::TIME_FPS=0.0 is expected in headless daemon mode."
            if explicit_bypass
            else "Explicit time.daemon_loop_bypassed=false reported; main loop frame timers active."
        )
    elif has_rpc_prof:
        has_loop_awareness = True
        bypass_detail = (
            "Native daemon profiler active; Main::iteration() bypass acknowledged "
            "(wall-clock RPC & sim timing replaces frozen Performance::TIME_FPS)."
        )
    else:
        has_loop_awareness = False
        bypass_detail = (
            "Pre-opt telemetry: Main::iteration() returns early in daemon mode, leaving "
            "Performance::TIME_FPS/TIME_PROCESS frozen at 0.0 without daemon bypass flag."
        )

    # 5. Chrome Trace / Perfetto Export (P4)
    trace_events = safe_int(daemon.get("trace_exported_events"), 0)
    has_trace = trace_events > 0

    checks = [
        {
            "id": "daemon_loop_bypass",
            "title": "Daemon Loop Bypass Awareness",
            "ok": has_loop_awareness,
            "status": "PASS" if has_loop_awareness else "WARN",
            "summary": "Tracked" if has_loop_awareness else "Blind Spot",
            "detail": bypass_detail,
        },
        {
            "id": "native_rpc_profiling",
            "title": "Native Daemon RPC Profiling",
            "ok": has_rpc_prof,
            "status": "PASS" if has_rpc_prof else "WARN",
            "summary": f"{ops_total:,} ops / {len(by_cmd)} cmds" if has_rpc_prof else "Not Reported",
            "detail": (
                f"Recorded {reqs_total:,} requests, {ops_total:,} ops across {len(by_cmd)} distinct commands with p50/p95 histograms."
                if has_rpc_prof
                else "daemon_telemetry.ops_total == 0 or by_command empty (pre-opt binary lacks in-process RPC profiler)."
            ),
        },
        {
            "id": "os_rss_tracking",
            "title": "OS Process RSS Tracking",
            "ok": has_os_rss,
            "status": "PASS" if has_os_rss else "WARN",
            "summary": f"Peak {fmt_mb(max(peak_rss_bytes, rss_bytes))}" if has_os_rss else "Missing",
            "detail": (
                f"Live RSS {fmt_mb(rss_bytes)}, Peak RSS {fmt_mb(peak_rss_bytes)} vs Godot static {fmt_mb(static_bytes)} "
                f"(untracked OS/driver delta: {fmt_mb(max(0.0, max(rss_bytes, peak_rss_bytes) - static_bytes))})."
                if has_os_rss
                else "process_rss_bytes == 0; only Godot Performance::MEMORY_STATIC is visible (omits driver/heap allocations)."
            ),
        },
        {
            "id": "per_pass_gpu_timing",
            "title": "Per-Pass GPU Capture Timing",
            "ok": has_gpu_passes,
            "status": "PASS" if has_gpu_passes else "WARN",
            "summary": (
                "4-Pass + Sub-Stage"
                if (has_gpu_passes and has_substage)
                else ("4-Pass Breakdown" if has_gpu_passes else "Unavailable")
            ),
            "detail": (
                "Granular physics/rgb/depth/normal/mask timings plus P0/P4 GPU+Readback vs Parallel PNG Encode vs Stats attribution."
                if (has_gpu_passes and has_substage)
                else (
                    "Granular physics_usec, rgb_usec, depth_usec, normal_usec, and node_id_mask_usec captured per resolution."
                    if has_gpu_passes
                    else "Per-pass GPU capture timings are 0 (pre-opt binary or dummy-only mode without Vulkan passes)."
                )
            ),
        },
        {
            "id": "chrome_trace_perfetto",
            "title": "Chrome Trace / Perfetto Export (P4)",
            "ok": has_trace,
            "status": "PASS" if has_trace else "WARN",
            "summary": f"PASS · {trace_events:,} events" if has_trace else "Not Exported",
            "detail": (
                f"Exported {trace_events:,} Chrome Trace events via debug.get_metrics(export_trace_path) — "
                "ready for ui.perfetto.dev and chrome://tracing."
                if has_trace
                else "daemon_telemetry.trace_exported_events == 0 (pre-P4 binary or trace export disabled)."
            ),
        },
    ]

    score = sum(1 for c in checks if c["ok"])
    return {
        "score": score,
        "total": len(checks),
        "status": "PASS" if score == len(checks) else ("WARN" if score >= 2 else "FAIL"),
        "checks": checks,
    }


# ---------------------------------------------------------------------------
# Inline SVG Generators
# ---------------------------------------------------------------------------

def svg_sparkline(
    points: Sequence[Tuple[str, Optional[float]]],
    unit: str,
    slo_max: Optional[float] = None,
    width: int = 148,
    height: int = 30,
) -> str:
    valid = [(i, lbl, v) for i, (lbl, v) in enumerate(points) if v is not None]
    if not valid:
        return (
            f'<svg class="spark" width="{width}" height="{height}" viewBox="0 0 {width} {height}" '
            f'role="img" aria-label="No history data">'
            f'<line x1="4" y1="{height / 2:.1f}" x2="{width - 4}" y2="{height / 2:.1f}" '
            f'stroke="#334155" stroke-dasharray="3,3" stroke-width="1"/>'
            f"</svg>"
        )

    pad_x = 6.0
    pad_y = 5.0
    vals = [v for _, _, v in valid]
    vmin = min(vals)
    vmax = max(vals)
    if slo_max is not None and slo_max > 0 and vmax <= slo_max * 1.15 and vmax >= slo_max * 0.5:
        vmax = max(vmax, slo_max)
    span = vmax - vmin
    if span < 1e-9:
        span = max(abs(vmax) * 0.2, 1.0)
        vmin = vmin - span * 0.5
        vmax = vmax + span * 0.5
        span = vmax - vmin

    n_total = max(len(points), 1)
    coords: List[Tuple[float, float, str, float]] = []
    for idx, lbl, v in valid:
        if n_total == 1:
            x = width * 0.5
        else:
            x = pad_x + (idx / (n_total - 1)) * (width - 2 * pad_x)
        y = (height - pad_y) - ((v - vmin) / span) * (height - 2 * pad_y)
        coords.append((x, y, lbl, v))

    stroke = "#38bdf8"
    if len(valid) >= 2:
        first_v = valid[0][2]
        last_v = valid[-1][2]
        if last_v < first_v * 0.98:
            stroke = "#10b981"
        elif last_v > first_v * 1.05:
            stroke = "#f59e0b"

    parts: List[str] = [
        f'<svg class="spark" width="{width}" height="{height}" viewBox="0 0 {width} {height}" role="img">'
    ]

    if slo_max is not None and vmin <= slo_max <= vmax:
        sy = (height - pad_y) - ((slo_max - vmin) / span) * (height - 2 * pad_y)
        parts.append(
            f'<line x1="{pad_x:.1f}" y1="{sy:.1f}" x2="{width - pad_x:.1f}" y2="{sy:.1f}" '
            f'stroke="#f43f5e" stroke-opacity="0.45" stroke-dasharray="2,2" stroke-width="1"/>'
        )

    if len(coords) >= 2:
        pts_str = " ".join(f"{x:.1f},{y:.1f}" for x, y, _, _ in coords)
        area_pts = (
            f"{coords[0][0]:.1f},{height - pad_y:.1f} "
            + pts_str
            + f" {coords[-1][0]:.1f},{height - pad_y:.1f}"
        )
        parts.append(
            f'<polygon points="{area_pts}" fill="{stroke}" fill-opacity="0.14"/>'
        )
        parts.append(
            f'<polyline points="{pts_str}" fill="none" stroke="{stroke}" '
            f'stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"/>'
        )

    for idx_c, (x, y, lbl, v) in enumerate(coords):
        is_last = idx_c == len(coords) - 1
        r = "3.0" if is_last else "2.0"
        fill = stroke if is_last else "#cbd5e1"
        tip = f"{lbl}: {fmt_num(v, unit)} {unit}".strip()
        parts.append(
            f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r}" fill="{fill}">'
            f"<title>{esc(tip)}</title></circle>"
        )

    parts.append("</svg>")
    return "".join(parts)


def svg_stacked_bar(
    segments: Sequence[Tuple[str, float, str]],
    total_val: Optional[float] = None,
    width: int = 680,
    height: int = 28,
    unit_fmt=fmt_ms_from_usec,
    salt: str = "",
) -> str:
    seg_sum = sum(max(0.0, safe_float(v)) for _, v, _ in segments)
    denom = max(safe_float(total_val, seg_sum), seg_sum)
    if denom <= 0.0:
        return (
            f'<svg class="stacked-svg" viewBox="0 0 {width} {height}" role="img">'
            f'<rect x="0" y="2" width="{width}" height="{height - 4}" rx="6" fill="#1e293b"/>'
            f'<text x="{width / 2:.1f}" y="{height / 2 + 4:.1f}" text-anchor="middle" '
            f'fill="#64748b" font-size="11" font-family="ui-monospace,monospace">No timing samples</text>'
            f"</svg>"
        )

    clip_id = f"clip_{abs(hash((width, height, round(denom, 2), len(segments), salt))) % 10000000}"
    parts: List[str] = [
        f'<svg class="stacked-svg" viewBox="0 0 {width} {height}" role="img">',
        f'<defs><clipPath id="{clip_id}">'
        f'<rect x="0" y="2" width="{width}" height="{height - 4}" rx="6"/>'
        f"</clipPath></defs>",
        f'<rect x="0" y="2" width="{width}" height="{height - 4}" rx="6" fill="#1e293b"/>',
        f'<g clip-path="url(#{clip_id})">',
    ]
    x = 0.0
    for name, raw_val, color in segments:
        v = max(0.0, safe_float(raw_val))
        if v <= 0.0:
            continue
        w = (v / denom) * width
        pct = (v / denom) * 100.0
        tip = f"{name}: {unit_fmt(v)} ({pct:.1f}%)"
        parts.append(
            f'<rect x="{x:.2f}" y="2" width="{max(w, 0.8):.2f}" height="{height - 4}" fill="{color}">'
            f"<title>{esc(tip)}</title></rect>"
        )
        if w >= 52.0:
            parts.append(
                f'<text x="{x + w / 2:.1f}" y="{height / 2 + 4:.1f}" text-anchor="middle" '
                f'fill="#0b1120" font-size="10.5" font-weight="700" '
                f'font-family="ui-monospace,Consolas,monospace">{pct:.0f}%</text>'
            )
        x += w
    parts.append("</g></svg>")
    return "".join(parts)


def svg_horizontal_bars(
    items: Sequence[Dict[str, Any]],
    *,
    width: int = 640,
    row_h: int = 28,
    label_w: int = 210,
    val_w: int = 115,
    primary_color: str = "#38bdf8",
    secondary_color: str = "#f59e0b",
    empty_msg: str = "No data recorded",
) -> str:
    if not items:
        return (
            f'<svg class="hbar-svg" viewBox="0 0 {width} 64" role="img">'
            f'<rect x="0" y="6" width="{width}" height="52" rx="8" fill="#0f172a" stroke="#1e293b"/>'
            f'<text x="{width / 2:.1f}" y="36" text-anchor="middle" fill="#64748b" '
            f'font-size="12" font-family="ui-monospace,monospace">{esc(empty_msg)}</text>'
            f"</svg>"
        )

    bar_x = label_w + 8
    bar_max_w = max(80, width - bar_x - val_w - 8)
    max_val = max(
        max(
            safe_float(it.get("primary"), 0.0),
            safe_float(it.get("secondary"), 0.0),
        )
        for it in items
    )
    if max_val <= 0.0:
        max_val = 1.0

    top_pad = 8
    height = top_pad + len(items) * row_h + 6
    parts: List[str] = [
        f'<svg class="hbar-svg" viewBox="0 0 {width} {height}" role="img">'
    ]
    for i, it in enumerate(items):
        y = top_pad + i * row_h
        lbl = str(it.get("label") or "")
        lbl_short = lbl[:28] + "…" if len(lbl) > 30 else lbl
        p_val = max(0.0, safe_float(it.get("primary"), 0.0))
        s_val = it.get("secondary")
        p_col = str(it.get("color") or primary_color)
        val_txt = str(it.get("value_text") or fmt_num(p_val))
        tip = str(it.get("tooltip") or f"{lbl}: {val_txt}")

        pw = (p_val / max_val) * bar_max_w
        parts.append(f'<g class="hbar-row"><title>{esc(tip)}</title>')
        parts.append(
            f'<text x="{label_w}" y="{y + 15}" text-anchor="end" fill="#cbd5e1" '
            f'font-size="11.5" font-family="ui-monospace,Consolas,monospace">{esc(lbl_short)}</text>'
        )
        parts.append(
            f'<rect x="{bar_x}" y="{y + 4}" width="{bar_max_w}" height="15" rx="4" fill="#1e293b"/>'
        )
        if s_val is not None and safe_float(s_val) > 0.0:
            sw = (min(safe_float(s_val), max_val) / max_val) * bar_max_w
            parts.append(
                f'<rect x="{bar_x}" y="{y + 4}" width="{max(sw, 2.0):.1f}" height="15" rx="4" '
                f'fill="{secondary_color}" fill-opacity="0.32"/>'
            )
            parts.append(
                f'<line x1="{bar_x + sw:.1f}" y1="{y + 2}" x2="{bar_x + sw:.1f}" y2="{y + 21}" '
                f'stroke="{secondary_color}" stroke-width="2"/>'
            )
        if p_val > 0.0:
            parts.append(
                f'<rect x="{bar_x}" y="{y + 4}" width="{max(pw, 2.0):.1f}" height="15" rx="4" '
                f'fill="{p_col}" fill-opacity="0.88"/>'
            )
        parts.append(
            f'<text x="{bar_x + bar_max_w + 8}" y="{y + 15}" fill="#e2e8f0" '
            f'font-size="11" font-family="ui-monospace,Consolas,monospace">{esc(val_txt)}</text>'
        )
        parts.append("</g>")

    parts.append("</svg>")
    return "".join(parts)


# ---------------------------------------------------------------------------
# View 1: Executive Deploy Gate & Multi-Wave Progression Header
# ---------------------------------------------------------------------------

def render_view_1_executive(
    report: Dict[str, Any],
    prev_run: Optional[Dict[str, Any]],
    first_run: Optional[Dict[str, Any]],
    history: Sequence[Dict[str, Any]],
) -> str:
    status = str(report.get("status") or "UNKNOWN").upper()
    s_cls = status_class(status)
    label = str(report.get("label") or "unlabeled")
    ts = str(report.get("timestamp_utc") or "—")
    git_sha = str(report.get("git_sha") or "—")
    schema_ver = str(report.get("schema_version") or "1.0")
    binary = report.get("binary") or {}
    host = report.get("host") or {}
    summary = report.get("summary") or {}
    metrics = report.get("metrics") or {}
    mem = report.get("memory_snapshot") or {}

    bin_sha = str(binary.get("sha256") or "—")
    bin_sha_short = bin_sha[:12] + "…" if len(bin_sha) > 14 else bin_sha
    bin_bytes = safe_float(binary.get("size_bytes"), 0.0)
    bin_mb = bin_bytes / (1024.0 * 1024.0) if bin_bytes > 0 else safe_float(metric_val(metrics.get("binary_size_mb")), 0.0)
    gui_syms = binary.get("forbidden_gui_symbols")
    gui_syms_int = safe_int(gui_syms, 0) if gui_syms is not None else 0
    gui_gate_ok = gui_syms_int == 0

    obj_leaks = safe_int(summary.get("objectdb_leaks"), 0)
    leak_gate_ok = obj_leaks == 0

    boot_dummy = metric_val(metrics.get("boot_dummy_ms"))
    boot_dummy_slo = safe_float((metrics.get("boot_dummy_ms") or {}).get("slo_max"), 250.0)
    boot_vulkan = metric_val(metrics.get("boot_vulkan_ms"))
    boot_vulkan_slo = safe_float((metrics.get("boot_vulkan_ms") or {}).get("slo_max"), 1000.0)
    boot_ok = (
        (boot_dummy is None or boot_dummy <= max(boot_dummy_slo, 1000.0))
        and (boot_vulkan is None or boot_vulkan <= max(boot_vulkan_slo, 1000.0))
    )

    peak_rss_bytes = max(
        safe_float(mem.get("process_peak_rss_bytes"), 0.0),
        safe_float(mem.get("process_rss_bytes"), 0.0),
    )
    peak_rss_mb = peak_rss_bytes / (1024.0 * 1024.0) if peak_rss_bytes > 0 else metric_val(metrics.get("peak_rss_mb"))

    checked = safe_int(summary.get("metrics_checked"), len(metrics))
    passed = safe_int(summary.get("passed"), 0)
    warnings_cnt = safe_int(summary.get("warnings"), len(report.get("warnings") or []))
    reg_cnt = safe_int(summary.get("regressions"), len(report.get("regressions") or []))

    # --- 3-Wave Cumulative & Step Progression Banner ---
    ab_html = ""
    if prev_run is not None:
        prev_label = str(prev_run.get("label") or "previous")
        prev_metrics = prev_run.get("metrics") or {}
        first_metrics = (first_run or {}).get("metrics") or {}
        has_multi_wave = (
            first_run is not None
            and _run_identity(first_run) != _run_identity(prev_run)
        )
        first_label = str((first_run or prev_run).get("label") or "baseline")

        # Unique wave label trail (up to last 6 distinct wave labels)
        wave_trail: List[str] = []
        for r in history:
            rl = str(r.get("label") or "run")
            if not wave_trail or wave_trail[-1] != rl:
                wave_trail.append(rl)
        trail_html = ' <span class="ab-arrow">&rarr;</span> '.join(
            f'<strong>{esc(wl)}</strong>' if i == len(wave_trail) - 1 else f'<span>{esc(wl)}</span>'
            for i, wl in enumerate(wave_trail[-5:])
        )

        spotlight_keys = [
            "batch_scene_patch_50ops_ms",
            "sim_capture_1280x720_4buf_ms",
            "sim_capture_640x480_4buf_ms",
            "ping_tcp_socket_p50_ms",
            "large_payload_tilemap_2000cells_ms",
            "authoring_pipeline_ms",
            "atomic_rollback_ms",
            "boot_vulkan_ms",
            "boot_dummy_ms",
            "sim_step_240ticks_ms",
            "export_pack_ms",
        ]
        # tuple: (key, first_v, prev_v, curr_v, step_pct, cum_pct, unit, higher_better)
        deltas: List[Tuple[str, Optional[float], Optional[float], float, Optional[float], Optional[float], str, bool]] = []
        seen = set()
        ordered_keys = [k for k in spotlight_keys if k in metrics] + [
            k for k in metrics if k not in spotlight_keys
        ]
        for k in ordered_keys:
            if k in seen:
                continue
            seen.add(k)
            cv = metric_val(metrics.get(k))
            pv = metric_val(prev_metrics.get(k))
            fv = metric_val(first_metrics.get(k)) if first_run else pv
            s_pct = delta_pct(cv, pv)
            c_pct = delta_pct(cv, fv)
            if cv is None or (s_pct is None and c_pct is None):
                continue
            unit = str((metrics.get(k) or {}).get("unit") or "ms")
            hb = metric_is_higher_better(k, unit)
            deltas.append((k, fv, pv, cv, s_pct, c_pct, unit, hb))

        def _score_improvement(d: Tuple[Any, ...]) -> float:
            # Prefer big cumulative improvements, then step improvements
            s_p = d[4] if d[4] is not None else 0.0
            c_p = d[5] if d[5] is not None else s_p
            hb = d[7]
            eff_c = c_p if hb else -c_p
            eff_s = s_p if hb else -s_p
            return max(eff_c, eff_s)

        improvements = [d for d in deltas if _score_improvement(d) > 0.5]
        improvements.sort(key=_score_improvement, reverse=True)
        others = [d for d in deltas if d not in improvements]
        featured = (improvements + others)[:6]

        base_tel_run = first_run if has_multi_wave else prev_run
        prev_tel = evaluate_telemetry_health(base_tel_run)
        curr_tel = evaluate_telemetry_health(report)
        tel_upgrade = ""
        if curr_tel["score"] > prev_tel["score"]:
            newly_enabled = [
                c["title"]
                for c, pc in zip(curr_tel["checks"], prev_tel["checks"])
                if c["ok"] and not pc["ok"]
            ]
            tel_upgrade = (
                f'<div class="ab-tel-badge">Telemetry Coverage: '
                f'<strong>{prev_tel["score"]}/{prev_tel["total"]} &rarr; {curr_tel["score"]}/{curr_tel["total"]}</strong> '
                f'({esc(", ".join(newly_enabled[:3]))}{"…" if len(newly_enabled) > 3 else ""})</div>'
            )

        cards_html = []
        for k, fv, pv, cv, s_pct, c_pct, unit, hb in featured:
            anchor_v = fv if (has_multi_wave and fv is not None) else pv
            anchor_pct = c_pct if (has_multi_wave and c_pct is not None) else s_pct
            speedup_txt = ""
            if not hb and anchor_v is not None and cv > 0 and anchor_v > cv * 1.15:
                speedup_txt = f" · {anchor_v / cv:.2f}× faster"

            if has_multi_wave and fv is not None and pv is not None:
                val_line = (
                    f'<span class="ab-prev" title="{esc(first_label)}">{esc(fmt_num(fv, unit))}</span>'
                    f'<span class="ab-arrow">&rarr;</span>'
                    f'<span class="ab-mid" title="{esc(prev_label)}">{esc(fmt_num(pv, unit))}</span>'
                    f'<span class="ab-arrow">&rarr;</span>'
                    f'<span class="ab-curr">{esc(fmt_num(cv, unit))} {esc(unit)}</span>'
                )
                delta_line = (
                    f'<div class="ab-delta-pair">'
                    f'<span class="ab-delta {delta_class(c_pct, hb)}" title="Cumulative ({esc(first_label)} → {esc(label)})">'
                    f'Cum {esc(fmt_pct_delta(c_pct))}{esc(speedup_txt)}</span>'
                    f'<span class="ab-step {delta_class(s_pct, hb)}" title="Step ({esc(prev_label)} → {esc(label)})">'
                    f'Step {esc(fmt_pct_delta(s_pct))}</span>'
                    f"</div>"
                )
            else:
                val_line = (
                    f'<span class="ab-prev">{esc(fmt_num(pv, unit))}</span>'
                    f'<span class="ab-arrow">&rarr;</span>'
                    f'<span class="ab-curr">{esc(fmt_num(cv, unit))} {esc(unit)}</span>'
                )
                delta_line = (
                    f'<div class="ab-delta {delta_class(s_pct, hb)}">'
                    f'{esc(fmt_pct_delta(s_pct))}{esc(speedup_txt)}</div>'
                )

            cards_html.append(
                f'<div class="ab-card">'
                f'<div class="ab-metric" title="{esc(k)}">{esc(k)}</div>'
                f'<div class="ab-values">{val_line}</div>'
                f"{delta_line}"
                f"</div>"
            )

        badge_lbl = f"{len(wave_trail)}-WAVE PROGRESSION" if has_multi_wave else "A/B COMPARISON"
        ab_html = (
            f'<div class="ab-banner">'
            f'<div class="ab-header">'
            f'<div><span class="pill pill-info">{esc(badge_lbl)}</span> {trail_html}</div>'
            f"{tel_upgrade}"
            f"</div>"
            f'<div class="ab-grid">{"".join(cards_html) if cards_html else "<div class=muted>No overlapping numeric metrics between runs.</div>"}</div>'
            f"</div>"
        )
    else:
        ab_html = (
            '<div class="ab-banner ab-single">'
            '<span class="pill pill-muted">BASELINE RUN</span> '
            'Single run in history. Append additional runs to <code>history.jsonl</code> to unlock multi-wave cumulative &amp; step speedup deltas.'
            "</div>"
        )

    # --- Regressions & Warnings Callout ---
    regs = report.get("regressions") or []
    warns = report.get("warnings") or []
    alerts_html = ""
    if regs or warns:
        def _fmt_alert(item: Any) -> str:
            if isinstance(item, dict) and ("metric" in item or "reason" in item):
                m_name = item.get("metric") or "metric"
                reason = item.get("reason") or json.dumps(item, ensure_ascii=False)
                return f"{m_name} — {reason}"
            return item if isinstance(item, str) else json.dumps(item, ensure_ascii=False)

        items_li = []
        for r in regs:
            items_li.append(f'<li class="alert-fail"><strong>REGRESSION:</strong> {esc(_fmt_alert(r))}</li>')
        for w in warns:
            items_li.append(f'<li class="alert-warn"><strong>WARNING:</strong> {esc(_fmt_alert(w))}</li>')
        alerts_html = f'<ul class="alert-list">{"".join(items_li)}</ul>'

    # --- Compact History Timeline Strip (when >= 2 runs) ---
    hist_strip = ""
    if len(history) >= 2:
        h_rows = []
        recent = history[-8:]
        for idx, r in enumerate(recent):
            rm = r.get("metrics") or {}
            rmem = r.get("memory_snapshot") or {}
            rd = r.get("daemon_telemetry") or {}
            rs = str(r.get("status") or "UNKNOWN").upper()
            r_boot_v = metric_val(rm.get("boot_vulkan_ms"))
            r_patch = metric_val(rm.get("batch_scene_patch_50ops_ms"))
            r_cap = metric_val(rm.get("sim_capture_1280x720_4buf_ms")) or metric_val(rm.get("sim_capture_640x480_4buf_ms"))
            r_rss_b = max(safe_float(rmem.get("process_peak_rss_bytes"), 0.0), safe_float(rmem.get("process_rss_bytes"), 0.0))
            r_rss = r_rss_b / (1024.0 * 1024.0) if r_rss_b > 0 else metric_val(rm.get("peak_rss_mb"))
            r_trace = safe_int(rd.get("trace_exported_events"), 0)
            is_curr = (idx == len(recent) - 1)
            row_cls = "row-current" if is_curr else ""
            h_rows.append(
                f'<tr class="{row_cls}">'
                f'<td><strong>{esc(r.get("label") or f"run-{idx+1}")}</strong>{" <span class=pill-mini>CURRENT</span>" if is_curr else ""}</td>'
                f'<td class="mono muted">{esc(r.get("timestamp_utc") or "—")}</td>'
                f'<td><span class="pill pill-{status_class(rs)}">{esc(rs)}</span></td>'
                f'<td class="mono num">{esc(fmt_num(r_boot_v, "ms") + " ms" if r_boot_v is not None else "—")}</td>'
                f'<td class="mono num">{esc(fmt_num(r_patch, "ms") + " ms" if r_patch is not None else "—")}</td>'
                f'<td class="mono num">{esc(fmt_num(r_cap, "ms") + " ms" if r_cap is not None else "—")}</td>'
                f'<td class="mono num">{esc(fmt_num(r_rss, "MB") + " MB" if r_rss is not None else "—")}</td>'
                f'<td class="mono num">{esc(f"{r_trace:,}" if r_trace > 0 else "—")}</td>'
                f"</tr>"
            )
        hist_strip = (
            '<details class="history-drawer" open>'
            f'<summary>Deployment Wave History ({len(history)} run{"s" if len(history) != 1 else ""} recorded)</summary>'
            '<div class="table-wrap"><table class="data-table compact">'
            "<thead><tr>"
            "<th>Run Label</th><th>Timestamp (UTC)</th><th>Gate</th>"
            '<th class="num">Vulkan Boot</th><th class="num">50-Op Patch</th>'
            '<th class="num">Capture 1280×720</th><th class="num">Peak RSS</th>'
            '<th class="num">Trace Events</th>'
            "</tr></thead>"
            f'<tbody>{"".join(h_rows)}</tbody></table></div></details>'
        )

    return f"""
<section id="view-executive" class="view-section">
  <div class="hero-header">
    <div class="hero-title-group">
      <div class="eyebrow">OBSCURA HEADLESS AUTHORING ENGINE · DEPLOY GATE OBSERVATORY</div>
      <h1>{esc(label)} <span class="gate-badge gate-{s_cls}">{esc(status)}</span></h1>
      <div class="meta-strip">
        <span><strong>Timestamp:</strong> <span class="mono">{esc(ts)}</span></span>
        <span><strong>Git SHA:</strong> <span class="mono">{esc(git_sha)}</span></span>
        <span><strong>Host:</strong> {esc(host.get("os") or "Unknown")} · {safe_int(host.get("cpu_count"), 0)} CPUs · {esc(host.get("gpu_adapter") or "N/A")}</span>
        <span><strong>Schema:</strong> v{esc(schema_ver)}</span>
        <span><strong>Binary Version:</strong> {esc(binary.get("version") or "—")}</span>
      </div>
    </div>
    <div class="gate-summary-box">
      <div class="gs-item"><span class="gs-num c-pass">{passed}/{checked}</span><span class="gs-lbl">Metrics Passed</span></div>
      <div class="gs-item"><span class="gs-num {'c-warn' if warnings_cnt else 'muted'}">{warnings_cnt}</span><span class="gs-lbl">Warnings</span></div>
      <div class="gs-item"><span class="gs-num {'c-fail' if reg_cnt else 'c-pass'}">{reg_cnt}</span><span class="gs-lbl">Regressions</span></div>
    </div>
  </div>

  <div class="kpi-grid">
    <div class="kpi-card">
      <div class="kpi-label">Binary Footprint &amp; Digest</div>
      <div class="kpi-val">{bin_mb:.1f} <span class="kpi-unit">MB</span></div>
      <div class="kpi-sub mono">
        <span title="{esc(bin_sha)}">SHA256: {esc(bin_sha_short)}</span>
        <button type="button" class="copy-btn" data-copy="{esc(bin_sha)}" title="Copy full SHA-256">Copy</button>
      </div>
    </div>

    <div class="kpi-card kpi-{'pass' if gui_gate_ok else 'fail'}">
      <div class="kpi-label">Zero-GUI Symbol Gate</div>
      <div class="kpi-val">{gui_syms_int} <span class="pill pill-{'pass' if gui_gate_ok else 'fail'}">{'PASS' if gui_gate_ok else 'FAIL'}</span></div>
      <div class="kpi-sub">Forbidden Editor/GUI symbols (SLO: 0)</div>
    </div>

    <div class="kpi-card kpi-{'pass' if leak_gate_ok else 'fail'}">
      <div class="kpi-label">ObjectDB Leak Gate</div>
      <div class="kpi-val">{obj_leaks} <span class="pill pill-{'pass' if leak_gate_ok else 'fail'}">{'CLEAN' if leak_gate_ok else 'LEAK'}</span></div>
      <div class="kpi-sub">Exit leak count across suites (SLO: 0)</div>
    </div>

    <div class="kpi-card kpi-{'pass' if boot_ok else 'fail'}">
      <div class="kpi-label">Warm Boot (Dummy / Vulkan)</div>
      <div class="kpi-val">
        {esc(fmt_num(boot_dummy, 'ms') if boot_dummy is not None else '—')}<span class="kpi-unit">ms</span>
        <span class="muted">/</span>
        {esc(fmt_num(boot_vulkan, 'ms') if boot_vulkan is not None else '—')}<span class="kpi-unit">ms</span>
      </div>
      <div class="kpi-sub">SLO: Dummy &lt;{boot_dummy_slo:.0f} ms · Vulkan &lt;{boot_vulkan_slo:.0f} ms</div>
    </div>

    <div class="kpi-card">
      <div class="kpi-label">Peak Process RSS</div>
      <div class="kpi-val">{esc(f'{peak_rss_mb:.1f}' if peak_rss_mb is not None and peak_rss_mb > 0 else '—')} <span class="kpi-unit">MB</span></div>
      <div class="kpi-sub">Godot static peak: {esc(fmt_mb(mem.get('static_max_bytes') or mem.get('static_bytes') or 0))}</div>
    </div>
  </div>

  {ab_html}
  {alerts_html}
  {hist_strip}
</section>
"""


# ---------------------------------------------------------------------------
# Curated Section: P0–P8 Delivered Optimization Matrix
# ---------------------------------------------------------------------------

def render_view_p0_p8_matrix(
    report: Dict[str, Any],
    prev_run: Optional[Dict[str, Any]],
    first_run: Optional[Dict[str, Any]],
) -> str:
    metrics = report.get("metrics") or {}
    prev_metrics = (prev_run or {}).get("metrics") or {}
    first_metrics = (first_run or {}).get("metrics") or {}
    daemon = report.get("daemon_telemetry") or {}
    cap = report.get("capture_breakdown") or {}

    def _m_summary(key: str) -> Tuple[Optional[float], Optional[float], Optional[float], str, str]:
        m = metrics.get(key)
        cv = metric_val(m)
        pv = metric_val(prev_metrics.get(key))
        fv = metric_val(first_metrics.get(key)) if first_run else pv
        unit = str((m or {}).get("unit") or "ms")
        st = str((m or {}).get("status") or ("PASS" if cv is not None else "N/A")).upper()
        return cv, delta_pct(cv, pv), delta_pct(cv, fv), unit, st

    # Build P0-P8 rows mapped directly to live observed metrics
    trace_events = safe_int(daemon.get("trace_exported_events"), 0)
    substage_on = _capture_has_substage(cap)

    specs = [
        (
            "P0",
            "Shared AuxiliaryPassGuard, 1-Frame Settled Aux & 4-Way Parallel Fast PNG",
            "sim_capture_1280x720_4buf_ms",
            "sim_capture_640x480_4buf_ms",
            "Sub-stage GPU+PNG attribution active" if substage_on else "4-buffer Vulkan capture",
        ),
        (
            "P1",
            "CoW ProjectSettings Undo & Disk-Backed >256 KiB Transaction Staging",
            "atomic_rollback_ms",
            "peak_rss_mb",
            "64 KiB chunked I/O, zero full-file RAM buffer",
        ),
        (
            "P2",
            "Pre-Compiled Schema Validators, Direct UTF-8 JSON Writer & Flat Cells",
            "bulk_tilemap_flat_2000cells_ms",
            "large_payload_tilemap_2000cells_ms",
            "Zero-alloc validation + streaming UTF-8",
        ),
        (
            "P3",
            "Incremental Reverse-Dependency Graph Index (FileSystemService)",
            "fs_owners_120files_ms",
            None,
            "O(1) warm fs.owners / reverse-dep lookup",
        ),
        (
            "P4",
            "Hardware GPU Timestamps & Chrome Trace / Perfetto Export",
            "__TRACE__",
            None,
            "Ready for ui.perfetto.dev & chrome://tracing" if trace_events > 0 else "Trace export not active",
        ),
        (
            "P5",
            "Warm SubViewport Reuse & Shared Persistent SPIR-V Shader Cache",
            "first_capture_cold_ms",
            "boot_vulkan_ms",
            "Cross-project persistent shader cache",
        ),
        (
            "P6",
            "O(1) system.ping, ClassDB Property Cache & In-Batch Coalesced scene.patch",
            "batch_scene_patch_50ops_ms",
            "ping_tcp_socket_p50_ms",
            "Deferred single save + O(1) ping/ClassDB",
        ),
        (
            "P7",
            "Scanline Union-Find Autoslice, 2-Pass Atlas Merge & Flat Bulk Cells",
            "tileset_autoslice_merge_ms",
            "bulk_tilemap_flat_2000cells_ms",
            "O(W·H) connected components + 1-alloc merge",
        ),
        (
            "P8",
            "Coalesced uid_cache.bin, Parallel Pre-Hashing & Bulk MultiMesh Buffer",
            "authoring_pipeline_ms",
            None,
            "Batch UID flush + WorkerThreadPool SHA-256",
        ),
    ]

    rows: List[str] = []
    verified_count = 0
    for pid, title, primary_key, secondary_key, note in specs:
        if primary_key == "__TRACE__":
            is_ok = trace_events > 0
            if is_ok:
                verified_count += 1
            st = "PASS" if is_ok else "WARN"
            curr_html = f'<strong class="mono">{trace_events:,}</strong> <span class="unit">events</span>'
            metric_html = '<span class="mono">daemon_telemetry.trace_exported_events</span>'
            step_html = '<span class="muted">—</span>'
            cum_html = '<span class="delta-good mono">NEW (P4)</span>' if is_ok else '<span class="muted">—</span>'
        else:
            cv, s_pct, c_pct, unit, st = _m_summary(primary_key)
            # Fall back to secondary metric if primary absent (e.g. pre-P8 run)
            used_key = primary_key
            if cv is None and secondary_key:
                cv, s_pct, c_pct, unit, st = _m_summary(secondary_key)
                used_key = secondary_key

            if cv is not None and st == "PASS":
                verified_count += 1

            sec_chip = ""
            if secondary_key and secondary_key != used_key:
                scv, ss_pct, sc_pct, sunit, _ = _m_summary(secondary_key)
                if scv is not None:
                    sc_txt = f" ({fmt_pct_delta(sc_pct)} cum)" if sc_pct is not None else ""
                    sec_chip = (
                        f'<div class="p-sub mono muted">+ {esc(secondary_key)}: '
                        f'{esc(fmt_num(scv, sunit))} {esc(sunit)}{esc(sc_txt)}</div>'
                    )

            metric_html = f'<div class="mono">{esc(used_key)}</div>{sec_chip}'
            curr_html = (
                f'<strong class="mono">{esc(fmt_num(cv, unit))}</strong> <span class="unit">{esc(unit)}</span>'
                if cv is not None
                else '<span class="muted">Not measured</span>'
            )
            step_html = (
                f'<span class="mono {delta_class(s_pct, False)}">{esc(fmt_pct_delta(s_pct))}</span>'
                if s_pct is not None
                else ('<span class="pill-mini">NEW</span>' if cv is not None and prev_run is not None else '<span class="muted">—</span>')
            )
            cum_html = (
                f'<span class="mono {delta_class(c_pct, False)}">{esc(fmt_pct_delta(c_pct))}</span>'
                if c_pct is not None
                else ('<span class="pill-mini">NEW</span>' if cv is not None and first_run is not None else '<span class="muted">—</span>')
            )

        rows.append(
            f"<tr>"
            f'<td><span class="p-badge">{esc(pid)}</span></td>'
            f'<td><div class="strong">{esc(title)}</div><div class="p-note">{esc(note)}</div></td>'
            f"<td>{metric_html}</td>"
            f'<td class="num">{curr_html}</td>'
            f'<td class="num">{step_html}</td>'
            f'<td class="num">{cum_html}</td>'
            f'<td><span class="pill pill-{status_class(st)}">{esc(st)}</span></td>'
            f"</tr>"
        )

    return f"""
<section id="view-p0-p8" class="view-section">
  <div class="section-head">
    <div>
      <h2>P0–P8 Delivered Optimization Matrix</h2>
      <p class="section-sub">Direct mapping from every P0–P8 engineering optimization to live benchmarked latency, cumulative speedup, and gate status.</p>
    </div>
    <div>
      <span class="pill pill-{'pass' if verified_count >= 7 else ('warn' if verified_count >= 4 else 'muted')}">{verified_count}/9 LIVE VERIFIED</span>
    </div>
  </div>

  <div class="card table-card">
    <div class="table-wrap">
      <table class="data-table compact">
        <thead>
          <tr>
            <th>ID</th>
            <th>Delivered Optimization</th>
            <th>Observed Metric(s)</th>
            <th class="num">Current</th>
            <th class="num">Step &Delta; (Prev)</th>
            <th class="num">Cum &Delta; (First)</th>
            <th>Gate</th>
          </tr>
        </thead>
        <tbody>{"".join(rows)}</tbody>
      </table>
    </div>
  </div>
</section>
"""


# ---------------------------------------------------------------------------
# View 2: Metric Budget & Deploy Trend Matrix
# ---------------------------------------------------------------------------

def render_view_2_metrics(
    report: Dict[str, Any],
    prev_run: Optional[Dict[str, Any]],
    first_run: Optional[Dict[str, Any]],
    history: Sequence[Dict[str, Any]],
) -> str:
    metrics = report.get("metrics") or {}
    prev_metrics = (prev_run or {}).get("metrics") or {}
    first_metrics = (first_run or {}).get("metrics") or {}

    cat_order = {"Boot": 0, "Protocol": 1, "Authoring": 2, "Sim & GPU": 3, "Export": 4, "Hygiene": 5, "Other": 6}
    sorted_names = sorted(metrics.keys(), key=lambda k: (cat_order.get(categorize_metric(k), 9), k))

    categories_present = sorted({categorize_metric(k) for k in sorted_names}, key=lambda c: cat_order.get(c, 9))
    filter_buttons = [
        '<button type="button" class="filter-chip active" data-cat="ALL">All</button>',
        '<button type="button" class="filter-chip" data-cat="ALERT">Warnings / Fails</button>',
    ] + [
        f'<button type="button" class="filter-chip" data-cat="{esc(c)}">{esc(c)}</button>'
        for c in categories_present
    ]

    rows_html: List[str] = []
    for name in sorted_names:
        m = metrics.get(name) or {}
        if not isinstance(m, dict):
            continue
        cat = categorize_metric(name)
        unit = str(m.get("unit") or "")
        hb = metric_is_higher_better(name, unit)
        p50 = metric_val(m)
        p95 = safe_float(m.get("p95")) if m.get("p95") is not None else None
        m_min = safe_float(m.get("min")) if m.get("min") is not None else None
        slo_max = safe_float(m.get("slo_max")) if m.get("slo_max") is not None else None
        baseline = safe_float(m.get("baseline")) if m.get("baseline") is not None else None
        base_delta = (
            safe_float(m.get("delta_pct"))
            if m.get("delta_pct") is not None
            else delta_pct(p50, baseline)
        )
        prev_v = metric_val(prev_metrics.get(name))
        prev_delta = delta_pct(p50, prev_v)
        first_v = metric_val(first_metrics.get(name)) if first_run else prev_v
        cum_delta = delta_pct(p50, first_v)
        st = str(m.get("status") or "PASS").upper()
        st_cls = status_class(st)

        # SLO Utilization Bar
        if slo_max is not None and slo_max > 0 and p50 is not None:
            util_pct = (p50 / slo_max) * 100.0
            bar_w = min(max(util_pct, 0.0), 100.0)
            bar_cls = "util-pass" if util_pct < 75.0 else ("util-warn" if util_pct <= 95.0 else "util-fail")
            slo_bar_html = (
                f'<div class="util-wrap" title="{util_pct:.1f}% of SLO budget ({fmt_num(slo_max, unit)} {unit})">'
                f'<div class="util-track"><div class="util-fill {bar_cls}" style="width:{bar_w:.1f}%"></div></div>'
                f'<span class="util-txt mono">{util_pct:.0f}%</span></div>'
            )
        elif slo_max == 0 and p50 is not None:
            is_zero = abs(p50) < 1e-9
            slo_bar_html = (
                f'<span class="mono {"c-pass" if is_zero else "c-fail"}">'
                f'{"0 / 0 (OK)" if is_zero else f"{fmt_num(p50, unit)} &gt; 0"}</span>'
            )
        else:
            slo_bar_html = '<span class="muted">—</span>'

        hist_pts: List[Tuple[str, Optional[float]]] = []
        for idx, hrun in enumerate(history):
            hlbl = str(hrun.get("label") or f"run-{idx+1}")
            hm = (hrun.get("metrics") or {}).get(name)
            hist_pts.append((hlbl, metric_val(hm)))
        spark = svg_sparkline(hist_pts, unit, slo_max=slo_max)

        rows_html.append(
            f'<tr class="metric-row" data-cat="{esc(cat)}" data-status="{esc(st)}" data-name="{esc(name.lower())}">'
            f'<td><div class="metric-name mono">{esc(name)}</div>'
            f'<span class="cat-tag cat-{esc(cat.lower().replace(" & ", "-").replace(" ", "-"))}">{esc(cat)}</span></td>'
            f'<td class="mono num strong">{esc(fmt_num(p50, unit))} <span class="unit">{esc(unit)}</span></td>'
            f'<td class="mono num">{esc(fmt_num(p95, unit))}</td>'
            f'<td class="mono num muted">{esc(fmt_num(m_min, unit))}</td>'
            f'<td class="mono num">{esc(fmt_num(slo_max, unit))} <span class="unit">{esc(unit) if slo_max is not None else ""}</span></td>'
            f"<td>{slo_bar_html}</td>"
            f'<td class="mono num {delta_class(base_delta, hb)}">{esc(fmt_pct_delta(base_delta))}</td>'
            f'<td class="mono num {delta_class(prev_delta, hb)}">{esc(fmt_pct_delta(prev_delta))}</td>'
            f'<td class="mono num {delta_class(cum_delta, hb)}">{esc(fmt_pct_delta(cum_delta))}</td>'
            f'<td><span class="pill pill-{st_cls}">{esc(st)}</span></td>'
            f'<td class="spark-cell">{spark}</td>'
            f"</tr>"
        )

    body_html = (
        "".join(rows_html)
        if rows_html
        else '<tr><td colspan="11" class="muted center">No benchmark metrics present in report.</td></tr>'
    )

    return f"""
<section id="view-metrics" class="view-section">
  <div class="section-head">
    <div>
      <h2>2. Metric Budget &amp; Deploy Trend Matrix</h2>
      <p class="section-sub">SLO budget utilization, baseline variance, step &amp; cumulative multi-wave deltas, and inline SVG sparklines.</p>
    </div>
    <div class="controls-bar">
      <div class="filter-group" id="metric-filters">{"".join(filter_buttons)}</div>
      <input type="search" id="metric-search" class="search-input" placeholder="Filter metrics…" aria-label="Filter metrics">
    </div>
  </div>

  <div class="card table-card">
    <div class="table-wrap">
      <table class="data-table" id="metrics-table">
        <thead>
          <tr>
            <th>Metric</th>
            <th class="num">p50</th>
            <th class="num">p95</th>
            <th class="num">min</th>
            <th class="num">SLO Max</th>
            <th>SLO Utilization</th>
            <th class="num">&Delta; Baseline</th>
            <th class="num">&Delta; Prev</th>
            <th class="num">&Delta; Cum</th>
            <th>Status</th>
            <th>History Trend ({len(history)} run{"s" if len(history) != 1 else ""})</th>
          </tr>
        </thead>
        <tbody>{body_html}</tbody>
      </table>
    </div>
  </div>
</section>
"""


# ---------------------------------------------------------------------------
# View 3: Daemon RPC & Command Latency Explorer
# ---------------------------------------------------------------------------

def render_view_3_daemon(
    report: Dict[str, Any],
    prev_run: Optional[Dict[str, Any]],
) -> str:
    daemon = report.get("daemon_telemetry") or {}
    metrics = report.get("metrics") or {}
    prev_metrics = (prev_run or {}).get("metrics") or {}

    reqs = safe_int(daemon.get("requests_total"), 0)
    ops = safe_int(daemon.get("ops_total"), 0)
    errs = safe_int(daemon.get("errors_total"), 0)
    rollbacks = safe_int(daemon.get("rollbacks_total"), 0)
    trace_events = safe_int(daemon.get("trace_exported_events"), 0)

    parse_u = safe_float(daemon.get("parse_usec_total"), 0.0)
    exec_u = safe_float(daemon.get("exec_usec_total"), 0.0)
    ser_u = safe_float(daemon.get("serialize_usec_total"), 0.0)
    rb_u = safe_float(daemon.get("rollback_usec_total"), 0.0)
    total_pipe_u = parse_u + exec_u + ser_u + rb_u

    pipe_segments = [
        ("Parse", parse_u, "#38bdf8"),
        ("Execute", exec_u, "#10b981"),
        ("Serialize", ser_u, "#a78bfa"),
        ("Rollback", rb_u, "#f43f5e"),
    ]
    pipe_svg = svg_stacked_bar(pipe_segments, total_val=total_pipe_u, width=620, height=28, unit_fmt=fmt_usec, salt="pipe")

    transport_defs = [
        ("NDJSON stdio (p50)", "ping_stdio_ndjson_p50_ms", "#38bdf8"),
        ("Content-Length stdio (p50)", "ping_stdio_content_length_p50_ms", "#818cf8"),
        ("Warm TCP Socket (p50)", "ping_tcp_socket_p50_ms", "#10b981"),
        ("Warm TCP Socket (p95)", "ping_tcp_socket_p95_ms", "#f59e0b"),
    ]
    transport_items: List[Dict[str, Any]] = []
    for lbl, mkey, col in transport_defs:
        cv = metric_val(metrics.get(mkey))
        pv = metric_val(prev_metrics.get(mkey))
        if cv is None and pv is None:
            continue
        pct = delta_pct(cv, pv)
        val_txt = f"{fmt_num(cv, 'ms')} ms" if cv is not None else "—"
        if pct is not None:
            val_txt += f" ({fmt_pct_delta(pct)})"
        tip = f"{lbl}: {fmt_num(cv, 'ms')} ms" + (f" | prev: {fmt_num(pv, 'ms')} ms" if pv is not None else "")
        transport_items.append(
            {
                "label": lbl,
                "primary": cv or 0.0,
                "secondary": pv,
                "color": col,
                "value_text": val_txt,
                "tooltip": tip,
            }
        )
    transport_svg = svg_horizontal_bars(
        transport_items,
        width=620,
        row_h=30,
        label_w=195,
        val_w=135,
        secondary_color="#94a3b8",
        empty_msg="No transport microbenchmark metrics in report",
    )

    by_cmd_raw = daemon.get("by_command")
    cmd_rows: List[Dict[str, Any]] = []
    if isinstance(by_cmd_raw, dict):
        for cmd_name, stats in by_cmd_raw.items():
            if not isinstance(stats, dict):
                continue
            cnt = safe_int(stats.get("count"), 0)
            c_err = safe_int(stats.get("errors"), 0)
            p50_u = safe_float(stats.get("p50_usec"), 0.0)
            p95_u = safe_float(stats.get("p95_usec"), p50_u)
            max_u = safe_float(stats.get("max_usec"), p95_u)
            avg_u = safe_float(stats.get("avg_usec"), (safe_float(stats.get("total_usec"), 0.0) / cnt) if cnt > 0 else p50_u)
            tot_u = safe_float(stats.get("total_usec"), avg_u * cnt)
            cmd_rows.append(
                {
                    "command": str(cmd_name),
                    "count": cnt,
                    "errors": c_err,
                    "p50_usec": p50_u,
                    "p95_usec": p95_u,
                    "max_usec": max_u,
                    "avg_usec": avg_u,
                    "total_usec": tot_u,
                }
            )

    cmd_rows.sort(key=lambda r: (r["p95_usec"], r["avg_usec"], r["count"]), reverse=True)
    top10_items = [
        {
            "label": r["command"],
            "primary": r["p50_usec"],
            "secondary": r["p95_usec"],
            "color": "#38bdf8",
            "value_text": f"p50 {fmt_usec(r['p50_usec'])} · p95 {fmt_usec(r['p95_usec'])}",
            "tooltip": (
                f"{r['command']} | count={r['count']} errors={r['errors']} "
                f"p50={r['p50_usec']:.1f}µs p95={r['p95_usec']:.1f}µs max={r['max_usec']:.1f}µs"
            ),
        }
        for r in cmd_rows[:10]
    ]
    top10_svg = svg_horizontal_bars(
        top10_items,
        width=660,
        row_h=28,
        label_w=215,
        val_w=175,
        primary_color="#38bdf8",
        secondary_color="#f59e0b",
        empty_msg="No per-command RPC stats (pre-opt binary or daemon stats empty)",
    )

    table_trs = []
    for r in cmd_rows:
        err_cls = "c-fail" if r["errors"] > 0 else "muted"
        table_trs.append(
            f'<tr data-cmd="{esc(r["command"].lower())}">'
            f'<td class="mono strong">{esc(r["command"])}</td>'
            f'<td class="mono num" data-sort="{r["count"]}">{r["count"]:,}</td>'
            f'<td class="mono num {err_cls}" data-sort="{r["errors"]}">{r["errors"]:,}</td>'
            f'<td class="mono num" data-sort="{r["p50_usec"]:.3f}">{r["p50_usec"]:,.1f}</td>'
            f'<td class="mono num c-warn-soft" data-sort="{r["p95_usec"]:.3f}">{r["p95_usec"]:,.1f}</td>'
            f'<td class="mono num" data-sort="{r["max_usec"]:.3f}">{r["max_usec"]:,.1f}</td>'
            f'<td class="mono num" data-sort="{r["avg_usec"]:.3f}">{r["avg_usec"]:,.1f}</td>'
            f'<td class="mono num muted" data-sort="{r["total_usec"]:.3f}">{fmt_ms_from_usec(r["total_usec"])}</td>'
            f"</tr>"
        )
    if not table_trs:
        table_trs.append(
            '<tr><td colspan="8" class="muted center">'
            "No native per-command RPC telemetry in this report (expected on pre-optimization binaries prior to AuthoringDaemon profiler)."
            "</td></tr>"
        )

    avg_op_u = (total_pipe_u / ops) if ops > 0 else 0.0

    return f"""
<section id="view-daemon" class="view-section">
  <div class="section-head">
    <div>
      <h2>3. Daemon RPC &amp; Command Latency Explorer</h2>
      <p class="section-sub">In-process daemon framing overhead, transport round-trip comparison, and per-command latency distribution.</p>
    </div>
  </div>

  <div class="two-col">
    <div class="card">
      <div class="card-title">Pipeline Overhead Breakdown (Parse / Exec / Serialize / Rollback)</div>
      <div class="mini-kpi-row">
        <div><span class="muted">Requests</span><strong class="mono">{reqs:,}</strong></div>
        <div><span class="muted">Ops</span><strong class="mono">{ops:,}</strong></div>
        <div><span class="muted">Errors</span><strong class="mono {'c-fail' if errs else ''}">{errs:,}</strong></div>
        <div><span class="muted">Rollbacks</span><strong class="mono">{rollbacks:,}</strong></div>
        <div><span class="muted">Avg / Op</span><strong class="mono">{esc(fmt_usec(avg_op_u))}</strong></div>
        <div><span class="muted">Trace Events</span><strong class="mono {'c-pass' if trace_events > 0 else 'muted'}">{trace_events:,}</strong></div>
      </div>
      {pipe_svg}
      <div class="legend-row">
        <span><i class="dot" style="background:#38bdf8"></i>Parse: <strong class="mono">{esc(fmt_usec(parse_u))}</strong></span>
        <span><i class="dot" style="background:#10b981"></i>Exec: <strong class="mono">{esc(fmt_usec(exec_u))}</strong></span>
        <span><i class="dot" style="background:#a78bfa"></i>Serialize: <strong class="mono">{esc(fmt_usec(ser_u))}</strong></span>
        <span><i class="dot" style="background:#f43f5e"></i>Rollback: <strong class="mono">{esc(fmt_usec(rb_u))}</strong></span>
      </div>
    </div>

    <div class="card">
      <div class="card-title">
        Transport Latency Comparison (NDJSON vs Content-Length vs Warm TCP Socket)
        <span class="legend-inline"><i class="dot" style="background:#94a3b8"></i>Prev run marker</span>
      </div>
      {transport_svg}
    </div>
  </div>

  <div class="card">
    <div class="card-title">
      Top-10 Slowest Daemon Commands (p50 solid bar · p95 amber marker)
      <span class="legend-inline">
        <i class="dot" style="background:#38bdf8"></i>p50
        <i class="dot" style="background:#f59e0b"></i>p95
      </span>
    </div>
    {top10_svg}
  </div>

  <div class="card table-card">
    <div class="table-toolbar">
      <div class="card-title" style="margin:0">All Profiled Commands ({len(cmd_rows)}) — Click headers to sort</div>
      <input type="search" id="cmd-search" class="search-input" placeholder="Search commands (e.g. sim., scene.)…" aria-label="Search commands">
    </div>
    <div class="table-wrap">
      <table class="data-table sortable" id="cmd-table">
        <thead>
          <tr>
            <th data-col="0" data-type="str">Command <span class="sort-ind"></span></th>
            <th class="num" data-col="1" data-type="num">Count <span class="sort-ind"></span></th>
            <th class="num" data-col="2" data-type="num">Errors <span class="sort-ind"></span></th>
            <th class="num" data-col="3" data-type="num">p50 (µs) <span class="sort-ind"></span></th>
            <th class="num sorted-desc" data-col="4" data-type="num">p95 (µs) <span class="sort-ind">▼</span></th>
            <th class="num" data-col="5" data-type="num">Max (µs) <span class="sort-ind"></span></th>
            <th class="num" data-col="6" data-type="num">Avg (µs) <span class="sort-ind"></span></th>
            <th class="num" data-col="7" data-type="num">Total <span class="sort-ind"></span></th>
          </tr>
        </thead>
        <tbody>{"".join(table_trs)}</tbody>
      </table>
    </div>
  </div>
</section>
"""


# ---------------------------------------------------------------------------
# View 4: Simulation & Multi-Buffer GPU Capture Breakdown (+ P0/P4 Sub-Stage)
# ---------------------------------------------------------------------------

def render_view_4_capture(
    report: Dict[str, Any],
    prev_run: Optional[Dict[str, Any]],
    first_run: Optional[Dict[str, Any]],
) -> str:
    cap = report.get("capture_breakdown") or {}
    prev_cap = (prev_run or {}).get("capture_breakdown") or {}
    metrics = report.get("metrics") or {}
    prev_metrics = (prev_run or {}).get("metrics") or {}
    first_metrics = (first_run or {}).get("metrics") or {}

    ordered_res = [r for r in ("640x480", "1280x720") if r in cap] + [
        r for r in cap.keys() if r not in ("640x480", "1280x720")
    ]
    if not ordered_res:
        ordered_res = ["640x480", "1280x720"]

    pass_defs = [
        ("physics_usec", None, "Physics", "#38bdf8"),
        ("rgb_usec", "rgb", "RGB Pass", "#10b981"),
        ("depth_usec", "depth", "Depth Pass", "#a78bfa"),
        ("normal_usec", "normal", "Normal Pass", "#f59e0b"),
        ("node_id_mask_usec", "node_id_mask", "Node ID Mask", "#f43f5e"),
    ]

    res_cards: List[str] = []
    for res_key in ordered_res:
        rd = cap.get(res_key) if isinstance(cap.get(res_key), dict) else {}
        vals = [(label, safe_float(rd.get(k), 0.0), color) for k, _, label, color in pass_defs]
        sum_passes = sum(v for _, v, _ in vals)
        total_u = safe_float(rd.get("total_usec"), sum_passes)
        metric_key = f"sim_capture_{res_key}_4buf_ms"
        wall_ms = metric_val(metrics.get(metric_key))
        prev_wall_ms = metric_val(prev_metrics.get(metric_key))
        first_wall_ms = metric_val(first_metrics.get(metric_key)) if first_run else prev_wall_ms

        other_u = max(0.0, total_u - sum_passes)
        segs = list(vals)
        if other_u > 100.0:
            segs.append(("Overhead / Sync", other_u, "#64748b"))

        has_breakdown = sum_passes > 0.0
        stacked = svg_stacked_bar(
            segs,
            total_val=max(total_u, sum_passes),
            width=640,
            height=30,
            unit_fmt=fmt_ms_from_usec,
            salt=f"cap_{res_key}",
        )

        # Sub-stage attribution (P0/P4): <pass>_gpu_readback_usec, <pass>_encode_usec, <pass>_stats_usec
        tot_gpu_rb = 0.0
        tot_encode = 0.0
        tot_stats = 0.0
        pass_substages: Dict[str, Tuple[float, float, float]] = {}
        for _, pfx, _, _ in pass_defs:
            if not pfx:
                continue
            g = safe_float(rd.get(f"{pfx}_gpu_readback_usec"), 0.0)
            e = safe_float(rd.get(f"{pfx}_encode_usec"), 0.0)
            s = safe_float(rd.get(f"{pfx}_stats_usec"), 0.0)
            if g > 0.0 or e > 0.0 or s > 0.0:
                pass_substages[pfx] = (g, e, s)
                tot_gpu_rb += g
                tot_encode += e
                tot_stats += s

        has_substage = (tot_gpu_rb + tot_encode + tot_stats) > 0.0
        substage_html = ""
        if has_substage:
            sub_segs = [
                ("GPU + Readback", tot_gpu_rb, "#38bdf8"),
                ("Parallel Fast PNG Encode", tot_encode, "#10b981"),
                ("Scanline Stats", tot_stats, "#a78bfa"),
            ]
            sub_bar = svg_stacked_bar(
                sub_segs,
                total_val=tot_gpu_rb + tot_encode + tot_stats,
                width=640,
                height=22,
                unit_fmt=fmt_ms_from_usec,
                salt=f"sub_{res_key}",
            )
            substage_html = (
                '<div class="substage-box">'
                '<div class="substage-title">P0/P4 Sub-Stage Attribution (4-Pass Aggregate)</div>'
                f"{sub_bar}"
                '<div class="legend-row" style="margin-top:6px">'
                f'<span><i class="dot" style="background:#38bdf8"></i>GPU+Readback: <strong class="mono">{esc(fmt_ms_from_usec(tot_gpu_rb))}</strong></span>'
                f'<span><i class="dot" style="background:#10b981"></i>Parallel PNG Encode: <strong class="mono">{esc(fmt_ms_from_usec(tot_encode))}</strong></span>'
                f'<span><i class="dot" style="background:#a78bfa"></i>Scanline Stats: <strong class="mono">{esc(fmt_ms_from_usec(tot_stats))}</strong></span>'
                "</div></div>"
            )

        # Delta vs prev & cumulative
        prev_rd = prev_cap.get(res_key) if isinstance(prev_cap.get(res_key), dict) else {}
        prev_tot_u = safe_float(prev_rd.get("total_usec"), 0.0)
        d_step = delta_pct(wall_ms, prev_wall_ms)
        if d_step is None and total_u > 0 and prev_tot_u > 0:
            d_step = delta_pct(total_u, prev_tot_u)
        d_cum = delta_pct(wall_ms, first_wall_ms) if (first_run and prev_run and _run_identity(first_run) != _run_identity(prev_run)) else None

        delta_badges = []
        if d_step is not None:
            delta_badges.append(f'<span class="pill-delta {delta_class(d_step, False)}">{esc(fmt_pct_delta(d_step))} prev</span>')
        if d_cum is not None:
            delta_badges.append(f'<span class="pill-delta {delta_class(d_cum, False)}">{esc(fmt_pct_delta(d_cum))} cum</span>')

        denom = max(total_u, sum_passes, 1.0)
        pass_rows = []
        for k, pfx, label, color in pass_defs:
            v = safe_float(rd.get(k), 0.0)
            pct = (v / denom) * 100.0 if has_breakdown else 0.0
            sub_cell = '<span class="muted">—</span>'
            if pfx and pfx in pass_substages:
                g, e, s = pass_substages[pfx]
                sub_cell = (
                    '<div class="sub-pills">'
                    f'<span class="sp sp-gpu">GPU {esc(fmt_ms_from_usec(g))}</span>'
                    f'<span class="sp sp-png">PNG {esc(fmt_ms_from_usec(e))}</span>'
                    f'<span class="sp sp-st">Stats {esc(fmt_ms_from_usec(s))}</span>'
                    "</div>"
                )
            pass_rows.append(
                f"<tr>"
                f'<td><i class="dot" style="background:{color}"></i>{esc(label)}</td>'
                f'<td class="mono num">{esc(fmt_ms_from_usec(v))}</td>'
                f'<td class="mono num muted">{pct:.1f}%</td>'
                + (f"<td>{sub_cell}</td>" if has_substage else "")
                + "</tr>"
            )
        if other_u > 100.0:
            pass_rows.append(
                f"<tr>"
                f'<td><i class="dot" style="background:#64748b"></i>Overhead / Sync</td>'
                f'<td class="mono num">{esc(fmt_ms_from_usec(other_u))}</td>'
                f'<td class="mono num muted">{(other_u / denom) * 100.0:.1f}%</td>'
                + ("<td><span class='muted'>—</span></td>" if has_substage else "")
                + "</tr>"
            )

        headline_ms = (
            f"{wall_ms:.2f} ms (wall)"
            if wall_ms is not None
            else (fmt_ms_from_usec(total_u) if total_u > 0 else "Skipped / N/A")
        )
        note_html = ""
        if not has_breakdown:
            note_html = (
                '<div class="inline-note">Per-pass GPU sub-timings are 0 µs '
                "(pre-optimization binary or <code>dummy-only</code> capture skip).</div>"
            )

        sub_hdr = "<th>Sub-Stage (GPU / PNG / Stats)</th>" if has_substage else ""
        res_cards.append(
            f'<div class="card">'
            f'<div class="card-title-row">'
            f'<span class="card-title" style="margin:0">4-Buffer Capture @ {esc(res_key)}</span>'
            f'<div><strong class="mono">{esc(headline_ms)}</strong> {" ".join(delta_badges)}</div>'
            f"</div>"
            f"{stacked}"
            f"{substage_html}"
            f"{note_html}"
            f'<table class="mini-table"><thead><tr><th>Pass</th><th class="num">Time</th><th class="num">Share</th>{sub_hdr}</tr></thead>'
            f'<tbody>{"".join(pass_rows)}</tbody></table>'
            f"</div>"
        )

    # Simulation throughput / effective ticks per second + Cold First Capture (P5)
    step_ms = metric_val(metrics.get("sim_step_240ticks_ms"))
    prev_step_ms = metric_val(prev_metrics.get("sim_step_240ticks_ms"))
    step_delta = delta_pct(step_ms, prev_step_ms)
    cold_ms = metric_val(metrics.get("first_capture_cold_ms"))
    prev_cold_ms = metric_val(prev_metrics.get("first_capture_cold_ms"))
    cold_delta = delta_pct(cold_ms, prev_cold_ms)
    sim_info = report.get("sim") if isinstance(report.get("sim"), dict) else {}

    eff_hz: Optional[float] = None
    usec_per_tick: Optional[float] = None
    if step_ms is not None and step_ms > 0.0:
        eff_hz = 240.0 / (step_ms / 1000.0)
        usec_per_tick = (step_ms * 1000.0) / 240.0
    elif safe_float(sim_info.get("effective_tick_hz"), 0.0) > 0.0:
        eff_hz = safe_float(sim_info.get("effective_tick_hz"))
        usec_per_tick = safe_float(sim_info.get("last_usec_per_tick"), 1_000_000.0 / eff_hz)

    realtime_mult = (eff_hz / 60.0) if eff_hz is not None else None
    sim_hz_txt = f"{eff_hz:,.0f} ticks/s" if eff_hz is not None else "—"
    sim_upt_txt = f"{usec_per_tick:,.1f} µs/tick" if usec_per_tick is not None else "—"
    sim_rt_txt = f"{realtime_mult:,.1f}× 60 Hz real-time" if realtime_mult is not None else "—"
    sim_step_txt = f"{step_ms:.2f} ms" if step_ms is not None else "Skipped (dummy-only)"
    cold_txt = f"{cold_ms:.2f} ms" if cold_ms is not None else "—"

    return f"""
<section id="view-capture" class="view-section">
  <div class="section-head">
    <div>
      <h2>4. Simulation &amp; Multi-Buffer GPU Capture Breakdown</h2>
      <p class="section-sub">Per-pass Vulkan render + readback, P0/P4 sub-stage GPU vs Parallel PNG Encode attribution, cold capture latency, and physics throughput.</p>
    </div>
  </div>

  <div class="sim-strip">
    <div class="kpi-card">
      <div class="kpi-label">Unlocked Physics Step (240 ticks)</div>
      <div class="kpi-val">{esc(sim_step_txt)}</div>
      <div class="kpi-sub">
        {f'<span class="{delta_class(step_delta, False)} mono">{esc(fmt_pct_delta(step_delta))} vs prev</span>' if step_delta is not None else 'Deterministic headless PhysicsServer3D stepping'}
      </div>
    </div>
    <div class="kpi-card">
      <div class="kpi-label">Effective Simulation Throughput</div>
      <div class="kpi-val c-accent">{esc(sim_hz_txt)}</div>
      <div class="kpi-sub">Mean step cost: <span class="mono">{esc(sim_upt_txt)}</span></div>
    </div>
    <div class="kpi-card">
      <div class="kpi-label">Real-Time Headroom</div>
      <div class="kpi-val c-pass">{esc(sim_rt_txt)}</div>
      <div class="kpi-sub">Relative to 60 Hz (16.67 ms/tick) budget</div>
    </div>
    <div class="kpi-card">
      <div class="kpi-label">First Cold Capture 640×480 (P5)</div>
      <div class="kpi-val">{esc(cold_txt)}</div>
      <div class="kpi-sub">
        {f'<span class="{delta_class(cold_delta, False)} mono">{esc(fmt_pct_delta(cold_delta))} vs prev</span>' if cold_delta is not None else 'Persistent SPIR-V shader cache + warm SubViewport'}
      </div>
    </div>
  </div>

  <div class="two-col">
    {"".join(res_cards)}
  </div>
</section>
"""


# ---------------------------------------------------------------------------
# View 5: Memory, VRAM & ObjectDB Hygiene + 5-Pillar Telemetry Scorecard
# ---------------------------------------------------------------------------

def _normalize_top_classes(raw: Any) -> List[Tuple[str, int]]:
    out: List[Tuple[str, int]] = []
    if isinstance(raw, list):
        for entry in raw:
            if isinstance(entry, dict):
                cls_name = str(entry.get("class") or entry.get("name") or "Unknown")
                cnt = safe_int(entry.get("count"), 0)
                out.append((cls_name, cnt))
            elif isinstance(entry, (list, tuple)) and len(entry) >= 2:
                out.append((str(entry[0]), safe_int(entry[1], 0)))
    elif isinstance(raw, dict):
        for k, v in raw.items():
            out.append((str(k), safe_int(v, 0)))
    out.sort(key=lambda t: (-t[1], t[0]))
    return out


def render_view_5_hygiene(
    report: Dict[str, Any],
    prev_run: Optional[Dict[str, Any]],
) -> str:
    mem = report.get("memory_snapshot") or {}
    obj = report.get("objectdb_snapshot") or {}

    rss = safe_float(mem.get("process_rss_bytes"), 0.0)
    peak_rss = safe_float(mem.get("process_peak_rss_bytes"), 0.0)
    static_b = safe_float(mem.get("static_bytes"), 0.0)
    static_max = safe_float(mem.get("static_max_bytes"), 0.0)
    untracked = safe_float(mem.get("untracked_rss_bytes"), max(0.0, (rss if rss > 0 else peak_rss) - static_b))

    video_b = safe_float(mem.get("video_mem_bytes"), 0.0)
    tex_b = safe_float(mem.get("texture_mem_bytes"), 0.0)
    buf_b = safe_float(mem.get("buffer_mem_bytes"), 0.0)
    other_vram = max(0.0, video_b - (tex_b + buf_b))

    mem_items = [
        {"label": "OS Peak Process RSS", "primary": peak_rss, "color": "#f59e0b", "value_text": fmt_mb(peak_rss)},
        {"label": "OS Live Process RSS", "primary": rss, "color": "#38bdf8", "value_text": fmt_mb(rss)},
        {"label": "Untracked OS/Driver Delta", "primary": untracked, "color": "#f43f5e", "value_text": fmt_mb(untracked)},
        {"label": "Godot Static Peak", "primary": static_max, "color": "#a78bfa", "value_text": fmt_mb(static_max)},
        {"label": "Godot Static Current", "primary": static_b, "color": "#10b981", "value_text": fmt_mb(static_b)},
    ]
    mem_svg = svg_horizontal_bars(
        mem_items,
        width=600,
        row_h=30,
        label_w=195,
        val_w=95,
        empty_msg="No memory snapshot recorded",
    )

    vram_segments = [
        ("Textures", tex_b, "#38bdf8"),
        ("Buffers", buf_b, "#a78bfa"),
        ("Other Video", other_vram, "#10b981"),
    ]
    vram_svg = svg_stacked_bar(vram_segments, total_val=max(video_b, tex_b + buf_b), width=600, height=26, unit_fmt=fmt_mb, salt="vram")

    total_objs = safe_int(obj.get("total_objects"), 0)
    node_cnt = safe_int(obj.get("node_count"), 0)
    orphan_cnt = safe_int(obj.get("orphan_node_count"), 0)
    res_cnt = safe_int(obj.get("resource_count"), 0)
    orphan_ok = orphan_cnt == 0

    top_classes = _normalize_top_classes(obj.get("top_classes"))[:12]
    cls_items = [
        {"label": cname, "primary": cnt, "color": "#38bdf8", "value_text": f"{cnt:,}"}
        for cname, cnt in top_classes
    ]
    cls_svg = svg_horizontal_bars(
        cls_items,
        width=600,
        row_h=25,
        label_w=205,
        val_w=75,
        empty_msg="No ObjectDB top_classes snapshot recorded",
    )

    tel = evaluate_telemetry_health(report)
    prev_tel = evaluate_telemetry_health(prev_run) if prev_run else None
    score_badge_cls = status_class(tel["status"])
    tel_delta_txt = ""
    if prev_tel is not None:
        tel_delta_txt = f' <span class="muted">(prev: {prev_tel["score"]}/{prev_tel["total"]})</span>'

    score_cards = []
    for c in tel["checks"]:
        c_cls = status_class(c["status"])
        score_cards.append(
            f'<div class="score-item score-{c_cls}">'
            f'<div class="score-head">'
            f'<span class="score-title">{esc(c["title"])}</span>'
            f'<span class="pill pill-{c_cls}">{esc(c["summary"])}</span>'
            f"</div>"
            f'<div class="score-detail">{esc(c["detail"])}</div>'
            f"</div>"
        )

    untracked_ratio = (
        f"{(untracked / max(rss, peak_rss)) * 100.0:.0f}% of OS RSS"
        if max(rss, peak_rss) > 0 and untracked > 0
        else "Awaiting OS RSS telemetry"
    )

    return f"""
<section id="view-hygiene" class="view-section">
  <div class="section-head">
    <div>
      <h2>5. Memory, VRAM &amp; ObjectDB Hygiene + Telemetry Scorecard</h2>
      <p class="section-sub">OS working set vs Godot allocator delta, Vulkan VRAM utilization, ObjectDB leak audit, and 5-pillar instrumentation coverage.</p>
    </div>
  </div>

  <div class="two-col">
    <div class="card">
      <div class="card-title">OS Process RSS vs Godot Static Allocator</div>
      {mem_svg}
      <div class="inline-note">
        <strong>Untracked Native/Driver Heap Delta:</strong>
        <span class="mono">{esc(fmt_mb(untracked))}</span> ({esc(untracked_ratio)}).
        Captures Vulkan/D3D12 driver heaps, C++ <code>malloc</code>/<code>std::string</code>, and thirdparty allocators (VHACD/xatlas) invisible to <code>Performance::MEMORY_STATIC</code>.
      </div>
      <div class="card-title" style="margin-top:18px">Vulkan / RenderingServer VRAM ({esc(fmt_mb(video_b))} total)</div>
      {vram_svg}
      <div class="legend-row">
        <span><i class="dot" style="background:#38bdf8"></i>Textures: <strong class="mono">{esc(fmt_mb(tex_b))}</strong></span>
        <span><i class="dot" style="background:#a78bfa"></i>Buffers: <strong class="mono">{esc(fmt_mb(buf_b))}</strong></span>
        <span><i class="dot" style="background:#10b981"></i>Other Video: <strong class="mono">{esc(fmt_mb(other_vram))}</strong></span>
      </div>
    </div>

    <div class="card">
      <div class="card-title-row">
        <span class="card-title" style="margin:0">ObjectDB Hygiene &amp; Top Classes</span>
        <span class="pill pill-{'pass' if orphan_ok else 'fail'}">
          {'CLEAN · 0 Orphans' if orphan_ok else f'LEAK · {orphan_cnt} Orphans'}
        </span>
      </div>
      <div class="mini-kpi-row">
        <div><span class="muted">Total Objects</span><strong class="mono">{total_objs:,}</strong></div>
        <div><span class="muted">Nodes</span><strong class="mono">{node_cnt:,}</strong></div>
        <div><span class="muted">Orphan Nodes</span><strong class="mono {'c-pass' if orphan_ok else 'c-fail'}">{orphan_cnt:,}</strong></div>
        <div><span class="muted">Resources</span><strong class="mono">{res_cnt:,}</strong></div>
      </div>
      {cls_svg}
    </div>
  </div>

  <div class="card">
    <div class="card-title-row">
      <span class="card-title" style="margin:0">Telemetry Health Scorecard (Incl. P4 Chrome Trace / Perfetto)</span>
      <div>
        <span class="pill pill-{score_badge_cls}">{tel["score"]}/{tel["total"]} ACTIVE</span>{tel_delta_txt}
      </div>
    </div>
    <div class="score-grid">{"".join(score_cards)}</div>
  </div>
</section>
"""


# ---------------------------------------------------------------------------
# Full HTML5 Document Assembly (Offline CSS + Vanilla JS)
# ---------------------------------------------------------------------------

CSS_STYLES = """
:root {
  --bg: #070b14;
  --surface: #0f172a;
  --surface-2: #162033;
  --border: #1e293b;
  --border-hi: #334155;
  --text: #e2e8f0;
  --muted: #94a3b8;
  --accent: #38bdf8;
  --pass: #10b981;
  --warn: #f59e0b;
  --fail: #f43f5e;
  --violet: #a78bfa;
  --mono: ui-monospace, SFMono-Regular, Menlo, Monaco, Consolas, "Liberation Mono", monospace;
  --sans: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Inter, Helvetica, Arial, sans-serif;
}
* { box-sizing: border-box; }
html { scroll-behavior: smooth; }
body {
  margin: 0;
  background: radial-gradient(circle at top right, #0e1b30 0%, var(--bg) 52%);
  color: var(--text);
  font-family: var(--sans);
  font-size: 14px;
  line-height: 1.5;
  -webkit-font-smoothing: antialiased;
}
code {
  font-family: var(--mono);
  font-size: 12px;
  background: #1e293b;
  padding: 1px 5px;
  border-radius: 4px;
  color: #cbd5e1;
}
.mono { font-family: var(--mono); font-variant-numeric: tabular-nums; }
.num { text-align: right; white-space: nowrap; }
.center { text-align: center; }
.strong { font-weight: 600; color: #f8fafc; }
.muted { color: var(--muted); }
.c-pass { color: var(--pass); }
.c-warn { color: var(--warn); }
.c-warn-soft { color: #fbbf24; }
.c-fail { color: var(--fail); }
.c-accent { color: var(--accent); }

.top-nav {
  position: sticky;
  top: 0;
  z-index: 40;
  background: rgba(7, 11, 20, 0.88);
  backdrop-filter: blur(10px);
  border-bottom: 1px solid var(--border);
  padding: 10px 24px;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 16px;
  flex-wrap: wrap;
}
.brand {
  display: flex;
  align-items: center;
  gap: 10px;
  font-weight: 700;
  letter-spacing: 0.04em;
  font-size: 13px;
  color: #f8fafc;
}
.brand-dot {
  width: 10px;
  height: 10px;
  border-radius: 50%;
  background: var(--accent);
  box-shadow: 0 0 10px var(--accent);
}
.nav-links {
  display: flex;
  gap: 6px;
  flex-wrap: wrap;
}
.nav-links a {
  color: var(--muted);
  text-decoration: none;
  font-size: 12.5px;
  font-weight: 500;
  padding: 5px 10px;
  border-radius: 6px;
  border: 1px solid transparent;
  transition: all 0.15s ease;
}
.nav-links a:hover {
  color: #f8fafc;
  background: var(--surface-2);
  border-color: var(--border-hi);
}

.container {
  max-width: 1460px;
  margin: 0 auto;
  padding: 20px 24px 48px;
}
.view-section {
  margin-bottom: 32px;
  scroll-margin-top: 64px;
}

.hero-header {
  display: flex;
  justify-content: space-between;
  align-items: flex-start;
  gap: 20px;
  flex-wrap: wrap;
  background: linear-gradient(135deg, #0f172a 0%, #111c33 100%);
  border: 1px solid var(--border-hi);
  border-radius: 12px;
  padding: 20px 22px;
  margin-bottom: 16px;
}
.eyebrow {
  font-size: 11px;
  letter-spacing: 0.1em;
  font-weight: 700;
  color: var(--accent);
  margin-bottom: 4px;
}
h1 {
  margin: 0 0 10px;
  font-size: 24px;
  font-weight: 700;
  display: flex;
  align-items: center;
  gap: 12px;
  flex-wrap: wrap;
}
h2 {
  margin: 0 0 4px;
  font-size: 18px;
  font-weight: 700;
  color: #f8fafc;
}
.section-head {
  display: flex;
  justify-content: space-between;
  align-items: flex-end;
  gap: 16px;
  flex-wrap: wrap;
  margin-bottom: 14px;
}
.section-sub {
  margin: 0;
  font-size: 13px;
  color: var(--muted);
}
.meta-strip {
  display: flex;
  flex-wrap: wrap;
  gap: 8px 18px;
  font-size: 12.5px;
  color: var(--muted);
}
.meta-strip strong { color: #cbd5e1; font-weight: 600; }

.gate-badge {
  font-family: var(--mono);
  font-size: 13px;
  font-weight: 800;
  letter-spacing: 0.08em;
  padding: 4px 12px;
  border-radius: 999px;
}
.gate-pass { background: rgba(16, 185, 129, 0.16); color: #34d399; border: 1px solid rgba(16, 185, 129, 0.45); }
.gate-warn { background: rgba(245, 158, 11, 0.16); color: #fbbf24; border: 1px solid rgba(245, 158, 11, 0.45); }
.gate-fail { background: rgba(244, 63, 94, 0.16); color: #fb7185; border: 1px solid rgba(244, 63, 94, 0.45); }
.gate-muted { background: rgba(148, 163, 184, 0.16); color: #cbd5e1; border: 1px solid rgba(148, 163, 184, 0.35); }

.gate-summary-box {
  display: flex;
  gap: 16px;
  background: rgba(7, 11, 20, 0.55);
  border: 1px solid var(--border);
  border-radius: 10px;
  padding: 12px 18px;
}
.gs-item { display: flex; flex-direction: column; align-items: center; min-width: 78px; }
.gs-num { font-family: var(--mono); font-size: 20px; font-weight: 700; line-height: 1.2; }
.gs-lbl { font-size: 11px; color: var(--muted); text-transform: uppercase; letter-spacing: 0.05em; }

.kpi-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(220px, 1fr));
  gap: 12px;
  margin-bottom: 14px;
}
.sim-strip {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(220px, 1fr));
  gap: 12px;
  margin-bottom: 14px;
}
.kpi-card {
  background: var(--surface);
  border: 1px solid var(--border);
  border-radius: 10px;
  padding: 14px 16px;
}
.kpi-card.kpi-pass { border-top: 2px solid var(--pass); }
.kpi-card.kpi-fail { border-top: 2px solid var(--fail); }
.kpi-label {
  font-size: 11.5px;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: var(--muted);
  margin-bottom: 6px;
}
.kpi-val {
  font-family: var(--mono);
  font-size: 21px;
  font-weight: 700;
  color: #f8fafc;
  display: flex;
  align-items: baseline;
  gap: 6px;
  flex-wrap: wrap;
}
.kpi-unit { font-size: 12px; font-weight: 500; color: var(--muted); }
.kpi-sub { font-size: 12px; color: var(--muted); margin-top: 6px; display: flex; align-items: center; gap: 6px; flex-wrap: wrap; }

.copy-btn {
  background: var(--surface-2);
  color: var(--accent);
  border: 1px solid var(--border-hi);
  border-radius: 4px;
  font-size: 11px;
  padding: 1px 6px;
  cursor: pointer;
}
.copy-btn:hover { background: #1e293b; }

.ab-banner {
  background: linear-gradient(90deg, rgba(16, 185, 129, 0.09) 0%, rgba(56, 189, 248, 0.08) 100%);
  border: 1px solid rgba(56, 189, 248, 0.34);
  border-radius: 10px;
  padding: 14px 16px;
  margin-bottom: 14px;
}
.ab-banner.ab-single {
  background: var(--surface);
  border-color: var(--border);
  font-size: 13px;
  color: var(--muted);
}
.ab-header {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 12px;
  flex-wrap: wrap;
  margin-bottom: 12px;
  font-size: 13px;
}
.ab-tel-badge {
  font-size: 12px;
  background: rgba(16, 185, 129, 0.14);
  border: 1px solid rgba(16, 185, 129, 0.35);
  color: #6ee7b7;
  padding: 3px 10px;
  border-radius: 999px;
}
.ab-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(215px, 1fr));
  gap: 10px;
}
.ab-card {
  background: rgba(15, 23, 42, 0.88);
  border: 1px solid var(--border);
  border-radius: 8px;
  padding: 10px 12px;
}
.ab-metric {
  font-family: var(--mono);
  font-size: 11px;
  color: var(--muted);
  margin-bottom: 4px;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.ab-values {
  font-family: var(--mono);
  font-size: 12.5px;
  display: flex;
  align-items: center;
  gap: 5px;
  flex-wrap: wrap;
}
.ab-prev { color: var(--muted); text-decoration: line-through; font-size: 11.5px; }
.ab-mid { color: #cbd5e1; font-size: 11.5px; }
.ab-arrow { color: var(--accent); font-weight: 700; }
.ab-curr { color: #f8fafc; font-weight: 700; }
.ab-delta { font-family: var(--mono); font-size: 12px; font-weight: 700; margin-top: 4px; }
.ab-delta-pair {
  display: flex;
  justify-content: space-between;
  align-items: baseline;
  gap: 8px;
  flex-wrap: wrap;
  margin-top: 5px;
}
.ab-delta-pair .ab-delta { margin-top: 0; }
.ab-step { font-family: var(--mono); font-size: 11px; opacity: 0.9; }

.delta-good { color: #34d399; }
.delta-bad { color: #fb7185; }
.delta-flat { color: var(--muted); }

.alert-list {
  list-style: none;
  margin: 0 0 14px;
  padding: 0;
  display: flex;
  flex-direction: column;
  gap: 6px;
}
.alert-list li {
  padding: 9px 12px;
  border-radius: 8px;
  font-size: 12.5px;
  font-family: var(--mono);
}
.alert-fail { background: rgba(244, 63, 94, 0.12); border: 1px solid rgba(244, 63, 94, 0.35); color: #fda4af; }
.alert-warn { background: rgba(245, 158, 11, 0.12); border: 1px solid rgba(245, 158, 11, 0.35); color: #fde68a; }

.history-drawer {
  background: var(--surface);
  border: 1px solid var(--border);
  border-radius: 10px;
  padding: 10px 14px;
}
.history-drawer summary {
  cursor: pointer;
  font-size: 13px;
  font-weight: 600;
  color: #cbd5e1;
  user-select: none;
}
.history-drawer[open] summary { margin-bottom: 10px; }
.row-current { background: rgba(56, 189, 248, 0.06); }

.p-badge {
  display: inline-block;
  font-family: var(--mono);
  font-size: 11.5px;
  font-weight: 800;
  padding: 2px 8px;
  border-radius: 6px;
  background: rgba(56, 189, 248, 0.15);
  color: var(--accent);
  border: 1px solid rgba(56, 189, 248, 0.35);
}
.p-note { font-size: 11.5px; color: var(--muted); }
.p-sub { font-size: 11px; margin-top: 2px; }

.substage-box {
  margin-top: 12px;
  padding: 10px 12px;
  background: #0b1220;
  border: 1px solid var(--border);
  border-radius: 8px;
}
.substage-title {
  font-size: 11px;
  font-weight: 700;
  text-transform: uppercase;
  letter-spacing: 0.06em;
  color: var(--accent);
  margin-bottom: 6px;
}
.sub-pills { display: flex; flex-wrap: wrap; gap: 4px; }
.sp {
  font-family: var(--mono);
  font-size: 10.5px;
  padding: 1px 6px;
  border-radius: 4px;
  white-space: nowrap;
}
.sp-gpu { background: rgba(56, 189, 248, 0.15); color: #7dd3fc; }
.sp-png { background: rgba(16, 185, 129, 0.15); color: #6ee7b7; }
.sp-st  { background: rgba(167, 139, 250, 0.15); color: #c4b5fd; }

.card {
  background: var(--surface);
  border: 1px solid var(--border);
  border-radius: 10px;
  padding: 16px 18px;
  margin-bottom: 14px;
}
.table-card { padding: 0; overflow: hidden; }
.table-toolbar {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 12px;
  flex-wrap: wrap;
  padding: 14px 16px;
  border-bottom: 1px solid var(--border);
}
.card-title {
  font-size: 13.5px;
  font-weight: 700;
  color: #f1f5f9;
  margin-bottom: 12px;
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 10px;
  flex-wrap: wrap;
}
.card-title-row {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 10px;
  flex-wrap: wrap;
  margin-bottom: 12px;
}

.two-col {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(460px, 1fr));
  gap: 14px;
}

.controls-bar {
  display: flex;
  align-items: center;
  gap: 10px;
  flex-wrap: wrap;
}
.filter-group {
  display: flex;
  gap: 6px;
  flex-wrap: wrap;
}
.filter-chip {
  background: var(--surface);
  color: var(--muted);
  border: 1px solid var(--border-hi);
  border-radius: 999px;
  padding: 4px 11px;
  font-size: 12px;
  cursor: pointer;
  transition: all 0.12s ease;
}
.filter-chip:hover { color: #f8fafc; border-color: var(--accent); }
.filter-chip.active {
  background: rgba(56, 189, 248, 0.16);
  color: var(--accent);
  border-color: var(--accent);
  font-weight: 600;
}
.search-input {
  background: #0b1220;
  color: var(--text);
  border: 1px solid var(--border-hi);
  border-radius: 7px;
  padding: 6px 11px;
  font-size: 12.5px;
  min-width: 210px;
  outline: none;
}
.search-input:focus { border-color: var(--accent); }

.table-wrap { overflow-x: auto; }
.data-table {
  width: 100%;
  border-collapse: collapse;
  font-size: 12.5px;
}
.data-table th {
  text-align: left;
  font-size: 11px;
  text-transform: uppercase;
  letter-spacing: 0.05em;
  color: var(--muted);
  background: #0b1220;
  padding: 10px 11px;
  border-bottom: 1px solid var(--border);
  white-space: nowrap;
}
.data-table.sortable th { cursor: pointer; user-select: none; }
.data-table.sortable th:hover { color: #f8fafc; }
.data-table td {
  padding: 9px 11px;
  border-bottom: 1px solid rgba(30, 41, 59, 0.7);
  vertical-align: middle;
}
.data-table tbody tr:hover { background: rgba(30, 41, 59, 0.45); }
.data-table.compact td, .data-table.compact th { padding: 7px 10px; }

.metric-name { font-size: 12.5px; color: #f1f5f9; }
.unit { font-size: 11px; color: var(--muted); }
.cat-tag {
  display: inline-block;
  font-size: 10px;
  font-weight: 600;
  padding: 1px 6px;
  border-radius: 4px;
  margin-top: 2px;
  background: #1e293b;
  color: #94a3b8;
}
.cat-boot { color: #38bdf8; background: rgba(56, 189, 248, 0.12); }
.cat-protocol { color: #a78bfa; background: rgba(167, 139, 250, 0.12); }
.cat-authoring { color: #34d399; background: rgba(16, 185, 129, 0.12); }
.cat-sim-gpu { color: #fbbf24; background: rgba(245, 158, 11, 0.12); }
.cat-export { color: #f472b6; background: rgba(244, 114, 182, 0.12); }
.cat-hygiene { color: #fb7185; background: rgba(244, 63, 94, 0.12); }

.pill {
  display: inline-block;
  font-family: var(--mono);
  font-size: 10.5px;
  font-weight: 700;
  letter-spacing: 0.05em;
  padding: 2px 8px;
  border-radius: 999px;
  white-space: nowrap;
}
.pill-pass { background: rgba(16, 185, 129, 0.16); color: #34d399; border: 1px solid rgba(16, 185, 129, 0.35); }
.pill-warn { background: rgba(245, 158, 11, 0.16); color: #fbbf24; border: 1px solid rgba(245, 158, 11, 0.35); }
.pill-fail { background: rgba(244, 63, 94, 0.16); color: #fb7185; border: 1px solid rgba(244, 63, 94, 0.35); }
.pill-info { background: rgba(56, 189, 248, 0.16); color: #38bdf8; border: 1px solid rgba(56, 189, 248, 0.35); }
.pill-muted { background: rgba(148, 163, 184, 0.14); color: #cbd5e1; border: 1px solid rgba(148, 163, 184, 0.25); }
.pill-mini {
  font-family: var(--mono);
  font-size: 9.5px;
  background: rgba(56, 189, 248, 0.18);
  color: var(--accent);
  padding: 1px 5px;
  border-radius: 4px;
  margin-left: 4px;
}
.pill-delta {
  font-family: var(--mono);
  font-size: 11px;
  font-weight: 700;
  margin-left: 6px;
}

.util-wrap { display: flex; align-items: center; gap: 8px; min-width: 112px; }
.util-track {
  flex: 1;
  height: 7px;
  background: #1e293b;
  border-radius: 999px;
  overflow: hidden;
}
.util-fill { height: 100%; border-radius: 999px; }
.util-pass { background: linear-gradient(90deg, #059669, #34d399); }
.util-warn { background: linear-gradient(90deg, #d97706, #fbbf24); }
.util-fail { background: linear-gradient(90deg, #e11d48, #fb7185); }
.util-txt { font-size: 11px; color: var(--muted); min-width: 34px; text-align: right; }

.spark-cell { padding-top: 4px !important; padding-bottom: 4px !important; }
.spark { display: block; }
.stacked-svg, .hbar-svg { width: 100%; height: auto; display: block; }

.mini-kpi-row {
  display: flex;
  gap: 16px;
  flex-wrap: wrap;
  margin-bottom: 12px;
  padding: 8px 12px;
  background: #0b1220;
  border: 1px solid var(--border);
  border-radius: 8px;
}
.mini-kpi-row > div { display: flex; flex-direction: column; font-size: 11.5px; }
.mini-kpi-row strong { font-size: 14px; color: #f8fafc; }

.legend-row {
  display: flex;
  flex-wrap: wrap;
  gap: 10px 16px;
  margin-top: 10px;
  font-size: 12px;
  color: var(--muted);
}
.legend-inline {
  font-size: 11.5px;
  font-weight: 500;
  color: var(--muted);
  display: inline-flex;
  align-items: center;
  gap: 8px;
}
.dot {
  display: inline-block;
  width: 9px;
  height: 9px;
  border-radius: 2px;
  margin-right: 5px;
  vertical-align: middle;
}

.mini-table {
  width: 100%;
  border-collapse: collapse;
  margin-top: 12px;
  font-size: 12px;
}
.mini-table th {
  text-align: left;
  font-size: 10.5px;
  text-transform: uppercase;
  color: var(--muted);
  border-bottom: 1px solid var(--border);
  padding: 5px 6px;
}
.mini-table td {
  padding: 5px 6px;
  border-bottom: 1px solid rgba(30, 41, 59, 0.55);
  vertical-align: middle;
}

.inline-note {
  margin-top: 10px;
  padding: 8px 11px;
  border-radius: 7px;
  background: rgba(56, 189, 248, 0.07);
  border: 1px solid rgba(56, 189, 248, 0.22);
  font-size: 12px;
  color: #cbd5e1;
}

.score-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(260px, 1fr));
  gap: 12px;
}
.score-item {
  background: #0b1220;
  border: 1px solid var(--border);
  border-radius: 8px;
  padding: 12px 14px;
}
.score-item.score-pass { border-left: 3px solid var(--pass); }
.score-item.score-warn { border-left: 3px solid var(--warn); }
.score-item.score-fail { border-left: 3px solid var(--fail); }
.score-head {
  display: flex;
  justify-content: space-between;
  align-items: center;
  gap: 8px;
  margin-bottom: 6px;
}
.score-title { font-weight: 700; font-size: 13px; color: #f8fafc; }
.score-detail { font-size: 12px; color: var(--muted); line-height: 1.45; }

.footer {
  text-align: center;
  color: #64748b;
  font-size: 12px;
  padding: 16px 0 8px;
  border-top: 1px solid var(--border);
}

@media (max-width: 760px) {
  .two-col { grid-template-columns: 1fr; }
  .container { padding: 14px; }
  .top-nav { padding: 10px 14px; }
}
"""

VANILLA_JS = """
(function () {
  document.querySelectorAll('.copy-btn').forEach(function (btn) {
    btn.addEventListener('click', function () {
      var val = btn.getAttribute('data-copy') || '';
      if (!val || val === '—') return;
      if (navigator.clipboard && navigator.clipboard.writeText) {
        navigator.clipboard.writeText(val).then(function () {
          var prev = btn.textContent;
          btn.textContent = 'Copied';
          setTimeout(function () { btn.textContent = prev; }, 1200);
        });
      }
    });
  });

  var activeCat = 'ALL';
  var metricSearch = document.getElementById('metric-search');
  var metricRows = Array.prototype.slice.call(document.querySelectorAll('#metrics-table tbody tr.metric-row'));

  function applyMetricFilters() {
    var q = (metricSearch ? metricSearch.value : '').trim().toLowerCase();
    metricRows.forEach(function (tr) {
      var cat = tr.getAttribute('data-cat') || '';
      var st = (tr.getAttribute('data-status') || '').toUpperCase();
      var name = tr.getAttribute('data-name') || '';
      var catOk =
        activeCat === 'ALL' ||
        (activeCat === 'ALERT' && (st === 'WARN' || st === 'FAIL')) ||
        cat === activeCat;
      var qOk = !q || name.indexOf(q) !== -1 || cat.toLowerCase().indexOf(q) !== -1;
      tr.style.display = (catOk && qOk) ? '' : 'none';
    });
  }

  document.querySelectorAll('#metric-filters .filter-chip').forEach(function (chip) {
    chip.addEventListener('click', function () {
      document.querySelectorAll('#metric-filters .filter-chip').forEach(function (c) {
        c.classList.remove('active');
      });
      chip.classList.add('active');
      activeCat = chip.getAttribute('data-cat') || 'ALL';
      applyMetricFilters();
    });
  });
  if (metricSearch) {
    metricSearch.addEventListener('input', applyMetricFilters);
  }

  var cmdTable = document.getElementById('cmd-table');
  var cmdSearch = document.getElementById('cmd-search');
  if (cmdTable) {
    var tbody = cmdTable.querySelector('tbody');
    var headers = Array.prototype.slice.call(cmdTable.querySelectorAll('thead th'));
    var sortState = { col: 4, dir: -1 };

    function sortCmdTable(colIdx, colType) {
      if (sortState.col === colIdx) {
        sortState.dir = -sortState.dir;
      } else {
        sortState.col = colIdx;
        sortState.dir = colType === 'num' ? -1 : 1;
      }
      var rows = Array.prototype.slice.call(tbody.querySelectorAll('tr[data-cmd]'));
      rows.sort(function (a, b) {
        var ca = a.children[colIdx];
        var cb = b.children[colIdx];
        if (!ca || !cb) return 0;
        if (colType === 'num') {
          var na = parseFloat(ca.getAttribute('data-sort') || '0');
          var nb = parseFloat(cb.getAttribute('data-sort') || '0');
          return (na - nb) * sortState.dir;
        }
        var sa = (ca.textContent || '').toLowerCase();
        var sb = (cb.textContent || '').toLowerCase();
        return sa.localeCompare(sb) * sortState.dir;
      });
      rows.forEach(function (r) { tbody.appendChild(r); });
      headers.forEach(function (th, i) {
        var ind = th.querySelector('.sort-ind');
        if (ind) ind.textContent = i === colIdx ? (sortState.dir > 0 ? '▲' : '▼') : '';
      });
    }

    headers.forEach(function (th) {
      th.addEventListener('click', function () {
        var idx = parseInt(th.getAttribute('data-col') || '0', 10);
        var typ = th.getAttribute('data-type') || 'str';
        sortCmdTable(idx, typ);
      });
    });

    if (cmdSearch) {
      cmdSearch.addEventListener('input', function () {
        var q = cmdSearch.value.trim().toLowerCase();
        tbody.querySelectorAll('tr[data-cmd]').forEach(function (tr) {
          var cmd = tr.getAttribute('data-cmd') || '';
          tr.style.display = (!q || cmd.indexOf(q) !== -1) ? '' : 'none';
        });
      });
    }
  }
})();
"""


def build_dashboard_html(
    report: Dict[str, Any],
    history: Sequence[Dict[str, Any]],
    prev_run: Optional[Dict[str, Any]],
    first_run: Optional[Dict[str, Any]] = None,
) -> str:
    label = str(report.get("label") or "Obscura Perf")
    status = str(report.get("status") or "UNKNOWN").upper()

    v1 = render_view_1_executive(report, prev_run, first_run, history)
    vp = render_view_p0_p8_matrix(report, prev_run, first_run)
    v2 = render_view_2_metrics(report, prev_run, first_run, history)
    v3 = render_view_3_daemon(report, prev_run)
    v4 = render_view_4_capture(report, prev_run, first_run)
    v5 = render_view_5_hygiene(report, prev_run)

    embedded_payload = safe_json_for_script(
        {
            "latest_label": label,
            "latest_status": status,
            "history_count": len(history),
            "first_label": (first_run or {}).get("label"),
            "prev_label": (prev_run or {}).get("label"),
            "trace_exported_events": safe_int((report.get("daemon_telemetry") or {}).get("trace_exported_events"), 0),
        }
    )

    return f"""<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Obscura Performance Observatory — {esc(label)} [{esc(status)}]</title>
  <style>{CSS_STYLES}</style>
</head>
<body>
  <nav class="top-nav" aria-label="Dashboard sections">
    <div class="brand">
      <span class="brand-dot"></span>
      <span>OBSCURA PERF OBSERVATORY</span>
      <span class="pill pill-{status_class(status)}">{esc(status)}</span>
    </div>
    <div class="nav-links">
      <a href="#view-executive">1. Deploy Gate</a>
      <a href="#view-p0-p8">P0–P8 Matrix</a>
      <a href="#view-metrics">2. Metric Matrix</a>
      <a href="#view-daemon">3. Daemon RPC</a>
      <a href="#view-capture">4. Sim &amp; GPU Capture</a>
      <a href="#view-hygiene">5. Memory &amp; Telemetry</a>
    </div>
  </nav>

  <main class="container">
    {v1}
    {vp}
    {v2}
    {v3}
    {v4}
    {v5}
    <footer class="footer">
      Generated offline by <code>tools/perf/generate_dashboard.py</code> · Zero external dependencies · Schema v{esc(report.get("schema_version") or "1.0")}
    </footer>
  </main>

  <script id="obscura-perf-data" type="application/json">{embedded_payload}</script>
  <script>{VANILLA_JS}</script>
</body>
</html>
"""


def parse_args(argv: Optional[Sequence[str]] = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        description="Generate a single-file offline HTML5/SVG performance dashboard for Obscura."
    )
    parser.add_argument(
        "--report",
        type=Path,
        default=Path("qa/perf/latest_report.json"),
        help="Path to the latest performance report JSON (default: qa/perf/latest_report.json).",
    )
    parser.add_argument(
        "--history",
        type=Path,
        default=Path("qa/perf/history.jsonl"),
        help="Path to multi-run history JSONL (default: qa/perf/history.jsonl).",
    )
    parser.add_argument(
        "--out",
        type=Path,
        default=Path("qa/perf/dashboard.html"),
        help="Destination path for the generated HTML dashboard (default: qa/perf/dashboard.html).",
    )
    return parser.parse_args(argv)


def main(argv: Optional[Sequence[str]] = None) -> int:
    args = parse_args(argv)
    if not args.report.exists():
        print(f"ERROR: Report file not found: {args.report}", file=sys.stderr)
        return 1

    report = load_report(args.report)
    history, prev_run, first_run = load_history(args.history, report)
    html_doc = build_dashboard_html(report, history, prev_run, first_run)

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(html_doc, encoding="utf-8")
    print(
        f"Dashboard written to {args.out} "
        f"(label={report.get('label')}, status={report.get('status')}, "
        f"history_runs={len(history)}, bytes={len(html_doc.encode('utf-8')):,})"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

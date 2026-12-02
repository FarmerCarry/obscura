#!/usr/bin/env python3
"""
tools/perf/obscura_perf_monitor.py

Zero-dependency (pure Python 3 stdlib) performance benchmark harness and
regression deploy gate for Obscura (`obscura.exe` / `godot-agent.exe`).

Suites benchmarked inside isolated temporary directories:
  1. Binary Hygiene & Footprint (`binary_size_mb`, optional `llvm-nm` Zero-GUI
     symbol check, stderr ObjectDB leak check across all spawned daemons).
  2. Warm Daemon Boot (`boot_dummy_ms`, `boot_vulkan_ms` over `--daemon-stdio`).
  3. Protocol & Dispatch Microbenchmarks (`ping_stdio_ndjson_p50_ms`,
     `ping_stdio_content_length_p50_ms`, `ping_tcp_socket_p50_ms`,
     `ping_tcp_socket_p95_ms`, `batch_scene_patch_50ops_ms`,
     `large_payload_tilemap_2000cells_ms`, `atomic_rollback_ms`).
  4. Authoring Pipeline (`authoring_pipeline_ms`: `project.init`, raw
     `.png`/`.glb`/`.wav` `asset.import` with `deterministic_uid: true`,
     `geom.mesh_create_vhacd_collisions`, `geom.mesh_unwrap_uv2`,
     `tileset.auto_slice_atlas`, `tilemap.paint_terrain`,
     `bake.navigation_mesh_3d`).
  5. Simulation & GPU Multi-Buffer Capture (skipped in `dummy-only`:
     `sim_step_240ticks_ms`, `sim_capture_640x480_4buf_ms`,
     `sim_capture_1280x720_4buf_ms` with `rgb`, `depth`, `normal`,
     `node_id_mask`, plus `debug.get_metrics` & `debug.objectdb_snapshot` for
     `peak_rss_mb` and `objectdb_orphan_nodes`).
  6. Standalone Pack Export (`export_pack_ms` via `project.export_pack`).

Backward compatible with both pre-optimization binaries (lacking `timing_usec`,
`daemon`, `process_rss_bytes`) and post-optimization binaries.
"""

from __future__ import annotations

import argparse
import ctypes
import datetime
import hashlib
import json
import math
import os
import platform
import shutil
import socket
import statistics
import struct
import subprocess
import sys
import tempfile
import threading
import time
import wave
import zlib
from pathlib import Path
from typing import Any, Callable, Dict, List, Optional, Tuple

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
DEFAULT_BASELINE = REPO_ROOT / "tools" / "perf" / "baselines" / "windows_x86_64.json"
DEFAULT_OUT_DIR = REPO_ROOT / "qa" / "perf"
DEFAULT_LLVM_NM = Path(r"C:\Users\nomad\AppData\Local\Godot\toolchains\llvm-mingw\bin\llvm-nm.exe")

FORBIDDEN_GUI_SYMBOLS = (
    "EditorNode::",
    "InspectorDock::",
    "FileSystemDock::",
    "CanvasItemEditor::",
    "Node3DEditor::",
    "EditorThemeManager::",
)


# ---------------------------------------------------------------------------
# Pure-Python Procedural Asset Generators
# ---------------------------------------------------------------------------


def _png_chunk(chunk_type: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(chunk_type + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + chunk_type + data + struct.pack(">I", crc)


def write_rgba_png(path: Path, width: int, height: int, pixel_fn: Callable[[int, int], Tuple[int, int, int, int]]) -> None:
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        for x in range(width):
            r, g, b, a = pixel_fn(x, y)
            raw.extend((r & 0xFF, g & 0xFF, b & 0xFF, a & 0xFF))
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    png = (
        b"\x89PNG\r\n\x1a\n"
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", zlib.compress(bytes(raw), 6))
        + _png_chunk(b"IEND", b"")
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)


def write_test_wav(path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    sr = 22050
    n_samples = 4410  # 0.2s 440Hz sine
    frames = bytearray()
    for i in range(n_samples):
        val = int(16000 * math.sin(2.0 * math.pi * 440.0 * i / sr))
        frames.extend(struct.pack("<h", val))
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(bytes(frames))


def write_minimal_glb(path: Path) -> None:
    """Write a valid minimal glTF 2.0 binary (.glb) containing a 3D unit triangle mesh."""
    positions = struct.pack(
        "<9f",
        -0.5, 0.0, 0.0,
         0.5, 0.0, 0.0,
         0.0, 1.0, 0.0,
    )
    indices = struct.pack("<3H", 0, 1, 2) + b"\x00\x00"
    bin_blob = positions + indices
    while len(bin_blob) % 4 != 0:
        bin_blob += b"\x00"

    gltf = {
        "asset": {"version": "2.0", "generator": "obscura-perf-monitor"},
        "scene": 0,
        "scenes": [{"name": "BenchScene", "nodes": [0]}],
        "nodes": [{"name": "TriangleNode", "mesh": 0}],
        "meshes": [
            {
                "name": "TriangleMesh",
                "primitives": [{"attributes": {"POSITION": 0}, "indices": 1}],
            }
        ],
        "buffers": [{"byteLength": len(bin_blob)}],
        "bufferViews": [
            {"buffer": 0, "byteOffset": 0, "byteLength": len(positions), "target": 34962},
            {"buffer": 0, "byteOffset": len(positions), "byteLength": 6, "target": 34963},
        ],
        "accessors": [
            {
                "bufferView": 0,
                "componentType": 5126,
                "count": 3,
                "type": "VEC3",
                "min": [-0.5, 0.0, 0.0],
                "max": [0.5, 1.0, 0.0],
            },
            {
                "bufferView": 1,
                "componentType": 5123,
                "count": 3,
                "type": "SCALAR",
                "min": [0],
                "max": [2],
            },
        ],
    }
    json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
    while len(json_bytes) % 4 != 0:
        json_bytes += b" "

    total_len = 12 + 8 + len(json_bytes) + 8 + len(bin_blob)
    header = struct.pack("<3I", 0x46546C67, 2, total_len)
    json_chunk = struct.pack("<2I", len(json_bytes), 0x4E4F534A) + json_bytes
    bin_chunk = struct.pack("<2I", len(bin_blob), 0x004E4942) + bin_blob
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(header + json_chunk + bin_chunk)


def generate_bench_assets(assets_dir: Path) -> None:
    assets_dir.mkdir(parents=True, exist_ok=True)

    def atlas_px(x: int, y: int) -> Tuple[int, int, int, int]:
        qx, qy = x // 32, y // 32
        colors = {
            (0, 0): (80, 180, 90, 255),
            (1, 0): (160, 120, 70, 255),
            (0, 1): (70, 130, 210, 255),
            (1, 1): (200, 190, 80, 255),
        }
        return colors[(qx, qy)]

    write_rgba_png(assets_dir / "tileset_atlas.png", 64, 64, atlas_px)
    write_minimal_glb(assets_dir / "prop.glb")
    write_test_wav(assets_dir / "sfx.wav")


def generate_p7_sprite_and_atlas_assets(assets_dir: Path) -> None:
    """Generate procedural multi-sprite sheet (16 islands) and two 4x4 atlases for P7 benchmarks."""
    assets_dir.mkdir(parents=True, exist_ok=True)

    # 128x128 sheet with 4x4 = 16 distinct opaque sprite islands separated by 4px transparent gutters
    def multi_sprite_px(x: int, y: int) -> Tuple[int, int, int, int]:
        cx, cy = x // 32, y // 32
        lx, ly = x % 32, y % 32
        dx, dy = lx - 16, ly - 16
        # Distinct diamond/circle silhouette inside [4..27] leaving >= 8px gap between islands
        if (cx + cy) % 2 == 0:
            inside = (dx * dx + dy * dy) <= 10 * 10
        else:
            inside = (abs(dx) + abs(dy)) <= 11
        if inside:
            return ((60 + cx * 45) & 0xFF, (90 + cy * 40) & 0xFF, (190 - cx * 25) & 0xFF, 255)
        return (0, 0, 0, 0)

    def atlas_grid_a(x: int, y: int) -> Tuple[int, int, int, int]:
        tx, ty = x // 32, y // 32
        return ((40 + tx * 50) & 0xFF, (140 + ty * 25) & 0xFF, 90, 255)

    def atlas_grid_b(x: int, y: int) -> Tuple[int, int, int, int]:
        tx, ty = x // 32, y // 32
        return (180, (60 + tx * 45) & 0xFF, (100 + ty * 35) & 0xFF, 255)

    write_rgba_png(assets_dir / "multi_sprites.png", 128, 128, multi_sprite_px)
    write_rgba_png(assets_dir / "merge_atlas_a.png", 128, 128, atlas_grid_a)
    write_rgba_png(assets_dir / "merge_atlas_b.png", 128, 128, atlas_grid_b)


def populate_fs_120files_project(proj_dir: Path) -> None:
    """Create 120 .tscn/.tres files (1 shared material + 40 .tres + 79 .tscn) for P3 fs.owners bench."""
    assets_dir = proj_dir / "assets"
    scenes_dir = proj_dir / "scenes"
    assets_dir.mkdir(parents=True, exist_ok=True)
    scenes_dir.mkdir(parents=True, exist_ok=True)

    (assets_dir / "shared_mat.tres").write_text(
        '[gd_resource type="StandardMaterial3D" format=3]\n\n'
        "[resource]\n"
        "albedo_color = Color(0.2, 0.6, 0.9, 1)\n",
        encoding="utf-8",
    )

    for i in range(40):
        if i % 2 == 0:
            content = (
                '[gd_resource type="BoxMesh" load_steps=2 format=3]\n\n'
                '[ext_resource type="Material" path="res://assets/shared_mat.tres" id="1"]\n\n'
                "[resource]\n"
                'material = ExtResource("1")\n'
            )
        else:
            content = (
                '[gd_resource type="BoxMesh" format=3]\n\n'
                "[resource]\n"
                f"size = Vector3({1.0 + (i % 5)}, 1, 1)\n"
            )
        (assets_dir / f"res_{i:03d}.tres").write_text(content, encoding="utf-8")

    for i in range(79):
        if i % 3 == 0:
            content = (
                "[gd_scene load_steps=2 format=3]\n\n"
                '[ext_resource type="Material" path="res://assets/shared_mat.tres" id="1"]\n\n'
                f'[node name="Lvl_{i:03d}" type="Node3D"]\n\n'
                '[node name="Mesh" type="MeshInstance3D" parent="."]\n'
                'material_override = ExtResource("1")\n'
            )
        elif i % 3 == 1:
            ref_idx = (i * 2) % 40
            content = (
                "[gd_scene load_steps=2 format=3]\n\n"
                f'[ext_resource type="Mesh" path="res://assets/res_{ref_idx:03d}.tres" id="1"]\n\n'
                f'[node name="Lvl_{i:03d}" type="Node3D"]\n\n'
                '[node name="Mesh" type="MeshInstance3D" parent="."]\n'
                'mesh = ExtResource("1")\n'
            )
        else:
            content = (
                "[gd_scene format=3]\n\n"
                f'[node name="Lvl_{i:03d}" type="Node3D"]\n'
            )
        (scenes_dir / f"lvl_{i:03d}.tscn").write_text(content, encoding="utf-8")


# ---------------------------------------------------------------------------
# OS Process Memory Fallback (Win32 psapi / Linux /proc)
# ---------------------------------------------------------------------------


def get_child_process_rss_bytes(proc: Optional[subprocess.Popen[bytes]]) -> Tuple[int, int]:
    """Return (working_set_bytes, peak_working_set_bytes) for a live child process."""
    if proc is None or proc.poll() is not None:
        return (0, 0)

    if sys.platform == "win32":
        class PROCESS_MEMORY_COUNTERS(ctypes.Structure):
            _fields_ = [
                ("cb", ctypes.c_ulong),
                ("PageFaultCount", ctypes.c_ulong),
                ("PeakWorkingSetSize", ctypes.c_size_t),
                ("WorkingSetSize", ctypes.c_size_t),
                ("QuotaPeakPagedPoolUsage", ctypes.c_size_t),
                ("QuotaPagedPoolUsage", ctypes.c_size_t),
                ("QuotaPeakNonPagedPoolUsage", ctypes.c_size_t),
                ("QuotaNonPagedPoolUsage", ctypes.c_size_t),
                ("PagefileUsage", ctypes.c_size_t),
                ("PeakPagefileUsage", ctypes.c_size_t),
            ]

        PROCESS_QUERY_INFORMATION = 0x0400
        PROCESS_VM_READ = 0x0010
        kernel32 = ctypes.windll.kernel32
        opened_handle = 0
        handle = 0
        try:
            opened_handle = kernel32.OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, False, int(proc.pid))
            if opened_handle:
                handle = opened_handle
            elif hasattr(proc, "_handle"):
                handle = int(proc._handle)
            if not handle:
                return (0, 0)

            pmc = PROCESS_MEMORY_COUNTERS()
            pmc.cb = ctypes.sizeof(pmc)
            ok = 0
            try:
                ok = ctypes.windll.psapi.GetProcessMemoryInfo(handle, ctypes.byref(pmc), pmc.cb)
            except Exception:
                ok = kernel32.K32GetProcessMemoryInfo(handle, ctypes.byref(pmc), pmc.cb)
            if ok:
                return (int(pmc.WorkingSetSize), int(pmc.PeakWorkingSetSize))
        except Exception:
            return (0, 0)
        finally:
            if opened_handle:
                try:
                    kernel32.CloseHandle(opened_handle)
                except Exception:
                    pass
        return (0, 0)

    # POSIX / Linux fallback
    status_path = Path(f"/proc/{proc.pid}/status")
    if status_path.is_file():
        rss = 0
        peak = 0
        try:
            for line in status_path.read_text(encoding="utf-8", errors="replace").splitlines():
                if line.startswith("VmRSS:"):
                    rss = int(line.split()[1]) * 1024
                elif line.startswith("VmHWM:"):
                    peak = int(line.split()[1]) * 1024
            return (rss, max(peak, rss))
        except Exception:
            return (0, 0)
    return (0, 0)


# ---------------------------------------------------------------------------
# Statistics & Utility Helpers
# ---------------------------------------------------------------------------


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def get_git_sha() -> str:
    env_sha = os.environ.get("GITHUB_SHA") or os.environ.get("GIT_COMMIT")
    if env_sha:
        return env_sha[:12]
    try:
        p = subprocess.run(
            ["git", "rev-parse", "--short=12", "HEAD"],
            cwd=str(REPO_ROOT),
            capture_output=True,
            text=True,
            timeout=5,
        )
        if p.returncode == 0 and p.stdout.strip():
            return p.stdout.strip()
    except Exception:
        pass
    return "unknown"


def percentile(samples: List[float], pct: float) -> float:
    if not samples:
        return 0.0
    ordered = sorted(samples)
    if len(ordered) == 1:
        return float(ordered[0])
    k = (len(ordered) - 1) * (pct / 100.0)
    lo = math.floor(k)
    hi = math.ceil(k)
    if lo == hi:
        return float(ordered[int(k)])
    frac = k - lo
    return float(ordered[lo] * (1.0 - frac) + ordered[hi] * frac)


def summarize_samples(samples: List[float], use_p95_as_value: bool = False) -> Dict[str, float]:
    if not samples:
        return {"value": 0.0, "p50": 0.0, "p95": 0.0, "min": 0.0}
    p50_v = round(percentile(samples, 50.0), 3)
    p95_v = round(percentile(samples, 95.0), 3)
    min_v = round(min(samples), 3)
    val = p95_v if use_p95_as_value else p50_v
    return {
        "value": val,
        "p50": val if use_p95_as_value else p50_v,
        "p95": p95_v,
        "min": min_v,
    }


def detect_objectdb_leak(stderr_text: str) -> bool:
    low = stderr_text.lower()
    return ("objectdb instances were leaked" in low) or ("leaked at exit" in low)


def resolve_binary(bin_arg: Optional[str]) -> Path:
    if bin_arg:
        p = Path(bin_arg).resolve()
        if not p.is_file():
            raise FileNotFoundError(f"Specified binary not found: {p}")
        return p
    for candidate in (
        REPO_ROOT / "bin" / "obscura.exe",
        REPO_ROOT / "bin" / "godot-agent.exe",
        REPO_ROOT / "bin" / "obscura",
        REPO_ROOT / "bin" / "godot-agent",
    ):
        if candidate.is_file():
            return candidate.resolve()
    raise FileNotFoundError(
        "Could not locate Obscura binary (checked bin/obscura.exe and bin/godot-agent.exe). Pass --bin <path>."
    )


def find_llvm_nm(explicit: Optional[str]) -> Optional[Path]:
    if explicit:
        p = Path(explicit)
        return p if p.is_file() else None
    if DEFAULT_LLVM_NM.is_file():
        return DEFAULT_LLVM_NM
    found = shutil.which("llvm-nm")
    return Path(found) if found else None


def check_forbidden_gui_symbols(binary: Path, llvm_nm_path: Optional[Path]) -> Tuple[int, bool]:
    """Return (forbidden_count, checked_bool)."""
    if llvm_nm_path is None or not llvm_nm_path.is_file():
        return (0, False)
    try:
        p = subprocess.run(
            [str(llvm_nm_path), "-C", "--defined-only", str(binary)],
            capture_output=True,
            text=True,
            errors="replace",
            timeout=45,
        )
        lines = p.stdout.splitlines()
        hits = 0
        for sym in FORBIDDEN_GUI_SYMBOLS:
            hits += sum(1 for ln in lines if sym in ln)
        return (hits, True)
    except Exception:
        return (0, False)


# ---------------------------------------------------------------------------
# Persistent Warm Stdio Daemon Client
# ---------------------------------------------------------------------------


class StdioDaemonClient:
    def __init__(self, binary: Path, project_dir: Optional[Path] = None, driver: str = "dummy") -> None:
        self.binary = binary
        self.project_dir = project_dir
        self.driver = driver
        self.proc: Optional[subprocess.Popen[bytes]] = None
        self._req_id = 0
        self._stderr_chunks: List[bytes] = []
        self._stderr_thread: Optional[threading.Thread] = None

    def _drain_stderr(self) -> None:
        assert self.proc is not None and self.proc.stderr is not None
        while True:
            chunk = self.proc.stderr.read(4096)
            if not chunk:
                break
            self._stderr_chunks.append(chunk)

    def start(self) -> None:
        cmd = [str(self.binary), "--headless", "--rendering-driver", self.driver]
        if self.project_dir is not None:
            cmd.extend(["--path", str(self.project_dir)])
        cmd.append("--daemon-stdio")
        self.proc = subprocess.Popen(
            cmd,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        self._stderr_chunks = []
        self._stderr_thread = threading.Thread(target=self._drain_stderr, daemon=True)
        self._stderr_thread.start()

    def send(self, ops: List[Dict[str, Any]], atomic: bool = True, content_length: bool = False) -> Dict[str, Any]:
        self._req_id += 1
        req = {"id": f"perf-{self._req_id}", "atomic": atomic, "ops": ops}
        return self.send_raw(req, content_length=content_length)

    def send_raw(self, payload: Dict[str, Any], content_length: bool = False) -> Dict[str, Any]:
        assert self.proc is not None and self.proc.stdin is not None and self.proc.stdout is not None
        body = json.dumps(payload, separators=(",", ":")).encode("utf-8")
        if content_length:
            frame = f"Content-Length: {len(body)}\r\n\r\n".encode("ascii") + body
            self.proc.stdin.write(frame)
            self.proc.stdin.flush()
            return self._read_framed()
        self.proc.stdin.write(body + b"\n")
        self.proc.stdin.flush()
        line = self.proc.stdout.readline()
        if not line:
            err = b"".join(self._stderr_chunks).decode("utf-8", errors="replace")
            raise RuntimeError(f"Daemon EOF before response. stderr={err[-1500:]}")
        return json.loads(line.decode("utf-8"))

    def _read_framed(self) -> Dict[str, Any]:
        assert self.proc is not None and self.proc.stdout is not None
        clen = -1
        while True:
            hdr = self.proc.stdout.readline()
            if not hdr:
                raise RuntimeError("Daemon EOF reading Content-Length header")
            s = hdr.decode("ascii", errors="replace").strip()
            if not s:
                break
            if s.lower().startswith("content-length:"):
                clen = int(s.split(":", 1)[1].strip())
        if clen <= 0:
            raise RuntimeError(f"Invalid Content-Length: {clen}")
        raw = self.proc.stdout.read(clen)
        return json.loads(raw.decode("utf-8"))

    def call(
        self,
        cmd: str,
        args: Optional[Dict[str, Any]] = None,
        expect_ok: bool = True,
        content_length: bool = False,
    ) -> Dict[str, Any]:
        resp = self.send([{"cmd": cmd, "args": args or {}}], content_length=content_length)
        if expect_ok and not resp.get("ok"):
            raise RuntimeError(
                f"Command '{cmd}' failed!\nArgs: {json.dumps(args)}\nResp: {json.dumps(resp, indent=2)}"
            )
        return resp

    def close(self) -> Tuple[int, str]:
        if self.proc is None:
            return (0, "")
        try:
            if self.proc.poll() is None and self.proc.stdin:
                try:
                    self.send([{"cmd": "system.shutdown", "args": {}}])
                except Exception:
                    pass
                self.proc.stdin.close()
        except Exception:
            pass
        try:
            self.proc.wait(timeout=20)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait(timeout=5)
        if self._stderr_thread is not None:
            self._stderr_thread.join(timeout=3.0)
        rc = self.proc.returncode or 0
        self.proc = None
        stderr_data = b"".join(self._stderr_chunks)
        return (rc, stderr_data.decode("utf-8", errors="replace"))


# ---------------------------------------------------------------------------
# Simulation Arena Scene Generator (Rich 3D + 2D HUD)
# ---------------------------------------------------------------------------

PLAYER_MOVER_GD = """extends CharacterBody3D

var ticks_moved := 0

func _physics_process(_delta: float) -> void:
\tif Input.is_action_pressed("move_right"):
\t\tvelocity.x = 3.0
\t\tticks_moved += 1
\telse:
\t\tvelocity.x = 0.0
\tmove_and_slide()
"""

SIM_ARENA_TSCN = """[gd_scene load_steps=11 format=3]

[ext_resource type="Script" path="res://scripts/player_mover.gd" id="1"]

[sub_resource type="ProceduralSkyMaterial" id="SkyMat"]
sky_top_color = Color(0.18, 0.36, 0.68, 1)
sky_horizon_color = Color(0.62, 0.76, 0.9, 1)
ground_bottom_color = Color(0.14, 0.16, 0.2, 1)

[sub_resource type="Sky" id="SkyRes"]
sky_material = SubResource("SkyMat")

[sub_resource type="Environment" id="EnvRes"]
background_mode = 2
sky = SubResource("SkyRes")
ambient_light_source = 3

[sub_resource type="BoxMesh" id="FloorMesh"]
size = Vector3(14, 0.5, 14)

[sub_resource type="StandardMaterial3D" id="FloorMat"]
albedo_color = Color(0.28, 0.32, 0.38, 1)

[sub_resource type="BoxShape3D" id="FloorShape"]
size = Vector3(14, 0.5, 14)

[sub_resource type="BoxMesh" id="CrateMesh"]
size = Vector3(1.2, 1.2, 1.2)

[sub_resource type="StandardMaterial3D" id="CrateMat"]
albedo_color = Color(0.92, 0.42, 0.14, 1)

[sub_resource type="BoxShape3D" id="CrateShape"]
size = Vector3(1.2, 1.2, 1.2)

[sub_resource type="SphereMesh" id="HeroMesh"]
radius = 0.65
height = 1.3

[sub_resource type="StandardMaterial3D" id="HeroMat"]
albedo_color = Color(0.12, 0.78, 0.72, 1)
roughness = 0.25

[sub_resource type="SphereShape3D" id="HeroShape"]
radius = 0.65

[node name="SimArena" type="Node3D"]

[node name="WorldEnvironment" type="WorldEnvironment" parent="."]
environment = SubResource("EnvRes")

[node name="Sun" type="DirectionalLight3D" parent="."]
transform = Transform3D(0.866, -0.353, 0.353, 0, 0.707, 0.707, -0.5, -0.612, 0.612, 0, 6, 0)
shadow_enabled = true

[node name="MainCamera" type="Camera3D" parent="."]
transform = Transform3D(1, 0, 0, 0, 0.906308, 0.422618, 0, -0.422618, 0.906308, 0.5, 3.6, 6.8)
current = true
fov = 50.0

[node name="Floor" type="StaticBody3D" parent="."]
position = Vector3(0, -0.25, 0)

[node name="FloorMesh" type="MeshInstance3D" parent="Floor"]
mesh = SubResource("FloorMesh")
surface_material_override/0 = SubResource("FloorMat")

[node name="FloorCol" type="CollisionShape3D" parent="Floor"]
shape = SubResource("FloorShape")

[node name="FallingCrate" type="RigidBody3D" parent="."]
position = Vector3(-1.6, 4.5, 0)

[node name="CrateMesh" type="MeshInstance3D" parent="FallingCrate"]
mesh = SubResource("CrateMesh")
surface_material_override/0 = SubResource("CrateMat")

[node name="CrateCol" type="CollisionShape3D" parent="FallingCrate"]
shape = SubResource("CrateShape")

[node name="Player" type="CharacterBody3D" parent="."]
position = Vector3(-1.0, 0.7, 0.6)
script = ExtResource("1")

[node name="HeroMesh" type="MeshInstance3D" parent="Player"]
mesh = SubResource("HeroMesh")
surface_material_override/0 = SubResource("HeroMat")

[node name="HeroCol" type="CollisionShape3D" parent="Player"]
shape = SubResource("HeroShape")

[node name="HUD" type="CanvasLayer" parent="."]

[node name="Banner" type="ColorRect" parent="HUD"]
offset_left = 12.0
offset_top = 12.0
offset_right = 212.0
offset_bottom = 44.0
color = Color(0.08, 0.1, 0.15, 0.85)

[node name="StatusLabel" type="Label" parent="HUD/Banner"]
offset_left = 10.0
offset_top = 5.0
offset_right = 195.0
offset_bottom = 29.0
text = "OBSCURA PERF SIM"
"""


# ---------------------------------------------------------------------------
# Benchmark Suites
# ---------------------------------------------------------------------------


def measure_single_boot(binary: Path, driver: str) -> Tuple[float, str, bool]:
    """Measure process spawn -> first system.ping JSON response, then system.shutdown."""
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

    version = ""
    try:
        assert proc.stdin is not None and proc.stdout is not None
        ping_req = (json.dumps({"id": "boot-ping", "ops": [{"cmd": "system.ping", "args": {}}]}) + "\n").encode("utf-8")
        proc.stdin.write(ping_req)
        proc.stdin.flush()

        first_line = proc.stdout.readline()
        boot_ms = (time.perf_counter() - t0) * 1000.0

        resp = json.loads(first_line.decode("utf-8", errors="replace").strip())
        if not resp.get("ok"):
            raise RuntimeError(f"Boot ping failed ({driver}): {resp}")
        if resp.get("results"):
            version = str(resp["results"][0].get("version", ""))

        quit_req = (json.dumps({"id": "boot-quit", "ops": [{"cmd": "system.shutdown", "args": {}}]}) + "\n").encode("utf-8")
        proc.stdin.write(quit_req)
        proc.stdin.flush()
        proc.stdin.close()

        proc.stdout.read()
        rc = proc.wait(timeout=20)
        t_err.join(timeout=5.0)
        if rc != 0:
            raise RuntimeError(f"Boot daemon ({driver}) exited with rc={rc}")
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait(timeout=5)

    stderr_txt = b"".join(stderr_chunks).decode("utf-8", errors="replace")
    leaked = detect_objectdb_leak(stderr_txt)
    return (boot_ms, version, leaked)


def run_tcp_ping_benchmark(binary: Path, proj_dir: Path, count: int) -> Tuple[List[float], bool]:
    """Start warm TCP socket daemon (--daemon-socket 127.0.0.1:0), ping N times, shut down."""
    disc_file = proj_dir / ".godot" / "agent_daemon.json"
    if disc_file.is_file():
        disc_file.unlink()

    proc = subprocess.Popen(
        [
            str(binary),
            "--headless",
            "--rendering-driver",
            "dummy",
            "--path",
            str(proj_dir),
            "--daemon-socket",
            "127.0.0.1:0",
        ],
        stdout=subprocess.DEVNULL,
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

    samples_ms: List[float] = []
    try:
        deadline = time.time() + 15.0
        while time.time() < deadline and not disc_file.is_file():
            if proc.poll() is not None:
                raise RuntimeError(f"TCP daemon exited early rc={proc.returncode}")
            time.sleep(0.02)
        if not disc_file.is_file():
            raise RuntimeError("TCP daemon discovery file .godot/agent_daemon.json was not created")

        disc = json.loads(disc_file.read_text(encoding="utf-8"))
        host = str(disc.get("host", "127.0.0.1"))
        port = int(disc["port"])

        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        sock.settimeout(15.0)
        try:
            sock.connect((host, port))
            rfile = sock.makefile("rb")
            # Warmup 2 pings
            for w in range(2):
                req = (json.dumps({"id": f"tcp-w-{w}", "ops": [{"cmd": "system.ping", "args": {}}]}, separators=(",", ":")) + "\n").encode("utf-8")
                sock.sendall(req)
                line = rfile.readline()
                if not line or not json.loads(line.decode("utf-8")).get("ok"):
                    raise RuntimeError(f"TCP warmup ping failed: {line!r}")

            for i in range(count):
                req = (json.dumps({"id": f"tcp-{i}", "ops": [{"cmd": "system.ping", "args": {}}]}, separators=(",", ":")) + "\n").encode("utf-8")
                t0 = time.perf_counter()
                sock.sendall(req)
                line = rfile.readline()
                dt_ms = (time.perf_counter() - t0) * 1000.0
                if not line:
                    raise RuntimeError("TCP daemon closed connection during ping benchmark")
                resp = json.loads(line.decode("utf-8"))
                if not resp.get("ok"):
                    raise RuntimeError(f"TCP ping failed: {resp}")
                samples_ms.append(dt_ms)

            # Graceful shutdown
            quit_req = (json.dumps({"id": "tcp-quit", "ops": [{"cmd": "system.shutdown", "args": {}}]}, separators=(",", ":")) + "\n").encode("utf-8")
            sock.sendall(quit_req)
            rfile.readline()
            rfile.close()
        finally:
            sock.close()

        rc = proc.wait(timeout=20)
        t_err.join(timeout=5.0)
        if rc != 0:
            raise RuntimeError(f"TCP daemon exited rc={rc}")
    finally:
        if proc.poll() is None:
            proc.kill()
            proc.wait(timeout=5)

    stderr_txt = b"".join(stderr_chunks).decode("utf-8", errors="replace")
    return (samples_ms, detect_objectdb_leak(stderr_txt))


def init_project_oneshot(binary: Path, proj_dir: Path) -> None:
    init_req = json.dumps(
        {
            "id": "perf-init",
            "ops": [
                {
                    "cmd": "project.init",
                    "args": {
                        "path": str(proj_dir),
                        "name": "ObscuraPerfBench",
                        "rendering_method": "forward_plus",
                        "viewport_width": 640,
                        "viewport_height": 480,
                    },
                }
            ],
        },
        separators=(",", ":"),
    )
    p = subprocess.run(
        [str(binary), "--headless", "--rendering-driver", "dummy", "--exec", init_req],
        capture_output=True,
        text=True,
        timeout=30,
    )
    if p.returncode != 0:
        raise RuntimeError(f"project.init failed rc={p.returncode}: {p.stdout}\n{p.stderr}")
    resp = json.loads(p.stdout.strip().splitlines()[-1])
    if not resp.get("ok"):
        raise RuntimeError(f"project.init returned ok=false: {resp}")


def run_first_capture_cold_benchmark(binary: Path, tmp_dir: Path) -> Tuple[float, bool]:
    """P5: Measure first 640x480 4-buffer sim.step_and_capture in a fresh temp project & fresh Vulkan daemon."""
    cold_proj = tmp_dir / "cold_cap_proj"
    cold_proj.mkdir(parents=True, exist_ok=True)
    init_project_oneshot(binary, cold_proj)

    (cold_proj / "scripts").mkdir(parents=True, exist_ok=True)
    (cold_proj / "scenes").mkdir(parents=True, exist_ok=True)
    (cold_proj / "scripts" / "player_mover.gd").write_text(PLAYER_MOVER_GD, encoding="utf-8")
    (cold_proj / "scenes" / "sim_arena.tscn").write_text(SIM_ARENA_TSCN, encoding="utf-8")

    cold_cap_dir = tmp_dir / "cold_captures"
    cold_cap_dir.mkdir(parents=True, exist_ok=True)

    daemon = StdioDaemonClient(binary, project_dir=cold_proj, driver="vulkan")
    daemon.start()
    try:
        daemon.call("system.ping", {})
        daemon.call(
            "project.set_input_map",
            {"action": "move_right", "deadzone": 0.2, "events": [{"type": "key", "keycode": "D"}]},
        )
        t0 = time.perf_counter()
        daemon.call(
            "sim.step_and_capture",
            {
                "scene_path": "res://scenes/sim_arena.tscn",
                "restart": True,
                "viewport_size": [640, 480],
                "seed": 1337,
                "ticks": 60,
                "fixed_dt": 1.0 / 60.0,
                "inputs": [
                    {"tick": 5, "type": "action_press", "action": "move_right"},
                    {"tick": 45, "type": "action_release", "action": "move_right"},
                ],
                "captures": ["rgb", "depth", "normal", "node_id_mask"],
                "output_dir": str(cold_cap_dir),
                "prefix": "cold_640x480",
                "depth_near": 0.1,
                "depth_far": 30.0,
            },
        )
        cold_ms = (time.perf_counter() - t0) * 1000.0
        daemon.call("sim.stop", {})
    finally:
        rc, stderr_text = daemon.close()
        leaked = detect_objectdb_leak(stderr_text)
        if rc != 0:
            print(f"[WARN] Cold capture daemon exited rc={rc}", file=sys.stderr)
    return (cold_ms, leaked)


def run_fs_owners_120files_benchmark(binary: Path, tmp_dir: Path, calls: int = 10) -> Tuple[List[float], bool]:
    """P3: Create a 120-file .tscn/.tres temp project, warm once, then measure median fs.owners across 10 calls."""
    fs_proj = tmp_dir / "fs_120_proj"
    fs_proj.mkdir(parents=True, exist_ok=True)
    init_project_oneshot(binary, fs_proj)
    populate_fs_120files_project(fs_proj)

    daemon = StdioDaemonClient(binary, project_dir=fs_proj, driver="dummy")
    daemon.start()
    samples_ms: List[float] = []
    try:
        daemon.call("system.ping", {})
        # Warm reverse-dependency graph once
        warm_res = daemon.call("fs.owners", {"path": "res://assets/shared_mat.tres"})["results"][0]
        warm_owners = warm_res.get("owners", [])
        if len(warm_owners) < 20:
            raise RuntimeError(f"Expected >=20 owners for shared_mat.tres in 120-file project, got {len(warm_owners)}")

        for _ in range(calls):
            t0 = time.perf_counter()
            res = daemon.call("fs.owners", {"path": "res://assets/shared_mat.tres"})["results"][0]
            dt_ms = (time.perf_counter() - t0) * 1000.0
            if len(res.get("owners", [])) != len(warm_owners):
                raise RuntimeError("fs.owners owner count mismatch across cached calls")
            samples_ms.append(dt_ms)
    finally:
        rc, stderr_text = daemon.close()
        leaked = detect_objectdb_leak(stderr_text)
        if rc != 0:
            print(f"[WARN] fs.owners 120-file daemon exited rc={rc}", file=sys.stderr)
    return (samples_ms, leaked)


CAPTURE_BASE_KEYS = (
    "physics_usec",
    "rgb_usec",
    "depth_usec",
    "normal_usec",
    "node_id_mask_usec",
    "total_usec",
)

CAPTURE_SUBPASS_KEYS = tuple(
    f"{p}_{stage}_usec"
    for p in ("rgb", "depth", "normal", "node_id_mask")
    for stage in ("gpu_readback", "encode", "stats")
)


def extract_timing_usec(res: Dict[str, Any]) -> Dict[str, Any]:
    t = res.get("timing_usec")
    if not isinstance(t, dict):
        t = {}
    out: Dict[str, Any] = {k: int(t.get(k, 0) or 0) for k in CAPTURE_BASE_KEYS}
    for k in CAPTURE_SUBPASS_KEYS:
        if k in t:
            out[k] = int(t.get(k, 0) or 0)
    # Preserve any additional numeric *_usec keys and optional hardware gpu_timestamps
    for k, v in t.items():
        if k in out:
            continue
        if k.endswith("_usec") and isinstance(v, (int, float)):
            out[k] = int(v)
        elif k == "gpu_timestamps" and v:
            out[k] = v
    return out


def median_timing_breakdown(items: List[Dict[str, Any]]) -> Dict[str, Any]:
    if not items:
        return {k: 0 for k in CAPTURE_BASE_KEYS}
    out: Dict[str, Any] = {
        k: int(round(statistics.median([int(it.get(k, 0) or 0) for it in items])))
        for k in CAPTURE_BASE_KEYS
    }
    extra_numeric_keys: List[str] = []
    for it in items:
        for k, v in it.items():
            if k not in out and k != "gpu_timestamps" and isinstance(v, (int, float)) and k not in extra_numeric_keys:
                extra_numeric_keys.append(k)
    for k in extra_numeric_keys:
        out[k] = int(round(statistics.median([int(it.get(k, 0) or 0) for it in items])))
    for it in reversed(items):
        if "gpu_timestamps" in it and it["gpu_timestamps"]:
            out["gpu_timestamps"] = it["gpu_timestamps"]
            break
    return out


def extract_daemon_telemetry(metrics_res: Dict[str, Any], trace_exported_events: int = 0) -> Dict[str, Any]:
    raw = metrics_res.get("daemon")
    if not isinstance(raw, dict):
        raw = {}
    by_cmd = raw.get("by_command")
    if not isinstance(by_cmd, dict):
        by_cmd = {}
    return {
        "requests_total": int(raw.get("requests_total", 0) or 0),
        "ops_total": int(raw.get("ops_total", 0) or 0),
        "errors_total": int(raw.get("errors_total", 0) or 0),
        "rollbacks_total": int(raw.get("rollbacks_total", 0) or 0),
        "parse_usec_total": int(raw.get("parse_usec_total", 0) or 0),
        "exec_usec_total": int(raw.get("exec_usec_total", 0) or 0),
        "serialize_usec_total": int(raw.get("serialize_usec_total", 0) or 0),
        "rollback_usec_total": int(raw.get("rollback_usec_total", 0) or 0),
        "trace_exported_events": int(trace_exported_events),
        "by_command": by_cmd,
    }


def extract_memory_snapshot(
    metrics_res: Dict[str, Any],
    fallback_rss_bytes: int,
    fallback_peak_rss_bytes: int,
) -> Dict[str, int]:
    mem = metrics_res.get("memory")
    if not isinstance(mem, dict):
        mem = {}
    rss = int(mem.get("process_rss_bytes", 0) or 0)
    peak_rss = int(mem.get("process_peak_rss_bytes", 0) or 0)
    if rss <= 0:
        rss = int(fallback_rss_bytes)
    if peak_rss <= 0:
        peak_rss = max(int(fallback_peak_rss_bytes), rss)
    return {
        "process_rss_bytes": rss,
        "process_peak_rss_bytes": peak_rss,
        "static_bytes": int(float(mem.get("static_bytes", 0) or 0)),
        "static_max_bytes": int(float(mem.get("static_max_bytes", 0) or 0)),
        "video_mem_bytes": int(float(mem.get("video_mem_bytes", 0) or 0)),
        "texture_mem_bytes": int(float(mem.get("texture_mem_bytes", 0) or 0)),
        "buffer_mem_bytes": int(float(mem.get("buffer_mem_bytes", 0) or 0)),
    }


def merge_memory_snapshots(a: Dict[str, int], b: Dict[str, int]) -> Dict[str, int]:
    keys = (
        "process_rss_bytes",
        "process_peak_rss_bytes",
        "static_bytes",
        "static_max_bytes",
        "video_mem_bytes",
        "texture_mem_bytes",
        "buffer_mem_bytes",
    )
    out: Dict[str, int] = {}
    for k in keys:
        if k in ("process_rss_bytes", "static_bytes"):
            out[k] = b.get(k, 0) if b.get(k, 0) > 0 else a.get(k, 0)
        else:
            out[k] = max(int(a.get(k, 0)), int(b.get(k, 0)))
    return out


def extract_objectdb_snapshot(odb_res: Dict[str, Any]) -> Dict[str, Any]:
    top_raw = odb_res.get("top_classes")
    if not isinstance(top_raw, list):
        top_raw = []
    return {
        "total_objects": int(odb_res.get("total_objects", odb_res.get("objectdb_count", 0)) or 0),
        "node_count": int(odb_res.get("node_count", 0) or 0),
        "orphan_node_count": int(odb_res.get("orphan_node_count", 0) or 0),
        "resource_count": int(odb_res.get("resource_count", 0) or 0),
        "top_classes": top_raw[:25],
    }


# ---------------------------------------------------------------------------
# Regression Gate Comparator & Report Builders
# ---------------------------------------------------------------------------


def load_baseline(path: Path) -> Dict[str, Any]:
    if not path.is_file():
        return {"schema_version": "1.0", "platform": "windows_x86_64", "metrics": {}}
    return json.loads(path.read_text(encoding="utf-8"))


def evaluate_metrics(
    raw_metrics: Dict[str, Dict[str, Any]],
    baseline_doc: Dict[str, Any],
    objectdb_leaks: int,
    forbidden_gui_symbols: int,
) -> Tuple[Dict[str, Dict[str, Any]], List[Dict[str, Any]], List[Dict[str, Any]], str]:
    base_metrics = baseline_doc.get("metrics", {})
    evaluated: Dict[str, Dict[str, Any]] = {}
    regressions: List[Dict[str, Any]] = []
    warnings: List[Dict[str, Any]] = []

    for name, m in raw_metrics.items():
        val = float(m["value"])
        p50 = float(m["p50"])
        p95 = float(m["p95"])
        mn = float(m["min"])
        unit = str(m["unit"])

        bcfg = base_metrics.get(name, {})
        slo_max = float(bcfg["slo_max"]) if "slo_max" in bcfg and bcfg["slo_max"] is not None else 0.0
        has_slo = "slo_max" in bcfg and bcfg["slo_max"] is not None
        base_val = float(bcfg.get("baseline", 0.0))
        warn_pct = float(bcfg.get("warn_pct", 20.0))
        fail_pct = float(bcfg.get("fail_pct", 40.0))
        noise_floor = float(bcfg.get("noise_floor", 0.0))

        if base_val > 0.0:
            delta_pct = round(((val - base_val) / base_val) * 100.0, 2)
        else:
            delta_pct = 0.0 if val == 0.0 else 100.0

        status = "PASS"
        reason = ""
        if has_slo and val > slo_max:
            status = "FAIL"
            reason = f"value {val:.3f} {unit} exceeded SLO max {slo_max:.3f} {unit}"
        elif bcfg:
            abs_delta = val - base_val
            if abs_delta > noise_floor:
                if base_val > 0.0:
                    if delta_pct > fail_pct:
                        status = "FAIL"
                        reason = f"regressed +{delta_pct:.2f}% vs baseline {base_val:.3f} {unit} (fail>{fail_pct:.1f}%)"
                    elif delta_pct > warn_pct:
                        status = "WARN"
                        reason = f"drifted +{delta_pct:.2f}% vs baseline {base_val:.3f} {unit} (warn>{warn_pct:.1f}%)"
                elif val > noise_floor:
                    status = "FAIL"
                    reason = f"non-zero value {val:.3f} {unit} vs zero baseline"

        entry = {
            "value": round(val, 3),
            "p50": round(p50, 3),
            "p95": round(p95, 3),
            "min": round(mn, 3),
            "unit": unit,
            "slo_max": round(slo_max, 3),
            "baseline": round(base_val, 3),
            "delta_pct": delta_pct,
            "status": status,
        }
        evaluated[name] = entry

        if status == "FAIL":
            regressions.append(
                {
                    "metric": name,
                    "value": entry["value"],
                    "baseline": entry["baseline"],
                    "slo_max": entry["slo_max"],
                    "delta_pct": delta_pct,
                    "unit": unit,
                    "reason": reason,
                }
            )
        elif status == "WARN":
            warnings.append(
                {
                    "metric": name,
                    "value": entry["value"],
                    "baseline": entry["baseline"],
                    "slo_max": entry["slo_max"],
                    "delta_pct": delta_pct,
                    "unit": unit,
                    "reason": reason,
                }
            )

    if objectdb_leaks > 0:
        regressions.append(
            {
                "metric": "objectdb_leaks_at_exit",
                "value": objectdb_leaks,
                "baseline": 0,
                "slo_max": 0,
                "delta_pct": 100.0,
                "unit": "count",
                "reason": f"{objectdb_leaks} daemon process(es) reported ObjectDB leaks on exit",
            }
        )
    if forbidden_gui_symbols > 0:
        regressions.append(
            {
                "metric": "forbidden_gui_symbols",
                "value": forbidden_gui_symbols,
                "baseline": 0,
                "slo_max": 0,
                "delta_pct": 100.0,
                "unit": "count",
                "reason": f"{forbidden_gui_symbols} forbidden GUI symbol(s) found via llvm-nm",
            }
        )

    if regressions:
        overall = "FAIL"
    elif warnings:
        overall = "WARN"
    else:
        overall = "PASS"
    return (evaluated, regressions, warnings, overall)


def update_baseline_file(baseline_path: Path, baseline_doc: Dict[str, Any], evaluated: Dict[str, Dict[str, Any]]) -> None:
    metrics_cfg = baseline_doc.setdefault("metrics", {})
    for name, m in evaluated.items():
        if name not in metrics_cfg:
            metrics_cfg[name] = {
                "unit": m["unit"],
                "slo_max": m["slo_max"] if m["slo_max"] > 0 else round(max(m["value"] * 3.0, 10.0), 3),
                "baseline": round(m["value"], 3),
                "warn_pct": 20.0,
                "fail_pct": 40.0,
                "noise_floor": 0.5 if m["unit"] == "ms" else 0.0,
            }
        else:
            if name == "objectdb_orphan_nodes":
                metrics_cfg[name]["baseline"] = 0.0
            else:
                metrics_cfg[name]["baseline"] = round(float(m["value"]), 3)
    baseline_doc["updated_utc"] = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    baseline_path.parent.mkdir(parents=True, exist_ok=True)
    baseline_path.write_text(json.dumps(baseline_doc, indent=2) + "\n", encoding="utf-8")


def render_markdown_summary(report: Dict[str, Any]) -> str:
    status = report["status"]
    badge = {"PASS": "PASS", "WARN": "WARN", "FAIL": "FAIL"}.get(status, status)
    b = report["binary"]
    s = report["summary"]
    h = report["host"]
    mem = report["memory_snapshot"]
    odb = report["objectdb_snapshot"]
    cb = report["capture_breakdown"]
    dt = report.get("daemon_telemetry", {})
    trace_events = int(dt.get("trace_exported_events", 0) or 0)

    lines: List[str] = [
        f"## Obscura Deploy Performance Gate — `{badge}`",
        "",
        f"- **Label:** `{report['label']}` | **Git SHA:** `{report['git_sha']}` | **UTC:** `{report['timestamp_utc']}`",
        f"- **Binary:** `{Path(b['path']).name}` ({b['size_bytes'] / (1024 * 1024):.2f} MB, SHA-256 `{b['sha256'][:12]}`, version `{b['version'] or 'unknown'}`)",
        f"- **Host:** `{h['os']}` ({h['cpu_count']} CPUs) | **GPU:** `{h['gpu_adapter']}`",
        f"- **Hygiene Gates:** Zero-GUI symbols = `{b['forbidden_gui_symbols']}` | ObjectDB exit leaks = `{s['objectdb_leaks']}` | Orphan nodes = `{odb['orphan_node_count']}` | Chrome Trace events = `{trace_events}`",
        f"- **Summary:** `{s['passed']}/{s['metrics_checked']}` PASS, `{s['warnings']}` WARN, `{s['regressions']}` FAIL",
        "",
        "### Benchmark Metrics",
        "",
        "| Metric | p50 | p95 | min | Baseline | Delta % | SLO Max | Status |",
        "| :--- | ---: | ---: | ---: | ---: | ---: | ---: | :---: |",
    ]

    for name, m in report["metrics"].items():
        u = m["unit"]
        delta_s = f"{m['delta_pct']:+.2f}%"
        slo_s = f"{m['slo_max']:.2f} {u}"
        lines.append(
            f"| `{name}` | {m['p50']:.3f} {u} | {m['p95']:.3f} {u} | {m['min']:.3f} {u} | "
            f"{m['baseline']:.3f} {u} | {delta_s} | {slo_s} | **{m['status']}** |"
        )

    if any(cb.get(res, {}).get("total_usec", 0) > 0 for res in ("640x480", "1280x720")):
        lines.extend(
            [
                "",
                "### Multi-Buffer GPU Capture Breakdown (median usec)",
                "",
                "| Resolution | Physics | RGB | Depth | Normal | Node ID Mask | Total |",
                "| :--- | ---: | ---: | ---: | ---: | ---: | ---: |",
            ]
        )
        for res_key in ("640x480", "1280x720"):
            r = cb.get(res_key, {})
            lines.append(
                f"| `{res_key}` | {r.get('physics_usec', 0):,} | {r.get('rgb_usec', 0):,} | "
                f"{r.get('depth_usec', 0):,} | {r.get('normal_usec', 0):,} | "
                f"{r.get('node_id_mask_usec', 0):,} | **{r.get('total_usec', 0):,}** |"
            )

    lines.extend(
        [
            "",
            "### Memory & ObjectDB Snapshot",
            "",
            f"- **Process RSS / Peak RSS:** `{mem['process_rss_bytes'] / (1024 * 1024):.1f} MB` / `{mem['process_peak_rss_bytes'] / (1024 * 1024):.1f} MB`",
            f"- **Godot Static / Static Max:** `{mem['static_bytes'] / (1024 * 1024):.1f} MB` / `{mem['static_max_bytes'] / (1024 * 1024):.1f} MB`",
            f"- **VRAM (Video / Texture / Buffer):** `{mem['video_mem_bytes'] / (1024 * 1024):.1f} MB` / `{mem['texture_mem_bytes'] / (1024 * 1024):.1f} MB` / `{mem['buffer_mem_bytes'] / (1024 * 1024):.1f} MB`",
            f"- **ObjectDB:** total=`{odb['total_objects']}`, nodes=`{odb['node_count']}`, orphans=`{odb['orphan_node_count']}`, resources=`{odb['resource_count']}`",
        ]
    )

    if report["regressions"]:
        lines.extend(["", "### Regressions (FAIL)", ""])
        for reg in report["regressions"]:
            lines.append(f"- **`{reg['metric']}`**: {reg['reason']}")

    if report["warnings"]:
        lines.extend(["", "### Warnings (WARN)", ""])
        for warn in report["warnings"]:
            lines.append(f"- **`{warn['metric']}`**: {warn['reason']}")

    lines.append("")
    return "\n".join(lines)


# ---------------------------------------------------------------------------
# Main Suite Orchestrator
# ---------------------------------------------------------------------------


def run_benchmark_suite(args: argparse.Namespace) -> int:
    binary = resolve_binary(args.bin)
    mode = args.mode
    baseline_path = Path(args.baseline).resolve()
    out_dir = Path(args.out_dir).resolve()
    out_dir.mkdir(parents=True, exist_ok=True)

    is_dummy_only = mode == "dummy-only"
    is_quick = mode == "quick"

    boot_dummy_runs = 3 if is_quick else 5
    boot_vulkan_runs = 0 if is_dummy_only else 3
    ping_count = 25 if is_quick else 50
    batch_iters = 2 if is_quick else 3
    tilemap_iters = 2 if is_quick else 3
    rollback_iters = 3 if is_quick else 5
    capture_iters = 2 if is_quick else 3
    export_iters = 2 if is_quick else 3

    label = args.label.strip() if args.label else f"{binary.stem}-{mode}"
    print(f"=== Obscura Perf Monitor | bin={binary} | mode={mode} | label={label} ===", flush=True)

    raw_metrics: Dict[str, Dict[str, Any]] = {}
    objectdb_leaks = 0
    binary_version = ""
    gpu_adapter = "dummy (headless)"

    # ------------------------------------------------------------------
    # Suite 1: Binary Hygiene & Footprint
    # ------------------------------------------------------------------
    size_bytes = binary.stat().st_size
    size_mb = round(size_bytes / (1024.0 * 1024.0), 3)
    bin_sha256 = sha256_file(binary)
    llvm_nm_path = find_llvm_nm(args.llvm_nm)
    forbidden_gui_symbols, gui_checked = check_forbidden_gui_symbols(binary, llvm_nm_path)
    raw_metrics["binary_size_mb"] = {
        "value": size_mb,
        "p50": size_mb,
        "p95": size_mb,
        "min": size_mb,
        "unit": "MB",
    }
    print(
        f"[Suite 1] binary_size={size_mb:.2f} MB | sha256={bin_sha256[:12]} | "
        f"forbidden_gui_symbols={forbidden_gui_symbols} (llvm-nm={'ok' if gui_checked else 'skipped'})",
        flush=True,
    )

    # ------------------------------------------------------------------
    # Suite 2: Warm Daemon Boot (dummy + vulkan)
    # ------------------------------------------------------------------
    dummy_boot_samples: List[float] = []
    for _ in range(boot_dummy_runs):
        ms, ver, leaked = measure_single_boot(binary, "dummy")
        dummy_boot_samples.append(ms)
        if ver and not binary_version:
            binary_version = ver
        if leaked:
            objectdb_leaks += 1
    raw_metrics["boot_dummy_ms"] = {**summarize_samples(dummy_boot_samples), "unit": "ms"}
    print(f"[Suite 2] boot_dummy_ms p50={raw_metrics['boot_dummy_ms']['p50']:.2f} ms (runs={boot_dummy_runs})", flush=True)

    if not is_dummy_only:
        vk_boot_samples: List[float] = []
        for _ in range(boot_vulkan_runs):
            ms, ver, leaked = measure_single_boot(binary, "vulkan")
            vk_boot_samples.append(ms)
            if ver and not binary_version:
                binary_version = ver
            if leaked:
                objectdb_leaks += 1
        raw_metrics["boot_vulkan_ms"] = {**summarize_samples(vk_boot_samples), "unit": "ms"}
        print(f"[Suite 2] boot_vulkan_ms p50={raw_metrics['boot_vulkan_ms']['p50']:.2f} ms (runs={boot_vulkan_runs})", flush=True)

    # ------------------------------------------------------------------
    # Suites 3, 4, 5, 6 inside isolated TemporaryDirectory
    # ------------------------------------------------------------------
    capture_breakdown: Dict[str, Dict[str, Any]] = {
        "640x480": {
            "physics_usec": 0,
            "rgb_usec": 0,
            "depth_usec": 0,
            "normal_usec": 0,
            "node_id_mask_usec": 0,
            "total_usec": 0,
        },
        "1280x720": {
            "physics_usec": 0,
            "rgb_usec": 0,
            "depth_usec": 0,
            "normal_usec": 0,
            "node_id_mask_usec": 0,
            "total_usec": 0,
        },
    }
    daemon_telemetry: Dict[str, Any] = {
        "requests_total": 0,
        "ops_total": 0,
        "errors_total": 0,
        "rollbacks_total": 0,
        "parse_usec_total": 0,
        "exec_usec_total": 0,
        "serialize_usec_total": 0,
        "rollback_usec_total": 0,
        "trace_exported_events": 0,
        "by_command": {},
    }
    memory_snapshot: Dict[str, int] = {
        "process_rss_bytes": 0,
        "process_peak_rss_bytes": 0,
        "static_bytes": 0,
        "static_max_bytes": 0,
        "video_mem_bytes": 0,
        "texture_mem_bytes": 0,
        "buffer_mem_bytes": 0,
    }
    objectdb_snapshot: Dict[str, Any] = {
        "total_objects": 0,
        "node_count": 0,
        "orphan_node_count": 0,
        "resource_count": 0,
        "top_classes": [],
    }

    with tempfile.TemporaryDirectory(prefix="obscura_perf_") as tmp_str:
        tmp_dir = Path(tmp_str)
        proj_dir = tmp_dir / "bench_proj"
        proj_dir.mkdir(parents=True, exist_ok=True)
        init_project_oneshot(binary, proj_dir)

        # Suite 3a: Warm TCP Socket ping benchmark (dedicated clean daemon)
        tcp_samples, tcp_leaked = run_tcp_ping_benchmark(binary, proj_dir, ping_count)
        if tcp_leaked:
            objectdb_leaks += 1
        raw_metrics["ping_tcp_socket_p50_ms"] = {**summarize_samples(tcp_samples, use_p95_as_value=False), "unit": "ms"}
        raw_metrics["ping_tcp_socket_p95_ms"] = {**summarize_samples(tcp_samples, use_p95_as_value=True), "unit": "ms"}
        print(
            f"[Suite 3] tcp_ping p50={raw_metrics['ping_tcp_socket_p50_ms']['p50']:.3f} ms | "
            f"p95={raw_metrics['ping_tcp_socket_p95_ms']['p95']:.3f} ms",
            flush=True,
        )

        # P3 benchmark: fs.owners incremental reverse-dependency graph on 120-file project
        fs_owners_samples, fs_leaked = run_fs_owners_120files_benchmark(binary, tmp_dir, calls=10)
        if fs_leaked:
            objectdb_leaks += 1
        raw_metrics["fs_owners_120files_ms"] = {**summarize_samples(fs_owners_samples), "unit": "ms"}
        print(
            f"[Suite P3] fs_owners_120files_ms p50={raw_metrics['fs_owners_120files_ms']['p50']:.3f} ms "
            f"(p95={raw_metrics['fs_owners_120files_ms']['p95']:.3f} ms)",
            flush=True,
        )

        # P5 benchmark: first cold 640x480 4-buffer capture in a fresh temp project & daemon
        if not is_dummy_only:
            cold_ms, cold_leaked = run_first_capture_cold_benchmark(binary, tmp_dir)
            if cold_leaked:
                objectdb_leaks += 1
            raw_metrics["first_capture_cold_ms"] = {**summarize_samples([cold_ms]), "unit": "ms"}
            print(f"[Suite P5] first_capture_cold_ms={raw_metrics['first_capture_cold_ms']['p50']:.2f} ms", flush=True)

        # Persistent warm stdio daemon for Suites 3 (stdio), 5 (sim+capture), 4 (authoring), 6 (export)
        # Running Suite 5 & objectdb_snapshot BEFORE Suite 4/6 ensures off-tree EditorFileSystem/EditorExport
        # singletons do not cause false-positive orphan_node_count while still gathering full daemon_telemetry
        # across all commands at the end of the session.
        session_driver = "dummy" if is_dummy_only else "vulkan"
        daemon = StdioDaemonClient(binary, project_dir=proj_dir, driver=session_driver)
        daemon.start()
        peak_rss_fallback = 0
        rss_fallback = 0
        try:
            # Warmup pings
            for _ in range(2):
                p_resp = daemon.call("system.ping", {})
                if not binary_version and p_resp.get("results"):
                    binary_version = str(p_resp["results"][0].get("version", ""))

            # Suite 3b: Stdio NDJSON ping x50
            ndjson_samples: List[float] = []
            for _ in range(ping_count):
                t0 = time.perf_counter()
                daemon.call("system.ping", {}, content_length=False)
                ndjson_samples.append((time.perf_counter() - t0) * 1000.0)
            raw_metrics["ping_stdio_ndjson_p50_ms"] = {**summarize_samples(ndjson_samples), "unit": "ms"}

            # Suite 3c: Stdio Content-Length ping x50
            cl_samples: List[float] = []
            for _ in range(ping_count):
                t0 = time.perf_counter()
                daemon.call("system.ping", {}, content_length=True)
                cl_samples.append((time.perf_counter() - t0) * 1000.0)
            raw_metrics["ping_stdio_content_length_p50_ms"] = {**summarize_samples(cl_samples), "unit": "ms"}

            # Suite 3d: 50-op atomic scene.patch batch
            batch_samples: List[float] = []
            for it in range(batch_iters):
                scene_p = f"res://scenes/batch_bench_{it}.tscn"
                daemon.call("scene.create", {"path": scene_p, "root_class": "Node3D", "root_name": "BatchRoot"})
                ops = [
                    {
                        "cmd": "scene.patch",
                        "args": {
                            "path": scene_p,
                            "ops": [
                                {
                                    "op": "add_node",
                                    "parent": ".",
                                    "name": f"Item_{i}",
                                    "type": "Node3D",
                                    "properties": {"position": [float(i), 0.0, 0.0]},
                                }
                            ],
                        },
                    }
                    for i in range(50)
                ]
                t0 = time.perf_counter()
                resp = daemon.send(ops, atomic=True)
                dt_ms = (time.perf_counter() - t0) * 1000.0
                if not resp.get("ok"):
                    raise RuntimeError(f"50-op batch scene.patch failed: {resp}")
                batch_samples.append(dt_ms)
            raw_metrics["batch_scene_patch_50ops_ms"] = {**summarize_samples(batch_samples), "unit": "ms"}

            # Suite 3e: Atomic INVALID_PROPERTY_TYPE rollback
            daemon.call("scene.create", {"path": "res://scenes/rb_base.tscn", "root_class": "Node3D", "root_name": "RbBase"})
            rollback_samples: List[float] = []
            for it in range(rollback_iters):
                ghost_path = f"res://scenes/rb_ghost_{it}.tscn"
                rb_ops = [
                    {"cmd": "scene.create", "args": {"path": ghost_path, "root_class": "Node3D"}},
                    {"cmd": "project.set_settings", "args": {"key": "application/config/name", "value": "ROLLBACK_TEST"}},
                    {
                        "cmd": "scene.patch",
                        "args": {
                            "path": "res://scenes/rb_base.tscn",
                            "ops": [{"op": "add_node", "parent": ".", "name": f"Tmp_{it}", "type": "Node3D"}],
                        },
                    },
                    {
                        "cmd": "scene.patch",
                        "args": {
                            "path": "res://scenes/rb_base.tscn",
                            "ops": [{"op": "set_properties", "node": ".", "properties": {"position": "not_a_vector3"}}],
                        },
                    },
                ]
                t0 = time.perf_counter()
                resp = daemon.send(rb_ops, atomic=True)
                dt_ms = (time.perf_counter() - t0) * 1000.0
                if resp.get("ok") is not False:
                    raise RuntimeError(f"Expected atomic rollback failure, got ok=true: {resp}")
                diags = resp.get("diagnostics", [])
                if not diags or diags[0].get("code") != "INVALID_PROPERTY_TYPE":
                    raise RuntimeError(f"Expected INVALID_PROPERTY_TYPE, got: {diags}")
                if (proj_dir / "scenes" / f"rb_ghost_{it}.tscn").exists():
                    raise RuntimeError("Atomic rollback failed: ghost scene was not removed")
                rollback_samples.append(dt_ms)
            raw_metrics["atomic_rollback_ms"] = {**summarize_samples(rollback_samples), "unit": "ms"}
            print(
                f"[Suite 3] ndjson_ping={raw_metrics['ping_stdio_ndjson_p50_ms']['p50']:.3f} ms | "
                f"cl_ping={raw_metrics['ping_stdio_content_length_p50_ms']['p50']:.3f} ms | "
                f"batch50={raw_metrics['batch_scene_patch_50ops_ms']['p50']:.2f} ms | "
                f"rollback={raw_metrics['atomic_rollback_ms']['p50']:.2f} ms",
                flush=True,
            )

            # ------------------------------------------------------------------
            # Suite 5: Simulation & GPU Multi-Buffer Capture (skipped in dummy-only)
            # ------------------------------------------------------------------
            if not is_dummy_only:
                daemon.call(
                    "project.set_input_map",
                    {"action": "move_right", "deadzone": 0.2, "events": [{"type": "key", "keycode": "D"}]},
                )
                daemon.call("script.create", {"path": "res://scripts/player_mover.gd", "content": PLAYER_MOVER_GD})
                sim_scene_file = proj_dir / "scenes" / "sim_arena.tscn"
                sim_scene_file.parent.mkdir(parents=True, exist_ok=True)
                sim_scene_file.write_text(SIM_ARENA_TSCN, encoding="utf-8")
                daemon.call("project.set_settings", {"key": "application/run/main_scene", "value": "res://scenes/sim_arena.tscn"})

                # 5a: sim.step 240 unlocked ticks
                sim_step_samples: List[float] = []
                for it in range(capture_iters):
                    daemon.call(
                        "sim.start",
                        {"scene_path": "res://scenes/sim_arena.tscn", "viewport_size": [640, 480], "seed": 1337 + it},
                    )
                    t0 = time.perf_counter()
                    daemon.call(
                        "sim.step",
                        {
                            "ticks": 240,
                            "fixed_dt": 1.0 / 60.0,
                            "inputs": [
                                {"tick": 10, "type": "action_press", "action": "move_right"},
                                {"tick": 180, "type": "action_release", "action": "move_right"},
                            ],
                        },
                    )
                    sim_step_samples.append((time.perf_counter() - t0) * 1000.0)
                    daemon.call("sim.stop", {})
                raw_metrics["sim_step_240ticks_ms"] = {**summarize_samples(sim_step_samples), "unit": "ms"}

                # 5b: sim.step_and_capture at 640x480 and 1280x720 (rgb, depth, normal, node_id_mask)
                cap_out_dir = tmp_dir / "captures"
                cap_out_dir.mkdir(parents=True, exist_ok=True)

                for res_w, res_h, m_key in (
                    (640, 480, "sim_capture_640x480_4buf_ms"),
                    (1280, 720, "sim_capture_1280x720_4buf_ms"),
                ):
                    res_label = f"{res_w}x{res_h}"
                    cap_samples: List[float] = []
                    breakdowns: List[Dict[str, int]] = []
                    for it in range(capture_iters):
                        t0 = time.perf_counter()
                        c_resp = daemon.call(
                            "sim.step_and_capture",
                            {
                                "scene_path": "res://scenes/sim_arena.tscn",
                                "restart": True,
                                "viewport_size": [res_w, res_h],
                                "seed": 1337,
                                "ticks": 60,
                                "fixed_dt": 1.0 / 60.0,
                                "inputs": [
                                    {"tick": 5, "type": "action_press", "action": "move_right"},
                                    {"tick": 45, "type": "action_release", "action": "move_right"},
                                ],
                                "captures": ["rgb", "depth", "normal", "node_id_mask"],
                                "output_dir": str(cap_out_dir),
                                "prefix": f"cap_{res_label}_{it}",
                                "depth_near": 0.1,
                                "depth_far": 30.0,
                            },
                        )
                        cap_samples.append((time.perf_counter() - t0) * 1000.0)
                        c_res = c_resp["results"][0] if c_resp.get("results") else {}
                        breakdowns.append(extract_timing_usec(c_res))

                    raw_metrics[m_key] = {**summarize_samples(cap_samples), "unit": "ms"}
                    capture_breakdown[res_label] = median_timing_breakdown(breakdowns)

                # Grab live GPU VRAM + RSS while viewport is active (right after 1280x720 capture)
                rss_now, peak_now = get_child_process_rss_bytes(daemon.proc)
                rss_fallback = max(rss_fallback, rss_now)
                peak_rss_fallback = max(peak_rss_fallback, peak_now)

                mid_metrics = daemon.call("debug.get_metrics", {})["results"][0]
                render_info = mid_metrics.get("render", {})
                if isinstance(render_info, dict) and render_info.get("video_adapter"):
                    gpu_adapter = str(render_info["video_adapter"])
                memory_snapshot = merge_memory_snapshots(
                    memory_snapshot,
                    extract_memory_snapshot(mid_metrics, rss_now, peak_now),
                )

                daemon.call("sim.stop", {})
                print(
                    f"[Suite 5] sim_240t={raw_metrics['sim_step_240ticks_ms']['p50']:.2f} ms | "
                    f"cap_640x480={raw_metrics['sim_capture_640x480_4buf_ms']['p50']:.2f} ms | "
                    f"cap_1280x720={raw_metrics['sim_capture_1280x720_4buf_ms']['p50']:.2f} ms | "
                    f"gpu={gpu_adapter}",
                    flush=True,
                )

            # Capture ObjectDB snapshot right after sim.stop (clean baseline before EditorFileSystem/EditorExport)
            odb_res = daemon.call("debug.objectdb_snapshot", {"include_objects": False})["results"][0]
            objectdb_snapshot = extract_objectdb_snapshot(odb_res)

            # ------------------------------------------------------------------
            # Suite 4: Authoring Pipeline (end-to-end)
            # ------------------------------------------------------------------
            assets_dir = proj_dir / "assets"
            generate_bench_assets(assets_dir)

            t_auth0 = time.perf_counter()
            daemon.call(
                "project.init",
                {
                    "path": str(proj_dir),
                    "name": "ObscuraPerfAuthoring",
                    "rendering_method": "forward_plus",
                    "viewport_width": 640,
                    "viewport_height": 480,
                },
            )
            daemon.call("asset.scan", {"deterministic_uid": True, "full": True})
            for asset_path in (
                "res://assets/tileset_atlas.png",
                "res://assets/prop.glb",
                "res://assets/sfx.wav",
            ):
                imp = daemon.call("asset.import", {"path": asset_path, "deterministic_uid": True})["results"][0]
                if not str(imp.get("uid", "")).startswith("uid://"):
                    raise RuntimeError(f"Missing deterministic uid on import of {asset_path}: {imp}")

            daemon.call("resource.create", {"path": "res://assets/bench_box.tres", "class": "BoxMesh", "properties": {"size": [2.0, 2.0, 2.0]}})
            daemon.call("resource.create", {"path": "res://assets/bench_floor.tres", "class": "BoxMesh", "properties": {"size": [10.0, 0.5, 10.0]}})
            daemon.call("resource.create", {"path": "res://assets/bench_nav3d.tres", "class": "NavigationMesh"})
            daemon.call("scene.create", {"path": "res://scenes/auth_3d.tscn", "root_class": "Node3D", "root_name": "Auth3D"})
            daemon.call(
                "scene.patch",
                {
                    "path": "res://scenes/auth_3d.tscn",
                    "ops": [
                        {"op": "add_node", "parent": ".", "name": "Nav3D", "type": "NavigationRegion3D", "properties": {"navigation_mesh": "res://assets/bench_nav3d.tres"}},
                        {"op": "add_node", "parent": "Nav3D", "name": "Floor", "type": "MeshInstance3D", "properties": {"mesh": "res://assets/bench_floor.tres", "position": [0.0, -0.25, 0.0]}},
                        {"op": "add_node", "parent": "Nav3D", "name": "Pillar", "type": "MeshInstance3D", "properties": {"mesh": "res://assets/bench_box.tres", "position": [0.0, 1.0, 0.0]}},
                    ],
                },
            )
            daemon.call(
                "geom.mesh_create_vhacd_collisions",
                {"scene_path": "res://scenes/auth_3d.tscn", "node_path": "Nav3D/Pillar", "max_convex_hulls": 4, "resolution": 10000},
            )
            daemon.call(
                "geom.mesh_unwrap_uv2",
                {
                    "scene_path": "res://scenes/auth_3d.tscn",
                    "node_path": "Nav3D/Pillar",
                    "output_mesh_path": "res://assets/bench_box_uv2.tres",
                    "texel_size": 0.2,
                    "convert_primitive_to_array_mesh": True,
                },
            )
            daemon.call(
                "tileset.create",
                {"path": "res://assets/bench_tiles.tres", "tile_size": [32, 32], "physics_layers": 1, "navigation_layers": 1},
            )
            daemon.call(
                "tileset.auto_slice_atlas",
                {
                    "tileset_path": "res://assets/bench_tiles.tres",
                    "texture_path": "res://assets/tileset_atlas.png",
                    "source_id": 0,
                    "texture_region_size": [32, 32],
                },
            )
            daemon.call(
                "tileset.configure_terrains",
                {
                    "tileset_path": "res://assets/bench_tiles.tres",
                    "terrain_sets": [{"mode": "match_corners_and_sides", "terrains": [{"name": "Grass", "color": [0.2, 0.8, 0.3, 1.0]}]}],
                    "tile_assignments": [
                        {
                            "source_id": 0,
                            "atlas_coords": [0, 0],
                            "terrain_set": 0,
                            "terrain": 0,
                            "peering_bits": {"top_side": 0, "bottom_side": 0, "left_side": 0, "right_side": 0},
                        },
                        {"source_id": 0, "atlas_coords": [1, 0], "terrain_set": 0, "terrain": 0},
                    ],
                },
            )
            daemon.call("scene.create", {"path": "res://scenes/auth_2d.tscn", "root_class": "Node2D", "root_name": "Auth2D"})
            daemon.call(
                "scene.patch",
                {
                    "path": "res://scenes/auth_2d.tscn",
                    "ops": [{"op": "add_node", "parent": ".", "name": "Ground", "type": "TileMapLayer", "properties": {"tile_set": "res://assets/bench_tiles.tres"}}],
                },
            )
            daemon.call(
                "tilemap.paint_terrain",
                {
                    "scene_path": "res://scenes/auth_2d.tscn",
                    "node_path": "Ground",
                    "mode": "rect",
                    "rect": [0, 0, 6, 4],
                    "terrain_set": 0,
                    "terrain": 0,
                },
            )
            daemon.call(
                "bake.navigation_mesh_3d",
                {"scene_path": "res://scenes/auth_3d.tscn", "node_path": "Nav3D", "output_path": "res://assets/baked_nav3d.tres"},
            )
            auth_ms = (time.perf_counter() - t_auth0) * 1000.0
            raw_metrics["authoring_pipeline_ms"] = {**summarize_samples([auth_ms]), "unit": "ms"}
            print(f"[Suite 4] authoring_pipeline_ms={raw_metrics['authoring_pipeline_ms']['p50']:.2f} ms", flush=True)

            # ------------------------------------------------------------------
            # Suite 3f: 2,000-cell tilemap.set_cells large JSON payload
            # (reuses bench_tiles.tres created in Suite 4)
            # ------------------------------------------------------------------
            cells_2000 = [
                {"pos": [x, y], "source_id": 0, "atlas_coords": [x & 1, y & 1], "alternative_tile": 0}
                for y in range(50)
                for x in range(40)
            ]
            tilemap_samples: List[float] = []
            for it in range(tilemap_iters):
                tm_scene = f"res://scenes/tm_large_{it}.tscn"
                daemon.call("scene.create", {"path": tm_scene, "root_class": "Node2D", "root_name": "LargeTM"})
                daemon.call(
                    "scene.patch",
                    {
                        "path": tm_scene,
                        "ops": [{"op": "add_node", "parent": ".", "name": "Layer", "type": "TileMapLayer", "properties": {"tile_set": "res://assets/bench_tiles.tres"}}],
                    },
                )
                t0 = time.perf_counter()
                tm_resp = daemon.call(
                    "tilemap.set_cells",
                    {"scene_path": tm_scene, "node_path": "Layer", "cells": cells_2000},
                )
                dt_ms = (time.perf_counter() - t0) * 1000.0
                if int(tm_resp["results"][0].get("set_count", 0)) != 2000:
                    raise RuntimeError(f"Expected 2000 cells set, got: {tm_resp}")
                tilemap_samples.append(dt_ms)
            raw_metrics["large_payload_tilemap_2000cells_ms"] = {**summarize_samples(tilemap_samples), "unit": "ms"}
            print(
                f"[Suite 3] large_payload_tilemap_2000cells_ms p50={raw_metrics['large_payload_tilemap_2000cells_ms']['p50']:.2f} ms",
                flush=True,
            )

            # ------------------------------------------------------------------
            # Suite 6: Standalone project.export_pack
            # (Runs before P2/P7 extra assets so packed project contents stay
            # 100% identical to Wave 1 for apples-to-apples 3-wave comparison.)
            # ------------------------------------------------------------------
            export_dir = tmp_dir / "exported"
            export_dir.mkdir(parents=True, exist_ok=True)
            daemon.call(
                "project.export_preset_upsert",
                {
                    "name": "Windows Desktop",
                    "platform": "Windows Desktop",
                    "export_path": str(export_dir / "bench.exe"),
                    "runnable": True,
                    "embed_pck": True,
                },
            )
            export_samples: List[float] = []
            for it in range(export_iters):
                pck_path = export_dir / f"bench_{it}.pck"
                t0 = time.perf_counter()
                daemon.call("project.export_pack", {"preset": "Windows Desktop", "output_path": str(pck_path), "debug": True})
                dt_ms = (time.perf_counter() - t0) * 1000.0
                if not pck_path.is_file() or pck_path.stat().st_size <= 0:
                    raise RuntimeError(f"Exported .pck missing or empty: {pck_path}")
                export_samples.append(dt_ms)
            raw_metrics["export_pack_ms"] = {**summarize_samples(export_samples), "unit": "ms"}
            print(f"[Suite 6] export_pack_ms p50={raw_metrics['export_pack_ms']['p50']:.2f} ms", flush=True)

            # ------------------------------------------------------------------
            # Suite P2/P7: 2,000-cell tilemap.set_cells using flat cells_flat array
            # (gracefully skipped if binary does not support cells_flat)
            # ------------------------------------------------------------------
            cells_flat_2000: List[int] = []
            for y in range(50):
                for x in range(40):
                    cells_flat_2000.extend((x, y, 0, x & 1, y & 1, 0))
            flat_samples: List[float] = []
            flat_supported = True
            for it in range(tilemap_iters):
                tm_flat_scene = f"res://scenes/tm_flat_{it}.tscn"
                daemon.call("scene.create", {"path": tm_flat_scene, "root_class": "Node2D", "root_name": "FlatTM"})
                daemon.call(
                    "scene.patch",
                    {
                        "path": tm_flat_scene,
                        "ops": [{"op": "add_node", "parent": ".", "name": "Layer", "type": "TileMapLayer", "properties": {"tile_set": "res://assets/bench_tiles.tres"}}],
                    },
                )
                t0 = time.perf_counter()
                flat_resp = daemon.call(
                    "tilemap.set_cells",
                    {"scene_path": tm_flat_scene, "node_path": "Layer", "cells_flat": cells_flat_2000},
                    expect_ok=False,
                )
                dt_ms = (time.perf_counter() - t0) * 1000.0
                if not flat_resp.get("ok"):
                    flat_supported = False
                    break
                if int(flat_resp["results"][0].get("set_count", 0)) != 2000:
                    raise RuntimeError(f"Expected 2000 flat cells set, got: {flat_resp}")
                flat_samples.append(dt_ms)
            if flat_supported and flat_samples:
                raw_metrics["bulk_tilemap_flat_2000cells_ms"] = {**summarize_samples(flat_samples), "unit": "ms"}
                print(
                    f"[Suite P2/P7] bulk_tilemap_flat_2000cells_ms p50={raw_metrics['bulk_tilemap_flat_2000cells_ms']['p50']:.2f} ms",
                    flush=True,
                )
            else:
                print("[Suite P2/P7] bulk_tilemap_flat_2000cells_ms skipped (binary does not support cells_flat)", flush=True)

            # ------------------------------------------------------------------
            # Suite P7: asset.slice_sprite_sheet (autoslice) + tileset.merge_atlases
            # ------------------------------------------------------------------
            generate_p7_sprite_and_atlas_assets(assets_dir)
            daemon.call("asset.scan", {"deterministic_uid": True, "full": False})
            for p7_asset in (
                "res://assets/multi_sprites.png",
                "res://assets/merge_atlas_a.png",
                "res://assets/merge_atlas_b.png",
            ):
                daemon.call("asset.import", {"path": p7_asset, "deterministic_uid": True})

            p7_samples: List[float] = []
            for it in range(tilemap_iters):
                ts_merge_path = f"res://assets/p7_merge_ts_{it}.tres"
                daemon.call("tileset.create", {"path": ts_merge_path, "tile_size": [32, 32], "physics_layers": 1})
                daemon.call(
                    "tileset.auto_slice_atlas",
                    {
                        "tileset_path": ts_merge_path,
                        "texture_path": "res://assets/merge_atlas_a.png",
                        "source_id": 0,
                        "texture_region_size": [32, 32],
                    },
                )
                daemon.call(
                    "tileset.auto_slice_atlas",
                    {
                        "tileset_path": ts_merge_path,
                        "texture_path": "res://assets/merge_atlas_b.png",
                        "source_id": 1,
                        "texture_region_size": [32, 32],
                    },
                )

                t0 = time.perf_counter()
                sl_res = daemon.call(
                    "asset.slice_sprite_sheet",
                    {
                        "texture_path": "res://assets/multi_sprites.png",
                        "mode": "autoslice",
                        "alpha_threshold": 0.05,
                        "min_size": 4,
                        "output_path": f"res://assets/p7_autoslice_{it}.tres",
                    },
                )["results"][0]
                daemon.call(
                    "tileset.merge_atlases",
                    {
                        "tileset_path": ts_merge_path,
                        "output_texture_path": f"res://assets/p7_merged_{it}.png",
                        "source_ids": [0, 1],
                        "delete_originals": False,
                    },
                )
                dt_ms = (time.perf_counter() - t0) * 1000.0
                if not (proj_dir / "assets" / f"p7_merged_{it}.png").is_file():
                    raise RuntimeError(f"Expected merged atlas p7_merged_{it}.png to exist (slice={sl_res})")
                p7_samples.append(dt_ms)
            raw_metrics["tileset_autoslice_merge_ms"] = {**summarize_samples(p7_samples), "unit": "ms"}
            print(
                f"[Suite P7] tileset_autoslice_merge_ms p50={raw_metrics['tileset_autoslice_merge_ms']['p50']:.2f} ms",
                flush=True,
            )

            # Final debug.get_metrics snapshot: captures full daemon_telemetry across all suites + peak RSS + P4 Chrome Trace
            rss_end, peak_end = get_child_process_rss_bytes(daemon.proc)
            rss_fallback = max(rss_fallback, rss_end)
            peak_rss_fallback = max(peak_rss_fallback, peak_end)

            trace_out_path = tmp_dir / "obscura_chrome_trace.json"
            trace_exported_events = 0
            end_resp = daemon.call(
                "debug.get_metrics",
                {"export_trace_path": str(trace_out_path), "clear_trace": False},
                expect_ok=False,
            )
            if not end_resp.get("ok"):
                # Backward-compatible fallback for pre-P4 binaries that reject unknown args
                end_resp = daemon.call("debug.get_metrics", {})
            end_metrics = end_resp["results"][0]

            if trace_out_path.is_file():
                trace_doc = json.loads(trace_out_path.read_text(encoding="utf-8"))
                trace_events = trace_doc.get("traceEvents")
                if not isinstance(trace_events, list):
                    raise RuntimeError(f"Invalid Chrome Trace JSON at {trace_out_path}: missing traceEvents list")
                trace_exported_events = len(trace_events)
                if trace_exported_events <= 0:
                    raise RuntimeError(f"Exported Chrome Trace at {trace_out_path} had 0 traceEvents")
                print(f"[Suite P4] Chrome Trace verified: {trace_exported_events} traceEvents exported", flush=True)
            else:
                reported_trace_n = int(end_metrics.get("trace_exported_events", 0) or 0)
                if reported_trace_n > 0:
                    raise RuntimeError(
                        f"debug.get_metrics reported trace_exported_events={reported_trace_n} but {trace_out_path} was not written"
                    )

            render_end = end_metrics.get("render", {})
            if isinstance(render_end, dict) and render_end.get("video_adapter") and gpu_adapter == "dummy (headless)":
                gpu_adapter = str(render_end["video_adapter"])

            daemon_telemetry = extract_daemon_telemetry(end_metrics, trace_exported_events=trace_exported_events)
            memory_snapshot = merge_memory_snapshots(
                memory_snapshot,
                extract_memory_snapshot(end_metrics, rss_end, peak_rss_fallback),
            )
        finally:
            rc, stderr_text = daemon.close()
            if detect_objectdb_leak(stderr_text):
                objectdb_leaks += 1
            if rc != 0:
                print(f"[WARN] Persistent benchmark daemon exited rc={rc}", file=sys.stderr)

    # Derived memory & ObjectDB metrics
    peak_rss_mb = round(memory_snapshot["process_peak_rss_bytes"] / (1024.0 * 1024.0), 3)
    raw_metrics["peak_rss_mb"] = {
        "value": peak_rss_mb,
        "p50": peak_rss_mb,
        "p95": peak_rss_mb,
        "min": peak_rss_mb,
        "unit": "MB",
    }
    orphan_count = float(objectdb_snapshot["orphan_node_count"])
    raw_metrics["objectdb_orphan_nodes"] = {
        "value": orphan_count,
        "p50": orphan_count,
        "p95": orphan_count,
        "min": orphan_count,
        "unit": "count",
    }

    # ------------------------------------------------------------------
    # Regression Gate Comparison & Outputs
    # ------------------------------------------------------------------
    baseline_doc = load_baseline(baseline_path)
    evaluated_metrics, regressions, warnings, overall_status = evaluate_metrics(
        raw_metrics,
        baseline_doc,
        objectdb_leaks=objectdb_leaks,
        forbidden_gui_symbols=forbidden_gui_symbols,
    )

    if args.update_baseline:
        update_baseline_file(baseline_path, baseline_doc, evaluated_metrics)
        print(f"[BASELINE] Updated {baseline_path}", flush=True)
        # Re-evaluate against updated baseline so report reflects calibrated baseline
        evaluated_metrics, regressions, warnings, overall_status = evaluate_metrics(
            raw_metrics,
            baseline_doc,
            objectdb_leaks=objectdb_leaks,
            forbidden_gui_symbols=forbidden_gui_symbols,
        )

    passed_count = sum(1 for m in evaluated_metrics.values() if m["status"] == "PASS")
    warn_count = sum(1 for m in evaluated_metrics.values() if m["status"] == "WARN")
    fail_count = len(regressions)

    report: Dict[str, Any] = {
        "schema_version": "1.0",
        "timestamp_utc": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "label": label,
        "git_sha": get_git_sha(),
        "binary": {
            "path": str(binary),
            "size_bytes": size_bytes,
            "sha256": bin_sha256,
            "version": binary_version,
            "forbidden_gui_symbols": forbidden_gui_symbols,
        },
        "host": {
            "os": platform.system() or "Unknown",
            "cpu_count": os.cpu_count() or 1,
            "gpu_adapter": gpu_adapter,
        },
        "status": overall_status,
        "summary": {
            "metrics_checked": len(evaluated_metrics),
            "passed": passed_count,
            "warnings": warn_count,
            "regressions": fail_count,
            "objectdb_leaks": objectdb_leaks,
        },
        "metrics": evaluated_metrics,
        "capture_breakdown": capture_breakdown,
        "daemon_telemetry": daemon_telemetry,
        "memory_snapshot": memory_snapshot,
        "objectdb_snapshot": objectdb_snapshot,
        "regressions": regressions,
        "warnings": warnings,
    }

    latest_path = out_dir / "latest_report.json"
    history_path = out_dir / "history.jsonl"
    summary_md_path = out_dir / "deploy_regression_summary.md"

    latest_path.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    with history_path.open("a", encoding="utf-8") as hf:
        hf.write(json.dumps(report, separators=(",", ":")) + "\n")
    summary_md_path.write_text(render_markdown_summary(report), encoding="utf-8")

    print(
        f"\n=== OBSCURA PERF GATE: {overall_status} | "
        f"{passed_count}/{len(evaluated_metrics)} PASS, {warn_count} WARN, {fail_count} FAIL, "
        f"leaks={objectdb_leaks}, peak_rss={peak_rss_mb:.1f} MB ===",
        flush=True,
    )
    print(f"Report:  {latest_path}", flush=True)
    print(f"History: {history_path}", flush=True)
    print(f"Summary: {summary_md_path}", flush=True)

    if args.fail_on_regression and overall_status == "FAIL":
        for reg in regressions:
            print(f"[REGRESSION] {reg['metric']}: {reg['reason']}", file=sys.stderr)
        return 1
    return 0


def parse_args(argv: Optional[List[str]] = None) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Obscura performance benchmark harness and deploy regression gate.")
    parser.add_argument("--bin", dest="bin", default=None, help="Path to obscura.exe (default bin/obscura.exe, fallback bin/godot-agent.exe).")
    parser.add_argument(
        "--mode",
        choices=("full", "quick", "dummy-only"),
        default="full",
        help="Benchmark mode: full (all 6 suites), quick (fewer iterations), dummy-only (skip Vulkan GPU suites).",
    )
    parser.add_argument("--baseline", default=str(DEFAULT_BASELINE), help="Path to baseline SLO JSON file.")
    parser.add_argument("--out-dir", default=str(DEFAULT_OUT_DIR), help="Directory for latest_report.json, history.jsonl, and summary markdown.")
    parser.add_argument("--label", default="", help="Run label recorded in report and history.jsonl.")
    parser.add_argument("--update-baseline", action="store_true", help="Write observed median values back to baseline JSON.")
    parser.add_argument("--fail-on-regression", action="store_true", help="Exit with code 1 on any FAIL metric, forbidden GUI symbol, or ObjectDB leak.")
    parser.add_argument("--llvm-nm", default=None, help="Optional path to llvm-nm executable for Zero-GUI symbol audit.")
    return parser.parse_args(argv)


def main() -> int:
    args = parse_args()
    return run_benchmark_suite(args)


if __name__ == "__main__":
    raise SystemExit(main())

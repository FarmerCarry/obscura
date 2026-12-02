#!/usr/bin/env python3
"""
tests/agent_parity/run_parity_suite.py

Comprehensive automated integration & parity suite for godot-agent (Phase 3 + Phase 4).
Zero third-party Python dependencies (pure stdlib: struct, zlib, wave, socket, subprocess, json).

Covers every service and capability in .agents/parity_matrix.json (extract_to_authoring_service + keep_as_is):
  1. System & Protocol: system.ping, system.schema, system.class_info, system.list_classes,
     JSON-RPC 2.0 stdio (NDJSON + Content-Length framed), warm TCP & AF_UNIX sockets + discovery file,
     tools/godot-agent-cli.py, tools/godot-agent-mcp.py (initialize, tools/list, tools/call).
  2. Atomic Transaction Rollback: valid scene.create + project.set_settings + invalid scene.patch
     (INVALID_PROPERTY_TYPE with expected_schema) -> ok:false, exact op_index/code/expected_schema,
     and 100% byte-for-byte filesystem rollback.
  3. Asset Import & Deterministic UIDs + Reference-Safe FS: raw .png (.ctex), .wav, .glb, .csv, .ttf,
     asset.scan, asset.import, asset.reimport, asset.list, asset.get/set_import_options,
     asset.uid_resolve, asset.deps, asset.slice_sprite_sheet,
     fs.deps, fs.owners, fs.rename, fs.move, fs.duplicate, fs.remove (DEPENDENCY_CONFLICT + force),
     fs.fix_deps, fs.orphans.
  4. Geometry & Rigging: geom.sprite_to_polygon/mesh/collision/occluder,
     geom.mesh_create_trimesh_collision, geom.mesh_create_convex_collision,
     geom.mesh_create_vhacd_collisions, geom.mesh_unwrap_uv2 (xatlas), geom.mesh_generate_lods,
     geom.mesh_create_outline, geom.multimesh_populate, geom.csg_bake_mesh/collision,
     rig.create_physical_skeleton, rig.generate_bone_map, rig.pose_to_rest, rig.reset_pose,
     rig.export_skeleton_profile, rig.skeleton2d_overwrite_rest.
  5. Baking: bake.navigation_mesh_3d, bake.navigation_polygon_2d, bake.occluder_3d,
     bake.voxel_gi, bake.lightmap_gi, bake.particles_sdf_3d, bake.mesh_library.
  6. Declarative Solvers: tileset.create/auto_slice_atlas/prune_empty_tiles/configure_terrains/
     set_tile_physics/set_tile_navigation/merge_atlases, tilemap.set_cells/fill_rect/paint_terrain/
     get_cells/clear, gridmap.set_cells/fill_box/get_cells/clear,
     navpoly.set_outlines/get_polygons/clear,
     anim.create_library/create/add_track/set_keyframes/bake_linear/optimize/cleanup/create_reset/inspect.
  7. Simulation & Offscreen GPU Multi-Buffer Capture: sim.step_and_capture (120 unlocked ticks +
     scheduled inputs + rgb/depth/normal/node_id_mask with bit-exact PNG legend verification),
     sim.query_tree, sim.query_node, sim.query_physics, sim.eval, sim.stop.
  8. Debugger & Structured Telemetry: seeded GDScript runtime error verifying script, line, function,
     stack_trace, locals; script.validate GDSCRIPT_COMPILE_ERROR & SHADER_COMPILE_ERROR;
     debug.get_metrics, debug.objectdb_snapshot, debug.start_server/stop_server.
  9. Export & Standalone Executable: project.export_preset_upsert + project.export -> Windows .exe
     executed with --headless --quit-after 5 verifying exit code 0, plus export_pack and export_zip.
 10. 100% Parity Matrix Coverage Audit against .agents/parity_matrix.json.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import os
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import traceback
import wave
import zlib
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
DEFAULT_BIN = REPO_ROOT / "bin" / "godot-agent.exe"
QA_DIR = REPO_ROOT / "qa"
PARITY_MATRIX_PATH = REPO_ROOT / ".agents" / "parity_matrix.json"


# ---------------------------------------------------------------------------
# Pure-Python PNG Writer / Reader & Procedural Asset Generators
# ---------------------------------------------------------------------------


def _png_chunk(chunk_type: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(chunk_type + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + chunk_type + data + struct.pack(">I", crc)


def write_rgba_png(path: Path, width: int, height: int, pixel_fn) -> None:
    """Write an 8-bit RGBA PNG using pure Python stdlib."""
    raw = bytearray()
    for y in range(height):
        raw.append(0)  # Filter type 0 (None)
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


def _paeth_predictor(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def read_png_rgb(path: Path) -> Tuple[int, int, List[Tuple[int, int, int]]]:
    """Decode an 8-bit PNG (grayscale/RGB/RGBA) to (w, h, [(r,g,b), ...])."""
    data = path.read_bytes()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", f"Invalid PNG header: {path}"
    pos = 8
    w = h = bit_depth = color_type = 0
    idat = bytearray()
    while pos < len(data):
        length = struct.unpack(">I", data[pos : pos + 4])[0]
        ctype = data[pos + 4 : pos + 8]
        cdata = data[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if ctype == b"IHDR":
            w, h, bit_depth, color_type, _comp, _filt, interlace = struct.unpack(">IIBBBBB", cdata)
            assert bit_depth == 8 and interlace == 0, f"Unsupported PNG format in {path}: bd={bit_depth} il={interlace}"
        elif ctype == b"IDAT":
            idat.extend(cdata)
        elif ctype == b"IEND":
            break

    bpp_map = {0: 1, 2: 3, 4: 2, 6: 4}
    assert color_type in bpp_map, f"Unsupported PNG color_type={color_type} in {path}"
    bpp = bpp_map[color_type]
    raw = zlib.decompress(bytes(idat))
    stride = w * bpp
    recon = bytearray(h * stride)
    src_i = 0
    for y in range(h):
        ftype = raw[src_i]
        src_i += 1
        row_off = y * stride
        prev_off = (y - 1) * stride
        for x in range(stride):
            val = raw[src_i]
            src_i += 1
            a = recon[row_off + x - bpp] if x >= bpp else 0
            b = recon[prev_off + x] if y > 0 else 0
            c = recon[prev_off + x - bpp] if (y > 0 and x >= bpp) else 0
            if ftype == 0:
                out = val
            elif ftype == 1:
                out = (val + a) & 0xFF
            elif ftype == 2:
                out = (val + b) & 0xFF
            elif ftype == 3:
                out = (val + ((a + b) >> 1)) & 0xFF
            elif ftype == 4:
                out = (val + _paeth_predictor(a, b, c)) & 0xFF
            else:
                raise ValueError(f"Unknown PNG filter {ftype}")
            recon[row_off + x] = out

    pixels: List[Tuple[int, int, int]] = []
    if color_type == 0:
        for i in range(0, len(recon), 1):
            v = recon[i]
            pixels.append((v, v, v))
    elif color_type == 2:
        for i in range(0, len(recon), 3):
            pixels.append((recon[i], recon[i + 1], recon[i + 2]))
    elif color_type == 4:
        for i in range(0, len(recon), 2):
            v = recon[i]
            pixels.append((v, v, v))
    elif color_type == 6:
        for i in range(0, len(recon), 4):
            pixels.append((recon[i], recon[i + 1], recon[i + 2]))
    return w, h, pixels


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
    """Create a valid minimal glTF 2.0 binary (.glb) containing a 3D unit triangle mesh."""
    positions = struct.pack(
        "<9f",
        -0.5, 0.0, 0.0,
         0.5, 0.0, 0.0,
         0.0, 1.0, 0.0,
    )
    indices = struct.pack("<3H", 0, 1, 2) + b"\x00\x00"  # pad to 4-byte boundary
    bin_blob = positions + indices
    while len(bin_blob) % 4 != 0:
        bin_blob += b"\x00"

    gltf = {
        "asset": {"version": "2.0", "generator": "godot-agent-parity-suite"},
        "scene": 0,
        "scenes": [{"name": "TestScene", "nodes": [0]}],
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


def find_system_ttf() -> Path:
    candidates = [
        Path(r"C:\Windows\Fonts\arial.ttf"),
        Path(r"C:\Windows\Fonts\segoeui.ttf"),
        Path(r"C:\Windows\Fonts\consola.ttf"),
        Path("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"),
    ]
    for c in candidates:
        if c.is_file():
            return c
    raise FileNotFoundError("No system TTF font found for font import test.")


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


# ---------------------------------------------------------------------------
# Persistent Warm Stdio Daemon Client
# ---------------------------------------------------------------------------


class StdioDaemonClient:
    def __init__(self, binary: Path, project_dir: Optional[Path] = None, driver: str = "vulkan") -> None:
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
        assert self.proc is not None and self.proc.stdin is not None and self.proc.stdout is not None
        self._req_id += 1
        req = {"id": f"req-{self._req_id}", "atomic": atomic, "ops": ops}
        return self.send_raw(req, content_length=content_length)

    def send_raw(self, payload: Dict[str, Any], content_length: bool = False) -> Dict[str, Any]:
        assert self.proc is not None and self.proc.stdin is not None and self.proc.stdout is not None
        body = json.dumps(payload, separators=(",", ":")).encode("utf-8")
        if content_length:
            frame = f"Content-Length: {len(body)}\r\n\r\n".encode("ascii") + body
            self.proc.stdin.write(frame)
            self.proc.stdin.flush()
            return self._read_framed()
        else:
            self.proc.stdin.write(body + b"\n")
            self.proc.stdin.flush()
            line = self.proc.stdout.readline()
            if not line:
                err = self.proc.stderr.read().decode("utf-8", errors="replace") if self.proc.stderr else ""
                raise RuntimeError(f"Daemon EOF before response. stderr={err}")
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
        assert clen > 0, f"Invalid Content-Length: {clen}"
        raw = self.proc.stdout.read(clen)
        return json.loads(raw.decode("utf-8"))

    def call(self, cmd: str, args: Optional[Dict[str, Any]] = None, expect_ok: bool = True) -> Dict[str, Any]:
        resp = self.send([{"cmd": cmd, "args": args or {}}])
        if expect_ok and not resp.get("ok"):
            raise AssertionError(
                f"Command '{cmd}' failed!\nArgs: {json.dumps(args)}\nResp: {json.dumps(resp, indent=2)}"
            )
        return resp

    def close(self) -> Tuple[int, str]:
        if self.proc is None:
            return (0, "")
        try:
            if self.proc.stdin:
                self.proc.stdin.close()
        except Exception:
            pass
        try:
            self.proc.wait(timeout=15)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()
        if self._stderr_thread is not None:
            self._stderr_thread.join(timeout=2.0)
        rc = self.proc.returncode or 0
        self.proc = None
        stderr_data = b"".join(self._stderr_chunks)
        return (rc, stderr_data.decode("utf-8", errors="replace"))


# ---------------------------------------------------------------------------
# Test Runner Framework
# ---------------------------------------------------------------------------


class ParitySuite:
    def __init__(self, binary: Path, keep_temp: bool = False) -> None:
        self.binary = binary
        self.keep_temp = keep_temp
        self.work_dir = Path(tempfile.mkdtemp(prefix="godot_agent_parity_"))
        self.proj_dir = self.work_dir / "parity_proj"
        self.proj_dir.mkdir(parents=True, exist_ok=True)
        self.results: List[Dict[str, Any]] = []
        self.passed_tests: set[str] = set()
        self.captured_artifacts: Dict[str, str] = {}
        self.schema_commands: set[str] = set()
        self.daemon: Optional[StdioDaemonClient] = None

    def run_test(self, name: str, fn) -> None:
        t0 = time.perf_counter()
        try:
            detail = fn()
            dt = (time.perf_counter() - t0) * 1000.0
            self.results.append({"name": name, "status": "PASS", "ms": round(dt, 1), "detail": detail or ""})
            self.passed_tests.add(name)
            print(f"[PASS] {name} ({dt:.1f} ms) {detail or ''}", flush=True)
        except Exception as exc:
            dt = (time.perf_counter() - t0) * 1000.0
            tb = traceback.format_exc()
            self.results.append({"name": name, "status": "FAIL", "ms": round(dt, 1), "error": str(exc), "traceback": tb})
            print(f"[FAIL] {name} ({dt:.1f} ms): {exc}", flush=True)
            print(tb, flush=True)

    # -----------------------------------------------------------------------
    # 1. Protocol, Transports, CLI & MCP
    # -----------------------------------------------------------------------

    def test_protocol_and_system(self) -> str:
        assert self.daemon is not None
        # Native envelope: system.ping + system.schema + system.class_info + system.list_classes
        r = self.daemon.send(
            [
                {"cmd": "system.ping", "args": {}},
                {"cmd": "system.schema", "args": {}},
                {"cmd": "system.class_info", "args": {"class_name": "MeshInstance3D"}},
                {"cmd": "system.list_classes", "args": {"parent_class": "Node3D"}},
            ]
        )
        assert r["ok"] is True, r
        assert len(r["results"]) == 4
        schema = r["results"][1]
        cmds = {c["cmd"] for c in schema["commands"]}
        self.schema_commands = cmds
        assert len(cmds) >= 100, f"Expected >=100 commands, got {len(cmds)}"
        ci = r["results"][2]
        assert ci.get("class") == "MeshInstance3D" or ci.get("class_name") == "MeshInstance3D", ci
        lc = r["results"][3]
        assert len(lc.get("classes", [])) > 10, lc

        # JSON-RPC 2.0 NDJSON single-command shorthand
        j1 = self.daemon.send_raw({"jsonrpc": "2.0", "id": "jrpc-1", "method": "system.ping", "params": {}})
        assert j1.get("jsonrpc") == "2.0" and j1.get("id") == "jrpc-1" and "result" in j1, j1

        # JSON-RPC 2.0 Content-Length framed daemon.execute
        j2 = self.daemon.send_raw(
            {
                "jsonrpc": "2.0",
                "id": 42,
                "method": "daemon.execute",
                "params": {"ops": [{"cmd": "system.ping", "args": {}}]},
            },
            content_length=True,
        )
        assert j2.get("jsonrpc") == "2.0" and j2.get("id") == 42 and j2["result"]["ok"] is True, j2
        return f"commands={len(cmds)}, NDJSON+ContentLength JSON-RPC 2.0 verified"

    def test_warm_sockets_and_cli_mcp(self) -> str:
        py = sys.executable
        cli_script = str(REPO_ROOT / "tools" / "godot-agent-cli.py")
        mcp_script = str(REPO_ROOT / "tools" / "godot-agent-mcp.py")

        # 1a. Warm TCP socket daemon + .godot/agent_daemon.json discovery
        tcp_proc = subprocess.Popen(
            [
                str(self.binary),
                "--headless",
                "--rendering-driver",
                "dummy",
                "--path",
                str(self.proj_dir),
                "--daemon-socket",
                "127.0.0.1:0",
            ],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        disc_file = self.proj_dir / ".godot" / "agent_daemon.json"
        try:
            deadline = time.time() + 10.0
            while time.time() < deadline and not disc_file.is_file():
                time.sleep(0.05)
            assert disc_file.is_file(), "Discovery file .godot/agent_daemon.json not created"
            disc = json.loads(disc_file.read_text(encoding="utf-8"))
            assert disc["transport"] == "tcp" and disc["port"] > 0, disc

            # Query warm TCP daemon directly via godot-agent-cli.py (auto-discovery!)
            p_cli = subprocess.run(
                [py, cli_script, "--project", str(self.proj_dir), "system.ping"],
                text=True,
                capture_output=True,
                timeout=15,
            )
            assert p_cli.returncode == 0, f"CLI failed: {p_cli.stderr}"
            cli_json = json.loads(p_cli.stdout)
            assert cli_json["ok"] is True, cli_json

            # Query warm TCP daemon via godot-agent-mcp.py (initialize, tools/list, tools/call)
            mcp_reqs = [
                {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2024-11-05"}},
                {"jsonrpc": "2.0", "id": 2, "method": "tools/list", "params": {}},
                {"jsonrpc": "2.0", "id": 3, "method": "tools/call", "params": {"name": "godot_system_ping", "arguments": {}}},
            ]
            mcp_in = "\n".join(json.dumps(x) for x in mcp_reqs) + "\n"
            p_mcp = subprocess.run(
                [py, mcp_script, "--project", str(self.proj_dir)],
                input=mcp_in,
                text=True,
                capture_output=True,
                timeout=20,
            )
            assert p_mcp.returncode == 0, f"MCP failed: {p_mcp.stderr}"
            mcp_lines = [json.loads(l) for l in p_mcp.stdout.splitlines() if l.strip()]
            assert len(mcp_lines) == 3, f"Expected 3 MCP responses, got {len(mcp_lines)}"
            assert mcp_lines[0]["result"]["serverInfo"]["name"] in ("godot-agent", "godot-agent-mcp"), mcp_lines[0]
            tools_list = mcp_lines[1]["result"]["tools"]
            assert len(tools_list) >= 100, f"Expected >=100 MCP tools, got {len(tools_list)}"
            call_res = mcp_lines[2]["result"]
            assert call_res.get("isError") is False, call_res

            # Graceful shutdown via CLI
            p_stop = subprocess.run(
                [py, cli_script, "--project", str(self.proj_dir), "--stop-daemon"],
                text=True,
                capture_output=True,
                timeout=15,
            )
            assert p_stop.returncode == 0, p_stop.stderr
            tcp_proc.wait(timeout=10)
        finally:
            if tcp_proc.poll() is None:
                tcp_proc.kill()
                tcp_proc.wait()

        # 1b. AF_UNIX socket test (Windows 10+ & POSIX)
        unix_status = "skipped"
        if hasattr(socket, "AF_UNIX"):
            sock_path = self.work_dir / "agent.sock"
            u_proc = subprocess.Popen(
                [
                    str(self.binary),
                    "--headless",
                    "--rendering-driver",
                    "dummy",
                    "--path",
                    str(self.proj_dir),
                    "--daemon-socket",
                    str(sock_path),
                ],
                stdout=subprocess.DEVNULL,
                stderr=subprocess.DEVNULL,
            )
            try:
                deadline = time.time() + 8.0
                while time.time() < deadline and not sock_path.exists():
                    time.sleep(0.05)
                if sock_path.exists():
                    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
                    s.settimeout(10.0)
                    s.connect(str(sock_path))
                    s.sendall(b'{"id":"u1","ops":[{"cmd":"system.ping","args":{}},{"cmd":"system.shutdown","args":{}}]}\n')
                    resp_line = s.recv(65536).decode("utf-8").strip()
                    s.close()
                    u_resp = json.loads(resp_line)
                    assert u_resp["ok"] is True, u_resp
                    u_proc.wait(timeout=10)
                    unix_status = "passed"
            finally:
                if u_proc.poll() is None:
                    u_proc.kill()
                    u_proc.wait()

        # 1c. One-shot CLI test (when no daemon is running)
        p_one = subprocess.run(
            [py, cli_script, "--driver", "dummy", "--project", str(self.proj_dir), "system.ping"],
            text=True,
            capture_output=True,
            timeout=15,
        )
        assert p_one.returncode == 0 and json.loads(p_one.stdout)["ok"] is True
        return f"TCP+discovery+CLI+MCP({len(tools_list)} tools)+AF_UNIX({unix_status})+one-shot OK"

    # -----------------------------------------------------------------------
    # 2. Project Init & Atomic Transaction Rollback
    # -----------------------------------------------------------------------

    def test_atomic_transaction_rollback(self) -> str:
        assert self.daemon is not None
        # Baseline existing scene + project.godot
        self.daemon.call("scene.create", {"path": "res://scenes/base.tscn", "root_class": "Node3D", "root_name": "Base"})
        base_tscn = self.proj_dir / "scenes" / "base.tscn"
        proj_godot = self.proj_dir / "project.godot"
        assert base_tscn.is_file() and proj_godot.is_file()

        orig_base_sha = sha256_file(base_tscn)
        orig_proj_sha = sha256_file(proj_godot)
        ghost_tscn = self.proj_dir / "scenes" / "should_rollback.tscn"
        assert not ghost_tscn.exists()

        # Atomic batch:
        # op 0: valid scene.create (creates new file)
        # op 1: valid project.set_settings (modifies project.godot)
        # op 2: valid scene.patch on base.tscn (modifies existing file)
        # op 3: INVALID scene.patch setting Vector3 property "position" to a string -> INVALID_PROPERTY_TYPE + expected_schema
        resp = self.daemon.send(
            [
                {"cmd": "scene.create", "args": {"path": "res://scenes/should_rollback.tscn", "root_class": "Node3D"}},
                {"cmd": "project.set_settings", "args": {"key": "application/config/name", "value": "SHOULD_NOT_PERSIST"}},
                {
                    "cmd": "scene.patch",
                    "args": {
                        "path": "res://scenes/base.tscn",
                        "ops": [{"op": "add_node", "parent": ".", "name": "TempChild", "type": "Node3D"}],
                    },
                },
                {
                    "cmd": "scene.patch",
                    "args": {
                        "path": "res://scenes/base.tscn",
                        "ops": [{"op": "set_properties", "node": ".", "properties": {"position": "not_a_vector3"}}],
                    },
                },
            ],
            atomic=True,
        )
        assert resp["ok"] is False, f"Expected atomic batch failure, got: {resp}"
        diags = resp.get("diagnostics", [])
        assert len(diags) >= 1, resp
        d0 = diags[0]
        assert d0["op_index"] == 3, f"Expected op_index=3, got {d0}"
        assert d0["code"] == "INVALID_PROPERTY_TYPE", f"Expected INVALID_PROPERTY_TYPE, got {d0}"
        assert isinstance(d0.get("expected_schema"), dict) and len(d0["expected_schema"]) > 0, f"Missing expected_schema: {d0}"

        # Verify 100% byte-for-byte filesystem rollback!
        assert not ghost_tscn.exists(), "Created file should_rollback.tscn was NOT rolled back!"
        assert sha256_file(base_tscn) == orig_base_sha, "base.tscn was NOT restored byte-for-byte!"
        assert sha256_file(proj_godot) == orig_proj_sha, "project.godot was NOT restored byte-for-byte!"
        return f"op_index=3, code={d0['code']}, expected_schema keys={list(d0['expected_schema'].keys())}, 100% byte-for-byte rollback"

    # -----------------------------------------------------------------------
    # 3. Asset Import, Deterministic UIDs & Reference-Safe FileSystem
    # -----------------------------------------------------------------------

    def test_assets_and_reference_safe_fs(self) -> str:
        assert self.daemon is not None
        assets_dir = self.proj_dir / "assets"
        assets_dir.mkdir(parents=True, exist_ok=True)

        # 3a. Generate raw .png (64x64 circle/star silhouette), tileset atlas (64x64 2x2), .wav, .glb, .csv, .ttf
        def sprite_px(x: int, y: int):
            dx, dy = x - 32, y - 32
            if dx * dx + dy * dy <= 22 * 22:
                return (240, 120, 40, 255)
            return (0, 0, 0, 0)

        write_rgba_png(assets_dir / "sprite.png", 64, 64, sprite_px)

        def atlas_px(x: int, y: int):
            qx, qy = x // 32, y // 32
            colors = {
                (0, 0): (80, 180, 90, 255),
                (1, 0): (160, 120, 70, 255),
                (0, 1): (70, 130, 210, 255),
                (1, 1): (200, 190, 80, 255),
            }
            return colors[(qx, qy)]

        write_rgba_png(assets_dir / "tileset_atlas.png", 64, 64, atlas_px)
        write_test_wav(assets_dir / "beep.wav")
        write_minimal_glb(assets_dir / "cube.glb")
        (assets_dir / "strings.csv").write_text("keys,en,es\nHELLO,Hello,Hola\nBYE,Goodbye,Adios\n", encoding="utf-8")
        shutil.copy2(find_system_ttf(), assets_dir / "font.ttf")

        # Scan & import all raw assets
        scan_res = self.daemon.call("asset.scan", {"deterministic_uid": True, "full": True})["results"][0]
        imported_targets = [
            "res://assets/sprite.png",
            "res://assets/tileset_atlas.png",
            "res://assets/beep.wav",
            "res://assets/cube.glb",
            "res://assets/strings.csv",
            "res://assets/font.ttf",
        ]
        uids: Dict[str, str] = {}
        for p in imported_targets:
            imp = self.daemon.call("asset.import", {"path": p, "deterministic_uid": True})["results"][0]
            uid = imp.get("uid", "")
            assert uid.startswith("uid://"), f"Missing deterministic uid for {p}: {imp}"
            uids[p] = uid

        # Verify .ctex exists for sprite.png
        ctex_files = list((self.proj_dir / ".godot" / "imported").glob("sprite.png-*.ctex"))
        assert len(ctex_files) >= 1, "Expected .ctex in .godot/imported for sprite.png"

        # Verify deterministic UID resolution round-trip
        resolved = self.daemon.call("asset.uid_resolve", {"uid": uids["res://assets/sprite.png"]})["results"][0]
        assert resolved.get("path") == "res://assets/sprite.png", resolved

        # Verify import options get/set + reimport + list + slice_sprite_sheet
        opts = self.daemon.call("asset.get_import_options", {"path": "res://assets/sprite.png"})["results"][0]
        assert isinstance(opts, dict)
        self.daemon.call(
            "asset.set_import_options",
            {"path": "res://assets/sprite.png", "options": {"compress/mode": 0}, "reimport": True},
        )
        alist = self.daemon.call("asset.list", {"dir": "res://assets"})["results"][0]
        assert len(alist.get("files", alist.get("assets", []))) >= 6, alist

        sl = self.daemon.call(
            "asset.slice_sprite_sheet",
            {
                "texture_path": "res://assets/tileset_atlas.png",
                "mode": "grid",
                "columns": 2,
                "rows": 2,
                "output_path": "res://assets/atlas_frames.tres",
            },
        )["results"][0]
        assert (self.proj_dir / "assets" / "atlas_frames.tres").is_file(), sl

        # 3b. Reference-safe fs.* tests
        # Create a scene referencing sprite.png
        self.daemon.call("scene.create", {"path": "res://scenes/ref_holder.tscn", "root_class": "Node2D", "root_name": "Holder"})
        self.daemon.call(
            "scene.patch",
            {
                "path": "res://scenes/ref_holder.tscn",
                "ops": [
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "Icon",
                        "type": "Sprite2D",
                        "properties": {"texture": "res://assets/sprite.png"},
                    }
                ],
            },
        )
        deps = self.daemon.call("fs.deps", {"path": "res://scenes/ref_holder.tscn"})["results"][0]
        dep_list = deps.get("dependencies", deps.get("deps", []))
        assert any("sprite.png" in str(x) for x in dep_list), deps

        owners = self.daemon.call("fs.owners", {"path": "res://assets/sprite.png"})["results"][0]
        owner_list = owners.get("owners", [])
        assert any("ref_holder.tscn" in str(x) for x in owner_list), owners

        # fs.remove without force MUST fail with DEPENDENCY_CONFLICT
        rm_fail = self.daemon.call("fs.remove", {"path": "res://assets/sprite.png", "force": False}, expect_ok=False)
        assert rm_fail["ok"] is False and rm_fail["diagnostics"][0]["code"] == "DEPENDENCY_CONFLICT", rm_fail

        # fs.rename & fs.move keep scene reference valid
        self.daemon.call("fs.rename", {"path": "res://assets/sprite.png", "new_name": "hero_sprite.png"})
        assert (self.proj_dir / "assets" / "hero_sprite.png").is_file()
        ref_text = (self.proj_dir / "scenes" / "ref_holder.tscn").read_text(encoding="utf-8")
        assert "hero_sprite.png" in ref_text, f"ref_holder.tscn not rewritten on rename:\n{ref_text}"

        self.daemon.call("fs.move", {"from": "res://assets/hero_sprite.png", "to": "res://assets/moved/sprite.png"})
        assert (self.proj_dir / "assets" / "moved" / "sprite.png").is_file()
        ref_text2 = (self.proj_dir / "scenes" / "ref_holder.tscn").read_text(encoding="utf-8")
        assert "assets/moved/sprite.png" in ref_text2, f"ref_holder.tscn not rewritten on move:\n{ref_text2}"

        # Move back so later tests use res://assets/sprite.png
        self.daemon.call("fs.move", {"from": "res://assets/moved/sprite.png", "to": "res://assets/sprite.png"})

        # fs.duplicate + fs.remove on unreferenced duplicate + fs.fix_deps + fs.orphans
        self.daemon.call("fs.duplicate", {"from": "res://assets/beep.wav", "to": "res://assets/beep_copy.wav"})
        assert (self.proj_dir / "assets" / "beep_copy.wav").is_file()
        self.daemon.call("fs.remove", {"path": "res://assets/beep_copy.wav"})
        assert not (self.proj_dir / "assets" / "beep_copy.wav").exists()
        self.daemon.call("fs.fix_deps", {"dry_run": True})
        self.daemon.call("fs.orphans", {"dir": "res://assets"})

        return "6 raw formats imported (.ctex/.wav/.glb/.csv/.ttf) + deterministic uid:// + ref-safe fs.* OK"

    # -----------------------------------------------------------------------
    # 4. Geometry & Rigging Services
    # -----------------------------------------------------------------------

    def test_geometry_and_rigging(self) -> str:
        assert self.daemon is not None
        # 4a. Sprite2D geometry conversions
        self.daemon.call("scene.create", {"path": "res://scenes/sprite_geom.tscn", "root_class": "Node2D"})
        self.daemon.call(
            "scene.patch",
            {
                "path": "res://scenes/sprite_geom.tscn",
                "ops": [
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "Spr",
                        "type": "Sprite2D",
                        "properties": {"texture": "res://assets/sprite.png"},
                    }
                ],
            },
        )
        r_poly = self.daemon.call("geom.sprite_to_polygon", {"scene_path": "res://scenes/sprite_geom.tscn", "node_path": "Spr"})["results"][0]
        r_mesh = self.daemon.call("geom.sprite_to_mesh", {"scene_path": "res://scenes/sprite_geom.tscn", "node_path": "Spr"})["results"][0]
        r_col = self.daemon.call("geom.sprite_to_collision", {"scene_path": "res://scenes/sprite_geom.tscn", "node_path": "Spr"})["results"][0]
        r_occ = self.daemon.call("geom.sprite_to_occluder", {"scene_path": "res://scenes/sprite_geom.tscn", "node_path": "Spr"})["results"][0]
        assert r_poly and r_mesh and r_col and r_occ

        # 4b. MeshInstance3D trimesh / convex / VHACD / xatlas UV2 / LODs / outline / MultiMesh / CSG
        self.daemon.call("resource.create", {"path": "res://assets/box_mesh.tres", "class": "BoxMesh", "properties": {"size": [2.0, 2.0, 2.0]}})
        self.daemon.call("resource.create", {"path": "res://assets/small_sphere.tres", "class": "SphereMesh", "properties": {"radius": 0.2, "height": 0.4}})
        self.daemon.call("scene.create", {"path": "res://scenes/mesh_geom.tscn", "root_class": "Node3D"})
        self.daemon.call(
            "scene.patch",
            {
                "path": "res://scenes/mesh_geom.tscn",
                "ops": [
                    {"op": "add_node", "parent": ".", "name": "BoxMeshNode", "type": "MeshInstance3D", "properties": {"mesh": "res://assets/box_mesh.tres"}},
                    {"op": "add_node", "parent": ".", "name": "MM", "type": "MultiMeshInstance3D"},
                    {"op": "add_node", "parent": ".", "name": "CSGRoot", "type": "CSGCombiner3D"},
                    {"op": "add_node", "parent": "CSGRoot", "name": "CSGBox", "type": "CSGBox3D", "properties": {"size": [2.0, 2.0, 2.0]}},
                    {"op": "add_node", "parent": "CSGRoot", "name": "CSGCut", "type": "CSGSphere3D", "properties": {"radius": 0.8, "operation": 2}},
                ],
            },
        )
        self.daemon.call("geom.mesh_create_trimesh_collision", {"scene_path": "res://scenes/mesh_geom.tscn", "node_path": "BoxMeshNode"})
        self.daemon.call("geom.mesh_create_convex_collision", {"scene_path": "res://scenes/mesh_geom.tscn", "node_path": "BoxMeshNode"})
        vhacd = self.daemon.call(
            "geom.mesh_create_vhacd_collisions",
            {"scene_path": "res://scenes/mesh_geom.tscn", "node_path": "BoxMeshNode", "max_convex_hulls": 4, "resolution": 10000},
        )["results"][0]
        assert vhacd.get("hull_count", vhacd.get("shape_count", 1)) >= 1, vhacd
        uv2 = self.daemon.call(
            "geom.mesh_unwrap_uv2",
            {
                "scene_path": "res://scenes/mesh_geom.tscn",
                "node_path": "BoxMeshNode",
                "output_mesh_path": "res://assets/box_uv2.tres",
                "texel_size": 0.2,
                "convert_primitive_to_array_mesh": True,
            },
        )["results"][0]
        assert (self.proj_dir / "assets" / "box_uv2.tres").is_file(), uv2
        self.daemon.call("geom.mesh_generate_lods", {"scene_path": "res://scenes/mesh_geom.tscn", "node_path": "BoxMeshNode"})
        self.daemon.call("geom.mesh_create_outline", {"scene_path": "res://scenes/mesh_geom.tscn", "node_path": "BoxMeshNode", "margin": 0.05})
        self.daemon.call(
            "geom.multimesh_populate",
            {
                "scene_path": "res://scenes/mesh_geom.tscn",
                "node_path": "MM",
                "surface_node_path": "BoxMeshNode",
                "mesh_path": "res://assets/small_sphere.tres",
                "amount": 12,
                "seed": 7,
            },
        )
        csg_m = self.daemon.call(
            "geom.csg_bake_mesh",
            {"scene_path": "res://scenes/mesh_geom.tscn", "node_path": "CSGRoot", "output_mesh_path": "res://assets/csg_baked.tres"},
        )["results"][0]
        csg_c = self.daemon.call(
            "geom.csg_bake_collision",
            {"scene_path": "res://scenes/mesh_geom.tscn", "node_path": "CSGRoot", "output_shape_path": "res://assets/csg_col.tres"},
        )["results"][0]
        assert (self.proj_dir / "assets" / "csg_baked.tres").is_file(), csg_m
        assert (self.proj_dir / "assets" / "csg_col.tres").is_file(), csg_c

        # 4c. Rigging: Skeleton3D with bones (Hips -> Spine -> Head) & Skeleton2D
        rig_tscn = self.proj_dir / "scenes" / "rig_test.tscn"
        rig_tscn.write_text(
            """[gd_scene format=3]

[node name="RigRoot" type="Node3D"]

[node name="Skel3D" type="Skeleton3D" parent="."]
bones/0/name = "Hips"
bones/0/parent = -1
bones/0/rest = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 0)
bones/0/enabled = true
bones/0/position = Vector3(0, 1, 0)
bones/1/name = "Spine"
bones/1/parent = 0
bones/1/rest = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0.5, 0)
bones/1/enabled = true
bones/1/position = Vector3(0, 0.5, 0)
bones/2/name = "Head"
bones/2/parent = 1
bones/2/rest = Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0.5, 0)
bones/2/enabled = true
bones/2/position = Vector3(0, 0.5, 0)

[node name="Skel2D" type="Skeleton2D" parent="."]

[node name="BoneA" type="Bone2D" parent="Skel2D"]
position = Vector2(10, 20)
""",
            encoding="utf-8",
        )
        phys_sk = self.daemon.call("rig.create_physical_skeleton", {"scene_path": "res://scenes/rig_test.tscn", "node_path": "Skel3D"})["results"][0]
        bmap = self.daemon.call(
            "rig.generate_bone_map",
            {"scene_path": "res://scenes/rig_test.tscn", "node_path": "Skel3D", "output_path": "res://assets/bonemap.tres"},
        )["results"][0]
        assert (self.proj_dir / "assets" / "bonemap.tres").is_file(), bmap
        self.daemon.call("rig.pose_to_rest", {"scene_path": "res://scenes/rig_test.tscn", "node_path": "Skel3D"})
        self.daemon.call("rig.reset_pose", {"scene_path": "res://scenes/rig_test.tscn", "node_path": "Skel3D"})
        self.daemon.call(
            "rig.export_skeleton_profile",
            {"scene_path": "res://scenes/rig_test.tscn", "node_path": "Skel3D", "output_path": "res://assets/skel_profile.tres"},
        )
        self.daemon.call("rig.skeleton2d_overwrite_rest", {"scene_path": "res://scenes/rig_test.tscn", "node_path": "Skel2D"})
        assert phys_sk
        return "Sprite2D(4) + Mesh3D(trimesh/convex/VHACD/xatlas/LOD/outline/MM) + CSG(2) + Rig(6) OK"

    # -----------------------------------------------------------------------
    # 5. Baking Services (Nav3D, Nav2D, Occluder, VoxelGI, LightmapGI, SDF, MeshLibrary)
    # -----------------------------------------------------------------------

    def test_baking_services(self) -> str:
        assert self.daemon is not None
        # 5a. MeshLibrary bake
        self.daemon.call("scene.create", {"path": "res://scenes/meshlib_src.tscn", "root_class": "Node3D"})
        self.daemon.call(
            "scene.patch",
            {
                "path": "res://scenes/meshlib_src.tscn",
                "ops": [
                    {"op": "add_node", "parent": ".", "name": "TileBlock", "type": "MeshInstance3D", "properties": {"mesh": "res://assets/box_mesh.tres"}},
                ],
            },
        )
        self.daemon.call("bake.mesh_library", {"scene_path": "res://scenes/meshlib_src.tscn", "output_path": "res://assets/blocks.meshlib"})
        assert (self.proj_dir / "assets" / "blocks.meshlib").is_file()

        # 5b. 3D Baking scene: Floor + Box (UV2-unwrapped + gi_mode=STATIC) + NavRegion3D + Occluder3D + VoxelGI + LightmapGI + ParticlesSDF + Sun
        self.daemon.call("resource.create", {"path": "res://assets/floor_mesh.tres", "class": "BoxMesh", "properties": {"size": [10.0, 0.5, 10.0]}})
        self.daemon.call("resource.create", {"path": "res://assets/nav3d.tres", "class": "NavigationMesh"})
        self.daemon.call("scene.create", {"path": "res://scenes/bake3d.tscn", "root_class": "Node3D"})
        self.daemon.call(
            "scene.patch",
            {
                "path": "res://scenes/bake3d.tscn",
                "ops": [
                    {"op": "add_node", "parent": ".", "name": "Nav3D", "type": "NavigationRegion3D", "properties": {"navigation_mesh": "res://assets/nav3d.tres"}},
                    {
                        "op": "add_node",
                        "parent": "Nav3D",
                        "name": "Floor",
                        "type": "MeshInstance3D",
                        "properties": {"mesh": "res://assets/floor_mesh.tres", "position": [0.0, -0.25, 0.0], "gi_mode": 1},
                    },
                    {
                        "op": "add_node",
                        "parent": "Nav3D",
                        "name": "Pillar",
                        "type": "MeshInstance3D",
                        "properties": {"mesh": "res://assets/box_uv2.tres", "position": [0.0, 1.0, 0.0], "gi_mode": 1},
                    },
                    {"op": "add_node", "parent": ".", "name": "Sun", "type": "DirectionalLight3D", "properties": {"rotation_degrees": [-45.0, 30.0, 0.0]}},
                    {"op": "add_node", "parent": ".", "name": "Occ3D", "type": "OccluderInstance3D"},
                    {"op": "add_node", "parent": ".", "name": "VGI", "type": "VoxelGI", "properties": {"size": [12.0, 8.0, 12.0], "subdiv": 0}},
                    {"op": "add_node", "parent": ".", "name": "LMGI", "type": "LightmapGI", "properties": {"quality": 0, "bounces": 1, "use_denoiser": False}},
                    {"op": "add_node", "parent": ".", "name": "PSDF", "type": "GPUParticlesCollisionSDF3D", "properties": {"size": [8.0, 6.0, 8.0], "resolution": 0}},
                ],
            },
        )
        # Unwrap floor UV2 too for clean LightmapGI
        self.daemon.call(
            "geom.mesh_unwrap_uv2",
            {"scene_path": "res://scenes/bake3d.tscn", "node_path": "Nav3D/Floor", "output_mesh_path": "res://assets/floor_uv2.tres", "texel_size": 0.5, "convert_primitive_to_array_mesh": True},
        )

        r_nav3 = self.daemon.call("bake.navigation_mesh_3d", {"scene_path": "res://scenes/bake3d.tscn", "node_path": "Nav3D", "output_path": "res://assets/baked_nav3d.tres"})["results"][0]
        assert r_nav3.get("polygon_count", r_nav3.get("polygons", 1)) >= 1, r_nav3

        r_occ3 = self.daemon.call("bake.occluder_3d", {"scene_path": "res://scenes/bake3d.tscn", "node_path": "Occ3D", "output_path": "res://assets/baked_occ.occ"})["results"][0]
        assert r_occ3

        r_vgi = self.daemon.call("bake.voxel_gi", {"scene_path": "res://scenes/bake3d.tscn", "node_path": "VGI", "output_path": "res://assets/baked_vgi.res"})["results"][0]
        assert (self.proj_dir / "assets" / "baked_vgi.res").is_file(), r_vgi

        r_lmgi = self.daemon.call("bake.lightmap_gi", {"scene_path": "res://scenes/bake3d.tscn", "node_path": "LMGI", "output_path": "res://assets/baked_lmgi.lmbake"})["results"][0]
        assert (self.proj_dir / "assets" / "baked_lmgi.lmbake").is_file(), r_lmgi

        r_sdf = self.daemon.call("bake.particles_sdf_3d", {"scene_path": "res://scenes/bake3d.tscn", "node_path": "PSDF", "output_path": "res://assets/baked_sdf.exr"})["results"][0]
        assert r_sdf

        # 5c. 2D NavigationPolygon bake
        self.daemon.call("scene.create", {"path": "res://scenes/bake2d.tscn", "root_class": "Node2D"})
        self.daemon.call("scene.patch", {"path": "res://scenes/bake2d.tscn", "ops": [{"op": "add_node", "parent": ".", "name": "Nav2D", "type": "NavigationRegion2D"}]})
        self.daemon.call(
            "navpoly.set_outlines",
            {
                "scene_path": "res://scenes/bake2d.tscn",
                "node_path": "Nav2D",
                "outlines": [[[0, 0], [400, 0], [400, 300], [0, 300]]],
            },
        )
        r_nav2 = self.daemon.call("bake.navigation_polygon_2d", {"scene_path": "res://scenes/bake2d.tscn", "node_path": "Nav2D"})["results"][0]
        assert r_nav2.get("polygon_count", r_nav2.get("polygons", 1)) >= 1, r_nav2

        return "nav3d + nav2d + occluder3d + voxel_gi + lightmap_gi + particles_sdf + mesh_library OK"

    # -----------------------------------------------------------------------
    # 6. Declarative Solvers (TileSet, TileMapLayer, GridMap, NavPoly, Animation)
    # -----------------------------------------------------------------------

    def test_declarative_solvers(self) -> str:
        assert self.daemon is not None
        # 6a. TileSet + TileMapLayer terrain solver
        self.daemon.call(
            "tileset.create",
            {
                "path": "res://assets/world_tiles.tres",
                "tile_size": [32, 32],
                "physics_layers": 1,
                "navigation_layers": 1,
            },
        )
        self.daemon.call(
            "tileset.auto_slice_atlas",
            {
                "tileset_path": "res://assets/world_tiles.tres",
                "texture_path": "res://assets/tileset_atlas.png",
                "source_id": 0,
                "texture_region_size": [32, 32],
            },
        )
        self.daemon.call("tileset.prune_empty_tiles", {"tileset_path": "res://assets/world_tiles.tres", "source_id": 0})
        self.daemon.call(
            "tileset.configure_terrains",
            {
                "tileset_path": "res://assets/world_tiles.tres",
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
        self.daemon.call(
            "tileset.set_tile_physics",
            {
                "tileset_path": "res://assets/world_tiles.tres",
                "source_id": 0,
                "atlas_coords": [0, 0],
                "polygons": [[[-16, -16], [16, -16], [16, 16], [-16, 16]]],
            },
        )
        self.daemon.call(
            "tileset.set_tile_navigation",
            {
                "tileset_path": "res://assets/world_tiles.tres",
                "source_id": 0,
                "atlas_coords": [0, 0],
                "outlines": [[[-16, -16], [16, -16], [16, 16], [-16, 16]]],
            },
        )
        # Add a second atlas source and test tileset.merge_atlases
        self.daemon.call(
            "tileset.auto_slice_atlas",
            {
                "tileset_path": "res://assets/world_tiles.tres",
                "texture_path": "res://assets/tileset_atlas.png",
                "source_id": 1,
                "texture_region_size": [32, 32],
            },
        )
        self.daemon.call(
            "tileset.merge_atlases",
            {
                "tileset_path": "res://assets/world_tiles.tres",
                "output_texture_path": "res://assets/merged_atlas.png",
                "source_ids": [0, 1],
                "delete_originals": False,
            },
        )
        assert (self.proj_dir / "assets" / "merged_atlas.png").is_file()

        self.daemon.call("scene.create", {"path": "res://scenes/tilemap_test.tscn", "root_class": "Node2D"})
        self.daemon.call(
            "scene.patch",
            {
                "path": "res://scenes/tilemap_test.tscn",
                "ops": [{"op": "add_node", "parent": ".", "name": "Ground", "type": "TileMapLayer", "properties": {"tile_set": "res://assets/world_tiles.tres"}}],
            },
        )
        self.daemon.call(
            "tilemap.paint_terrain",
            {
                "scene_path": "res://scenes/tilemap_test.tscn",
                "node_path": "Ground",
                "mode": "rect",
                "rect": [0, 0, 4, 3],
                "terrain_set": 0,
                "terrain": 0,
            },
        )
        tm_cells = self.daemon.call("tilemap.get_cells", {"scene_path": "res://scenes/tilemap_test.tscn", "node_path": "Ground"})["results"][0]
        assert len(tm_cells.get("cells", [])) == 12, tm_cells

        # 6b. GridMap
        self.daemon.call("scene.create", {"path": "res://scenes/gridmap_test.tscn", "root_class": "Node3D"})
        self.daemon.call(
            "scene.patch",
            {
                "path": "res://scenes/gridmap_test.tscn",
                "ops": [{"op": "add_node", "parent": ".", "name": "Grid", "type": "GridMap", "properties": {"mesh_library": "res://assets/blocks.meshlib"}}],
            },
        )
        self.daemon.call("gridmap.set_cells", {"scene_path": "res://scenes/gridmap_test.tscn", "node_path": "Grid", "cells": [{"pos": [0, 0, 0], "item": 0}]})
        self.daemon.call("gridmap.fill_box", {"scene_path": "res://scenes/gridmap_test.tscn", "node_path": "Grid", "from": [1, 0, 0], "to": [2, 0, 1], "item": 0})
        gm_cells = self.daemon.call("gridmap.get_cells", {"scene_path": "res://scenes/gridmap_test.tscn", "node_path": "Grid"})["results"][0]
        assert len(gm_cells.get("cells", [])) == 5, gm_cells

        # 6c. NavPoly declarative API
        np_polys = self.daemon.call("navpoly.get_polygons", {"scene_path": "res://scenes/bake2d.tscn", "node_path": "Nav2D"})["results"][0]
        assert np_polys.get("polygon_count", len(np_polys.get("polygons", []))) >= 1, np_polys
        self.daemon.call("navpoly.clear", {"scene_path": "res://scenes/bake2d.tscn", "node_path": "Nav2D"})

        # 6d. Animation tracks, keyframes, bake, optimize, cleanup, reset, inspect
        self.daemon.call("scene.create", {"path": "res://scenes/anim_test.tscn", "root_class": "Node3D"})
        self.daemon.call(
            "scene.patch",
            {
                "path": "res://scenes/anim_test.tscn",
                "ops": [
                    {"op": "add_node", "parent": ".", "name": "Actor", "type": "Node3D"},
                    {"op": "add_node", "parent": ".", "name": "Anim", "type": "AnimationPlayer"},
                ],
            },
        )
        self.daemon.call("anim.create_library", {"scene_path": "res://scenes/anim_test.tscn", "node_path": "Anim", "library_name": ""})
        self.daemon.call("anim.create", {"scene_path": "res://scenes/anim_test.tscn", "node_path": "Anim", "animation_name": "slide", "length": 1.0})
        self.daemon.call(
            "anim.add_track",
            {"scene_path": "res://scenes/anim_test.tscn", "node_path": "Anim", "animation_name": "slide", "type": "value", "path": "Actor:position"},
        )
        self.daemon.call(
            "anim.set_keyframes",
            {
                "scene_path": "res://scenes/anim_test.tscn",
                "node_path": "Anim",
                "animation_name": "slide",
                "track_index": 0,
                "value_type": "Vector3",
                "keyframes": [
                    {"time": 0.0, "value": [0.0, 0.0, 0.0]},
                    {"time": 0.5, "value": [2.0, 1.0, 0.0]},
                    {"time": 1.0, "value": [4.0, 0.0, 0.0]},
                ],
            },
        )
        self.daemon.call("anim.bake_linear", {"scene_path": "res://scenes/anim_test.tscn", "node_path": "Anim", "animation_name": "slide", "fps": 10.0})
        self.daemon.call("anim.optimize", {"scene_path": "res://scenes/anim_test.tscn", "node_path": "Anim", "animation_name": "slide"})
        self.daemon.call("anim.cleanup", {"scene_path": "res://scenes/anim_test.tscn", "node_path": "Anim", "animation_name": "slide"})
        self.daemon.call("anim.create_reset", {"scene_path": "res://scenes/anim_test.tscn", "node_path": "Anim"})
        insp = self.daemon.call("anim.inspect", {"scene_path": "res://scenes/anim_test.tscn", "node_path": "Anim", "animation_name": "slide"})["results"][0]
        assert insp.get("track_count", len(insp.get("tracks", []))) >= 1, insp
        return "TileSet(7)+TileMap(terrain=12)+GridMap(5)+NavPoly+Anim(9) OK"

    # -----------------------------------------------------------------------
    # 7. Simulation & Multi-Buffer Offscreen GPU Capture
    # -----------------------------------------------------------------------

    def test_sim_and_offscreen_gpu_capture(self) -> str:
        assert self.daemon is not None
        # Input map + autoload test
        self.daemon.call(
            "project.set_input_map",
            {"action": "move_right", "deadzone": 0.2, "events": [{"type": "key", "keycode": "D"}]},
        )
        self.daemon.call(
            "script.create",
            {
                "path": "res://scripts/player_mover.gd",
                "content": """extends CharacterBody3D

var ticks_moved := 0

func _physics_process(delta: float) -> void:
	if Input.is_action_pressed("move_right"):
		velocity.x = 3.0
		ticks_moved += 1
	else:
		velocity.x = 0.0
	move_and_slide()
""",
            },
        )

        # Build a rich, well-lit 3D + 2D HUD scene for visual & bit-exact node_id_mask verification
        sim_tscn = self.proj_dir / "scenes" / "sim_arena.tscn"
        sim_tscn.write_text(
            """[gd_scene load_steps=11 format=3]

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
text = "GODOT-AGENT SIM OK"
""",
            encoding="utf-8",
        )

        # Also set main_scene so export test can run this exact scene!
        self.daemon.call("project.set_settings", {"key": "application/run/main_scene", "value": "res://scenes/sim_arena.tscn"})

        out_dir = self.work_dir / "captures"
        t0 = time.perf_counter()
        resp = self.daemon.call(
            "sim.step_and_capture",
            {
                "scene_path": "res://scenes/sim_arena.tscn",
                "restart": True,
                "viewport_size": [512, 384],
                "seed": 1337,
                "ticks": 120,
                "fixed_dt": 1.0 / 60.0,
                "inputs": [
                    {"tick": 10, "type": "action_press", "action": "move_right"},
                    {"tick": 90, "type": "action_release", "action": "move_right"},
                ],
                "captures": ["rgb", "depth", "normal", "node_id_mask"],
                "output_dir": str(out_dir),
                "prefix": "parity",
                "depth_near": 0.1,
                "depth_far": 30.0,
            },
        )
        sim_ms = (time.perf_counter() - t0) * 1000.0
        res = resp["results"][0]
        arts = resp.get("artifacts", [])
        art_by_kind = {a["kind"]: Path(a["path"]) for a in arts}
        for kind in ("rgb", "depth", "node_id_mask"):
            assert kind in art_by_kind and art_by_kind[kind].is_file(), f"Missing artifact {kind}: {arts}"
        normal_path = out_dir / "parity_normal.png"
        assert normal_path.is_file(), f"Missing normal capture at {normal_path}"

        # Verify unlocked 120 ticks actually simulated gravity & input!
        q_player = self.daemon.call("sim.query_node", {"node_path": "Player", "properties": ["position", "ticks_moved"]})["results"][0]
        q_crate = self.daemon.call("sim.query_node", {"node_path": "FallingCrate", "properties": ["position"]})["results"][0]
        p_props = q_player.get("properties", q_player)
        c_props = q_crate.get("properties", q_crate)
        player_x = p_props["position"][0] if isinstance(p_props["position"], list) else p_props["position"]["x"]
        crate_y = c_props["position"][1] if isinstance(c_props["position"], list) else c_props["position"]["y"]
        assert player_x > 1.5, f"Player did not move right under scheduled input! player={p_props}"
        assert crate_y < 1.5, f"FallingCrate did not fall under 120 ticks of gravity! crate={c_props}"

        # Query tree, physics raycast, eval
        qt = self.daemon.call("sim.query_tree", {"max_depth": 4})["results"][0]
        assert qt.get("name") == "SimArena" or qt.get("tree", {}).get("name") == "SimArena", qt
        qp = self.daemon.call(
            "sim.query_physics",
            {"space": "3d", "query_type": "ray", "from": [0.0, 5.0, 0.0], "to": [0.0, -5.0, 0.0]},
        )["results"][0]
        assert qp.get("hit") is True, qp
        qe = self.daemon.call("sim.eval", {"node_path": "Player", "expression": "ticks_moved"})["results"][0]
        assert int(qe.get("value", 0)) >= 70, qe

        # Verify PNG contents: RGB richness + depth variation + normal variation + BIT-EXACT node_id_mask legend!
        rw, rh, rgb_px = read_png_rgb(art_by_kind["rgb"])
        assert (rw, rh) == (512, 384), (rw, rh)
        unique_rgb = len(set(rgb_px))
        assert unique_rgb > 100, f"RGB image looks flat/blank: unique_rgb={unique_rgb}"

        dw, dh, depth_px = read_png_rgb(art_by_kind["depth"])
        assert (dw, dh) == (512, 384) and len(set(depth_px)) > 20, "Depth buffer looks flat"

        nw, nh, norm_px = read_png_rgb(normal_path)
        assert (nw, nh) == (512, 384) and len(set(norm_px)) > 15, "Normal buffer looks flat"

        mw, mh, mask_px = read_png_rgb(art_by_kind["node_id_mask"])
        assert (mw, mh) == (512, 384)
        actual_counts: Dict[Tuple[int, int, int], int] = {}
        for px in mask_px:
            if px != (0, 0, 0):
                actual_counts[px] = actual_counts.get(px, 0) + 1

        legend = res.get("node_id_mask", {}).get("legend") or res.get("legend") or {}
        assert len(legend) >= 3, f"Expected >=3 segmented nodes in legend, got: {legend}"
        verified_nodes = 0
        for id_str, entry in legend.items():
            rgb_tuple = tuple(entry["rgb"])
            expected_count = int(entry["pixel_count"])
            actual_count = actual_counts.get(rgb_tuple, 0)
            assert actual_count == expected_count, (
                f"BIT-EXACT MISMATCH for node {entry.get('path')} id={id_str} rgb={rgb_tuple}: "
                f"legend={expected_count} vs png={actual_count}"
            )
            if expected_count > 0:
                verified_nodes += 1
        assert verified_nodes >= 3, f"Expected >=3 visible segmented nodes with >0 pixels, got {verified_nodes}"

        # Copy captures to qa/ for inspection
        QA_DIR.mkdir(parents=True, exist_ok=True)
        for label, src in [
            ("rgb", art_by_kind["rgb"]),
            ("depth", art_by_kind["depth"]),
            ("normal", normal_path),
            ("node_id_mask", art_by_kind["node_id_mask"]),
        ]:
            dst = QA_DIR / f"phase34_{label}.png"
            shutil.copy2(src, dst)
            self.captured_artifacts[label] = str(dst)

        self.daemon.call("sim.stop", {})
        return (
            f"120 ticks+4 buffers in {sim_ms:.0f}ms, player_x={player_x:.2f}, crate_y={crate_y:.2f}, "
            f"rgb_colors={unique_rgb}, bit-exact legend={verified_nodes}/{len(legend)} nodes"
        )

    # -----------------------------------------------------------------------
    # 8. Debugger & Structured Runtime/Compile Telemetry
    # -----------------------------------------------------------------------

    def test_debugger_and_script_telemetry(self) -> str:
        assert self.daemon is not None
        # 8a. GDScript compile error validation
        bad_gd = self.daemon.call(
            "script.validate",
            {"language": "gdscript", "content": "extends Node\nfunc broken():\n\tvar x := \n"},
            expect_ok=False,
        )
        assert bad_gd["ok"] is False and bad_gd["diagnostics"][0]["code"] == "GDSCRIPT_COMPILE_ERROR", bad_gd

        # 8b. Shader compile error validation
        bad_shader = self.daemon.call(
            "script.validate",
            {"language": "gdshader", "content": "shader_type spatial;\nvoid fragment() {\n\tALBEDO = undefined_symbol;\n}\n"},
            expect_ok=False,
        )
        assert bad_shader["ok"] is False and bad_shader["diagnostics"][0]["code"] == "SHADER_COMPILE_ERROR", bad_shader

        # 8c. Seeded GDScript runtime error during sim.step -> exact script, line, function, stack_trace, locals
        self.daemon.call(
            "script.create",
            {
                "path": "res://scripts/crash_seed.gd",
                "content": """extends Node

var triggered := false

func trigger_bug(depth: int) -> void:
	var hp := 42
	var tag := "hero"
	var target = null
	target.explode()

func _physics_process(_delta: float) -> void:
	if not triggered:
		triggered = true
		trigger_bug(3)
""",
            },
        )
        self.daemon.call(
            "scene.create",
            {"path": "res://scenes/crash_scene.tscn", "root_class": "Node", "root_name": "CrashRoot", "script": "res://scripts/crash_seed.gd"},
        )
        self.daemon.call("debug.clear", {})
        self.daemon.call("sim.start", {"scene_path": "res://scenes/crash_scene.tscn", "viewport_size": [128, 128]})
        self.daemon.call("sim.step", {"ticks": 3})

        diag_res = self.daemon.call("debug.get_diagnostics", {"include_warnings": True})["results"][0]
        diag_list = diag_res.get("diagnostics", [])
        rt_errs = [d for d in diag_list if d.get("code") == "RUNTIME_SCRIPT_ERROR" or "crash_seed.gd" in str(d)]
        assert len(rt_errs) >= 1, f"Expected RUNTIME_SCRIPT_ERROR in debug.get_diagnostics, got: {json.dumps(diag_res, indent=2)}"
        err0 = rt_errs[0]
        assert "crash_seed.gd" in str(err0.get("script", "")), err0
        assert int(err0.get("line", 0)) == 9, f"Expected line 9, got {err0}"
        assert err0.get("function") == "trigger_bug", f"Expected function='trigger_bug', got {err0}"
        st = err0.get("stack_trace", [])
        assert len(st) >= 1, f"Missing stack_trace in {err0}"
        top_locals = st[0].get("locals", {})
        assert top_locals.get("hp") == 42 and top_locals.get("tag") == "hero", f"Expected hp=42, tag='hero' in locals, got: {top_locals}"

        # 8d. debug.get_stack_trace, debug.get_metrics, debug.objectdb_snapshot, debug.start_server/stop_server
        self.daemon.call("debug.get_stack_trace", {"include_locals": True})
        metrics = self.daemon.call("debug.get_metrics", {})["results"][0]
        m_dict = metrics.get("monitors", metrics.get("metrics", metrics))
        assert "memory/static" in m_dict and "time/fps" in m_dict, metrics

        odb = self.daemon.call("debug.objectdb_snapshot", {"include_objects": False})["results"][0]
        assert int(odb.get("object_count", odb.get("total_objects", 0))) > 0, odb

        srv = self.daemon.call("debug.start_server", {"port": 16007})["results"][0]
        assert srv
        self.daemon.call("debug.stop_server", {"kill_child": True})
        self.daemon.call("sim.stop", {})
        return f"RUNTIME_SCRIPT_ERROR at {err0['script']}:{err0['line']} in {err0['function']}() locals={{hp:42,tag:'hero'}} + SHADER_COMPILE_ERROR + metrics OK"

    # -----------------------------------------------------------------------
    # 9. Standalone Windows Export & Execution
    # -----------------------------------------------------------------------

    def test_project_export_and_run_exe(self) -> str:
        assert self.daemon is not None
        # Add an autoload too to cover project.add_autoload
        self.daemon.call("script.create", {"path": "res://scripts/global_state.gd", "content": "extends Node\nvar ready_ok := true\n"})
        self.daemon.call("project.add_autoload", {"name": "GlobalState", "path": "res://scripts/global_state.gd"})

        export_dir = self.work_dir / "exported"
        export_dir.mkdir(parents=True, exist_ok=True)
        exe_out = export_dir / "parity_game.exe"
        pck_out = export_dir / "parity_game.pck"
        zip_out = export_dir / "parity_game.zip"

        self.daemon.call(
            "project.export_preset_upsert",
            {
                "name": "Windows Desktop",
                "platform": "Windows Desktop",
                "export_path": str(exe_out),
                "runnable": True,
                "embed_pck": True,
            },
        )
        exp_resp = self.daemon.call("project.export", {"preset": "Windows Desktop", "output_path": str(exe_out), "debug": True})
        arts = exp_resp.get("artifacts", [])
        assert any(a["kind"] == "export_bin" for a in arts), f"Expected export_bin artifact, got {arts}"
        assert exe_out.is_file() and exe_out.stat().st_size > 1_000_000, f"Exported exe missing/too small: {exe_out}"

        # Also test export_pack and export_zip
        self.daemon.call("project.export_pack", {"preset": "Windows Desktop", "output_path": str(pck_out), "debug": True})
        assert pck_out.is_file() and pck_out.stat().st_size > 0
        self.daemon.call("project.export_zip", {"preset": "Windows Desktop", "output_path": str(zip_out), "debug": True})
        assert zip_out.is_file() and zip_out.stat().st_size > 0

        # Execute the exported standalone Windows .exe headlessly!
        t0 = time.perf_counter()
        p = subprocess.run(
            [str(exe_out), "--headless", "--rendering-driver", "dummy", "--quit-after", "5"],
            text=True,
            capture_output=True,
            timeout=20,
        )
        run_ms = (time.perf_counter() - t0) * 1000.0
        assert p.returncode == 0, f"Exported exe exited with rc={p.returncode}\nstdout={p.stdout}\nstderr={p.stderr}"
        return f"exported {exe_out.stat().st_size:,} B .exe + .pck + .zip; standalone --headless --quit-after 5 rc=0 ({run_ms:.0f}ms)"

    # -----------------------------------------------------------------------
    # 10. 100% Parity Matrix Coverage Audit
    # -----------------------------------------------------------------------

    def test_parity_matrix_coverage(self) -> str:
        pm = json.loads(PARITY_MATRIX_PATH.read_text(encoding="utf-8"))
        # Map every canonical service name in parity_matrix.json -> passing test name(s) in this suite
        service_to_test = {
            "AuthoringCore": "test_protocol_and_system",
            "AuthoringBuild": "test_protocol_and_system",
            "IntrospectionService": "test_protocol_and_system",
            "ProjectService": "test_atomic_transaction_rollback",
            "SceneService": "test_atomic_transaction_rollback",
            "ResourceService": "test_geometry_and_rigging",
            "AssetService": "test_assets_and_reference_safe_fs",
            "AssetImportService": "test_assets_and_reference_safe_fs",
            "FileSystemService": "test_assets_and_reference_safe_fs",
            "LocalizationService": "test_assets_and_reference_safe_fs",
            "LocalizationAuthoringService": "test_assets_and_reference_safe_fs",
            "GeometryService": "test_geometry_and_rigging",
            "GeometryAuthoringService": "test_geometry_and_rigging",
            "RigService": "test_geometry_and_rigging",
            "BakeService": "test_baking_services",
            "TileMapService": "test_declarative_solvers",
            "TileMapAuthoringService": "test_declarative_solvers",
            "GridMapService": "test_declarative_solvers",
            "GridMapAuthoringService": "test_declarative_solvers",
            "AnimationService": "test_declarative_solvers",
            "RunService": "test_sim_and_offscreen_gpu_capture",
            "DebuggerService": "test_debugger_and_script_telemetry",
            "TelemetryService": "test_debugger_and_script_telemetry",
            "ExportService": "test_project_export_and_run_exe",
        }

        total_extract = 0
        covered_extract = 0
        uncovered: List[str] = []
        for section in ("editor_files", "module_editor_files", "platform_export_files", "build_gates"):
            for entry in pm.get(section, []):
                if not isinstance(entry, dict) or entry.get("classification") != "extract_to_authoring_service":
                    continue
                total_extract += 1
                svc = entry.get("target_service") or entry.get("service") or ("AuthoringBuild" if section == "build_gates" else "")
                mapped_test = service_to_test.get(svc)
                if mapped_test and mapped_test in self.passed_tests:
                    covered_extract += 1
                else:
                    uncovered.append(f"{section}:{entry.get('path')} (svc={svc}, test={mapped_test})")

        assert total_extract > 0 and covered_extract == total_extract, (
            f"Parity matrix extract coverage {covered_extract}/{total_extract} incomplete! Uncovered: {uncovered[:10]}"
        )
        return f"{covered_extract}/{total_extract} (100.0%) extract_to_authoring_service items mapped to passing tests"

    def run_all(self) -> int:
        # Initialize clean test project first via one-shot project.init
        init_req = json.dumps(
            {
                "id": "init",
                "ops": [
                    {
                        "cmd": "project.init",
                        "args": {
                            "path": str(self.proj_dir),
                            "name": "GodotAgentParitySuite",
                            "rendering_method": "forward_plus",
                            "viewport_width": 512,
                            "viewport_height": 384,
                        },
                    }
                ],
            }
        )
        p_init = subprocess.run(
            [str(self.binary), "--headless", "--rendering-driver", "dummy", "--exec", init_req],
            text=True,
            capture_output=True,
            timeout=20,
        )
        assert p_init.returncode == 0 and json.loads(p_init.stdout)["ok"] is True, (
            f"project.init failed: rc={p_init.returncode} out={p_init.stdout} err={p_init.stderr}"
        )

        # Start persistent warm Vulkan offscreen GPU daemon for the entire parity suite!
        self.daemon = StdioDaemonClient(self.binary, project_dir=self.proj_dir, driver="vulkan")
        self.daemon.start()
        try:
            self.run_test("test_protocol_and_system", self.test_protocol_and_system)
            self.run_test("test_warm_sockets_and_cli_mcp", self.test_warm_sockets_and_cli_mcp)
            self.run_test("test_atomic_transaction_rollback", self.test_atomic_transaction_rollback)
            self.run_test("test_assets_and_reference_safe_fs", self.test_assets_and_reference_safe_fs)
            self.run_test("test_geometry_and_rigging", self.test_geometry_and_rigging)
            self.run_test("test_baking_services", self.test_baking_services)
            self.run_test("test_declarative_solvers", self.test_declarative_solvers)
            self.run_test("test_sim_and_offscreen_gpu_capture", self.test_sim_and_offscreen_gpu_capture)
            self.run_test("test_debugger_and_script_telemetry", self.test_debugger_and_script_telemetry)
            self.run_test("test_project_export_and_run_exe", self.test_project_export_and_run_exe)
            self.run_test("test_parity_matrix_coverage", self.test_parity_matrix_coverage)
        finally:
            rc, stderr_text = self.daemon.close()
            leaked = "objectdb instances were leaked" in stderr_text.lower() or "leaked at exit" in stderr_text.lower()
            print(f"\n[DAEMON TEARDOWN] rc={rc} objectdb_leaks={leaked}")
            if rc != 0 or leaked:
                self.results.append(
                    {
                        "name": "test_daemon_clean_teardown",
                        "status": "FAIL",
                        "ms": 0.0,
                        "error": f"Daemon exited rc={rc}, leaked={leaked}\nstderr tail:\n{stderr_text[-1500:]}",
                    }
                )
            else:
                self.results.append(
                    {
                        "name": "test_daemon_clean_teardown",
                        "status": "PASS",
                        "ms": 0.0,
                        "detail": "rc=0, 0 ObjectDB leaks",
                    }
                )
                print("[PASS] test_daemon_clean_teardown rc=0, 0 ObjectDB leaks")

        passed = sum(1 for r in self.results if r["status"] == "PASS")
        failed = sum(1 for r in self.results if r["status"] == "FAIL")
        summary = {
            "binary": str(self.binary),
            "passed": passed,
            "failed": failed,
            "total": len(self.results),
            "commands_registered": len(self.schema_commands),
            "captured_artifacts": self.captured_artifacts,
            "tests": self.results,
        }
        QA_DIR.mkdir(parents=True, exist_ok=True)
        report_path = QA_DIR / "phase34_parity_report.json"
        report_path.write_text(json.dumps(summary, indent=2), encoding="utf-8")
        print(f"\n=== PARITY SUITE SUMMARY: {passed}/{len(self.results)} PASSED, {failed} FAILED ===")
        print(f"Report written to {report_path}")

        if not self.keep_temp:
            shutil.rmtree(self.work_dir, ignore_errors=True)
        else:
            print(f"Temp workspace kept at: {self.work_dir}")

        return 0 if failed == 0 else 1


def main() -> int:
    parser = argparse.ArgumentParser(description="Run godot-agent Phase 3+4 parity suite.")
    parser.add_argument("--binary", default=str(DEFAULT_BIN), help="Path to godot-agent executable.")
    parser.add_argument("--keep-temp", action="store_true", help="Keep temporary project workspace.")
    args = parser.parse_args()
    suite = ParitySuite(Path(args.binary).resolve(), keep_temp=args.keep_temp)
    return suite.run_all()


if __name__ == "__main__":
    raise SystemExit(main())

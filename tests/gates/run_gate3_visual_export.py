#!/usr/bin/env python3
"""
tests/gates/run_gate3_visual_export.py

Acceptance Gate 3 — Visual & Export End-to-End Test for godot-agent.
Builds a brand-new 2D + 3D + Control UI Godot project strictly through
godot-agent daemon calls (ZERO manual .tscn / .tres / .import / project.godot edits),
imports externally generated raw .glb / .png / .wav assets, bakes VHACD multi-convex
collisions and a 3D NavigationMesh, paints a 2D TileMapLayer terrain strip,
fast-steps 120 unlocked deterministic physics ticks with scheduled inputs,
captures offscreen GPU rgb + depth + bit-exact node_id_mask PNGs (plus false-color
visualization), exports a standalone Windows .exe, and smoke-tests the exported binary.

Zero third-party Python dependencies (pure stdlib).
"""

from __future__ import annotations

import argparse
import json
import math
import shutil
import struct
import subprocess
import sys
import threading
import time
import wave
import zlib
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

REPO_ROOT = Path(__file__).resolve().parent.parent.parent
DEFAULT_BIN = REPO_ROOT / "bin" / "godot-agent.exe"
DEFAULT_QA_DIR = REPO_ROOT / "qa" / "gate3"


# ---------------------------------------------------------------------------
# Pure-Python PNG Encoder / Decoder
# ---------------------------------------------------------------------------


def _png_chunk(chunk_type: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(chunk_type + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + chunk_type + data + struct.pack(">I", crc)


def write_rgba_png(path: Path, width: int, height: int, pixel_fn) -> None:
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


def write_rgb_png_from_pixels(path: Path, width: int, height: int, pixels: List[Tuple[int, int, int]]) -> None:
    raw = bytearray()
    idx = 0
    for _y in range(height):
        raw.append(0)
        for _x in range(width):
            r, g, b = pixels[idx]
            idx += 1
            raw.extend((r & 0xFF, g & 0xFF, b & 0xFF))
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    png = (
        b"\x89PNG\r\n\x1a\n"
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", zlib.compress(bytes(raw), 6))
        + _png_chunk(b"IEND", b"")
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)


def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def read_png_rgb(path: Path) -> Tuple[int, int, List[Tuple[int, int, int]]]:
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
            w, h, bit_depth, color_type, _c, _f, interlace = struct.unpack(">IIBBBBB", cdata)
            assert bit_depth == 8 and interlace == 0, f"Unsupported PNG format in {path}"
        elif ctype == b"IDAT":
            idat.extend(cdata)
        elif ctype == b"IEND":
            break

    bpp_map = {0: 1, 2: 3, 4: 2, 6: 4}
    assert color_type in bpp_map, f"Unsupported PNG color_type={color_type}"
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
                out = (val + _paeth(a, b, c)) & 0xFF
            else:
                raise ValueError(f"Unknown PNG filter {ftype}")
            recon[row_off + x] = out

    pixels: List[Tuple[int, int, int]] = []
    if color_type == 0:
        for i in range(len(recon)):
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


# ---------------------------------------------------------------------------
# External Raw Asset Generators (GLB 3D Arch Monument, PNG Atlas/Texture, WAV)
# ---------------------------------------------------------------------------


def _append_box(
    positions: List[Tuple[float, float, float]],
    normals: List[Tuple[float, float, float]],
    uvs: List[Tuple[float, float]],
    indices: List[int],
    cx: float,
    cy: float,
    cz: float,
    sx: float,
    sy: float,
    sz: float,
) -> None:
    """Append an axis-aligned box with outward-facing CCW triangles and exact normals."""
    hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5
    x0, x1 = cx - hx, cx + hx
    y0, y1 = cy - hy, cy + hy
    z0, z1 = cz - hz, cz + hz

    faces = [
        # +Z front
        ((0.0, 0.0, 1.0), [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)]),
        # -Z back
        ((0.0, 0.0, -1.0), [(x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0)]),
        # +X right
        ((1.0, 0.0, 0.0), [(x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1)]),
        # -X left
        ((-1.0, 0.0, 0.0), [(x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0)]),
        # +Y top
        ((0.0, 1.0, 0.0), [(x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0)]),
        # -Y bottom
        ((0.0, -1.0, 0.0), [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)]),
    ]
    quad_uvs = [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]
    for n, verts in faces:
        base = len(positions)
        for v, uv in zip(verts, quad_uvs):
            positions.append(v)
            normals.append(n)
            uvs.append(uv)
        indices.extend([base, base + 1, base + 2, base, base + 2, base + 3])


def generate_arch_monument_glb(path: Path) -> None:
    """
    Generate a valid binary glTF 2.0 (.glb) architectural portal/arch monument
    with exact vertex normals, UVs, and warm golden PBR metallicRoughness material.
    The concave archway shape makes it visually distinctive AND an ideal target for VHACD.
    """
    positions: List[Tuple[float, float, float]] = []
    normals: List[Tuple[float, float, float]] = []
    uvs: List[Tuple[float, float]] = []
    indices: List[int] = []

    # Left pedestal & pillar
    _append_box(positions, normals, uvs, indices, -1.25, 0.18, 0.0, 0.95, 0.36, 0.95)
    _append_box(positions, normals, uvs, indices, -1.25, 1.38, 0.0, 0.62, 2.04, 0.62)
    # Right pedestal & pillar
    _append_box(positions, normals, uvs, indices, 1.25, 0.18, 0.0, 0.95, 0.36, 0.95)
    _append_box(positions, normals, uvs, indices, 1.25, 1.38, 0.0, 0.62, 2.04, 0.62)
    # Upper lintel beam spanning both pillars
    _append_box(positions, normals, uvs, indices, 0.0, 2.66, 0.0, 3.65, 0.52, 0.88)
    # Stepped crown & finial
    _append_box(positions, normals, uvs, indices, 0.0, 3.12, 0.0, 2.15, 0.40, 0.66)
    _append_box(positions, normals, uvs, indices, 0.0, 3.50, 0.0, 0.72, 0.36, 0.48)

    pos_bytes = bytearray()
    for x, y, z in positions:
        pos_bytes.extend(struct.pack("<3f", x, y, z))
    norm_bytes = bytearray()
    for nx, ny, nz in normals:
        norm_bytes.extend(struct.pack("<3f", nx, ny, nz))
    uv_bytes = bytearray()
    for u, v in uvs:
        uv_bytes.extend(struct.pack("<2f", u, v))
    idx_bytes = bytearray()
    for idx in indices:
        idx_bytes.extend(struct.pack("<H", idx))
    while len(idx_bytes) % 4 != 0:
        idx_bytes.append(0)

    off_pos = 0
    off_norm = len(pos_bytes)
    off_uv = off_norm + len(norm_bytes)
    off_idx = off_uv + len(uv_bytes)
    bin_blob = bytes(pos_bytes + norm_bytes + uv_bytes + idx_bytes)

    xs = [p[0] for p in positions]
    ys = [p[1] for p in positions]
    zs = [p[2] for p in positions]

    gltf = {
        "asset": {"version": "2.0", "generator": "godot-agent-gate3-e2e"},
        "scene": 0,
        "scenes": [{"name": "BeaconArchScene", "nodes": [0]}],
        "nodes": [{"name": "ArchMesh", "mesh": 0}],
        "materials": [
            {
                "name": "GildedBronzeMat",
                "pbrMetallicRoughness": {
                    "baseColorFactor": [0.92, 0.68, 0.20, 1.0],
                    "metallicFactor": 0.42,
                    "roughnessFactor": 0.32,
                },
                "emissiveFactor": [0.05, 0.03, 0.01],
            }
        ],
        "meshes": [
            {
                "name": "ArchMonumentMesh",
                "primitives": [
                    {
                        "attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2},
                        "indices": 3,
                        "material": 0,
                    }
                ],
            }
        ],
        "buffers": [{"byteLength": len(bin_blob)}],
        "bufferViews": [
            {"buffer": 0, "byteOffset": off_pos, "byteLength": len(pos_bytes), "target": 34962},
            {"buffer": 0, "byteOffset": off_norm, "byteLength": len(norm_bytes), "target": 34962},
            {"buffer": 0, "byteOffset": off_uv, "byteLength": len(uv_bytes), "target": 34962},
            {"buffer": 0, "byteOffset": off_idx, "byteLength": len(indices) * 2, "target": 34963},
        ],
        "accessors": [
            {
                "bufferView": 0,
                "componentType": 5126,
                "count": len(positions),
                "type": "VEC3",
                "min": [min(xs), min(ys), min(zs)],
                "max": [max(xs), max(ys), max(zs)],
            },
            {
                "bufferView": 1,
                "componentType": 5126,
                "count": len(normals),
                "type": "VEC3",
            },
            {
                "bufferView": 2,
                "componentType": 5126,
                "count": len(uvs),
                "type": "VEC2",
            },
            {
                "bufferView": 3,
                "componentType": 5123,
                "count": len(indices),
                "type": "SCALAR",
                "min": [0],
                "max": [len(positions) - 1],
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


def generate_terrain_atlas_png(path: Path) -> None:
    """
    Generate a crisp 128x64 (4x2 of 32x32 tiles) multi-tile terrain atlas PNG:
      (0,0) Top-grass + warm stone brick block (surface center)
      (1,0) Deep cut cobblestone masonry (underground / body)
      (2,0) Top-left grass-capped stone corner
      (3,0) Top-right grass-capped stone corner
      (0,1) Mossy stone block
      (1,1) Gold-inlaid rune stone block
      (2,1), (3,1) Transparent empty tiles (for tileset.prune_empty_tiles)
    """

    def px(x: int, y: int) -> Tuple[int, int, int, int]:
        tx, ty = x // 32, y // 32
        lx, ly = x % 32, y % 32

        if ty == 1 and tx >= 2:
            return (0, 0, 0, 0)

        # Base stone masonry pattern
        brick_row = ly // 8
        brick_offset = 8 if (brick_row % 2 == 1) else 0
        bx = (lx + brick_offset) % 16
        by = ly % 8
        is_mortar = (by == 0) or (bx == 0)
        is_highlight = (by == 1) or (bx == 1)

        if ty == 0 and tx in (0, 2, 3):
            # Lush grass cap on top 9 pixels with wavy tufts
            tuft = 8 + ((lx * 5 + tx * 3) % 4)
            is_left_edge = (tx == 2 and lx < 4)
            is_right_edge = (tx == 3 and lx >= 28)
            if ly < tuft or is_left_edge or is_right_edge:
                if ly < 3:
                    return (98, 214, 92, 255)  # sunlit grass highlight
                if ly < 7:
                    return (56, 178, 74, 255)  # rich emerald grass
                return (36, 128, 56, 255)  # shadowed grass underside
            if is_mortar:
                return (52, 46, 56, 255)
            if is_highlight:
                return (142, 120, 96, 255)
            return (116, 94, 74, 255)

        if ty == 0 and tx == 1:
            # Deep slate stone masonry
            if is_mortar:
                return (34, 40, 52, 255)
            if is_highlight:
                return (104, 118, 138, 255)
            return (78, 90, 108, 255)

        if ty == 1 and tx == 0:
            # Mossy cobblestone
            if is_mortar:
                return (38, 58, 46, 255)
            if ((lx * 7 + ly * 11) % 19) < 4:
                return (62, 166, 84, 255)
            return (92, 102, 114, 255)

        # (1, 1): Gold-inlaid rune stone
        if lx in (0, 31) or ly in (0, 31):
            return (36, 42, 54, 255)
        dist = abs(lx - 15.5) + abs(ly - 15.5)
        if 7.0 <= dist <= 10.5:
            return (236, 186, 56, 255)
        if dist < 4.0:
            return (64, 224, 208, 255)
        return (72, 82, 98, 255)

    write_rgba_png(path, 128, 64, px)


def generate_floor_texture_png(path: Path) -> None:
    """Generate a crisp 128x128 architectural tile grid texture for the 3D ground platform."""

    def px(x: int, y: int) -> Tuple[int, int, int, int]:
        tx, ty = x // 64, y // 64
        lx, ly = x % 64, y % 64
        checker = (tx + ty) % 2
        if lx < 2 or ly < 2 or lx >= 62 or ly >= 62:
            return (46, 62, 78, 255)  # crisp grout seam
        if lx == 2 or ly == 2:
            return (138, 154, 170, 255)  # top-left bevel highlight
        if checker == 0:
            return (96, 110, 126, 255)
        return (78, 92, 108, 255)

    write_rgba_png(path, 128, 128, px)


def generate_chime_wav(path: Path) -> None:
    """Generate a real 16-bit PCM WAV major-triad chime."""
    path.parent.mkdir(parents=True, exist_ok=True)
    sr = 22050
    n_samples = int(sr * 0.35)
    freqs = (523.25, 659.25, 783.99)  # C5, E5, G5
    frames = bytearray()
    for i in range(n_samples):
        t = i / sr
        env = min(1.0, t / 0.015) * math.exp(-t * 6.5)
        s = sum(math.sin(2.0 * math.pi * f * t) for f in freqs) / len(freqs)
        val = int(max(-32767, min(32767, 20000.0 * env * s)))
        frames.extend(struct.pack("<h", val))
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(bytes(frames))


# ---------------------------------------------------------------------------
# False-Color Visualization Builder for node_id_mask
# ---------------------------------------------------------------------------

FALSE_COLOR_PALETTE: List[Tuple[int, int, int]] = [
    (239, 71, 111),   # vivid coral-crimson
    (6, 214, 160),    # bright emerald-mint
    (255, 209, 102),  # warm gold
    (17, 138, 178),   # ocean cyan-blue
    (168, 85, 247),   # electric violet
    (251, 146, 60),   # vibrant orange
    (56, 189, 248),   # sky blue
    (244, 114, 182),  # bright rose
    (163, 230, 53),   # lime
    (248, 250, 252),  # crisp white
]


def render_node_id_mask_viz(
    mask_path: Path,
    legend: Dict[str, Dict[str, Any]],
    out_viz_path: Path,
) -> None:
    """Create a high-contrast false-color segmentation visualization with 1px boundaries."""
    w, h, pixels = read_png_rgb(mask_path)
    color_map: Dict[Tuple[int, int, int], Tuple[int, int, int]] = {(0, 0, 0): (18, 22, 30)}
    for idx, (_id_str, entry) in enumerate(sorted(legend.items(), key=lambda kv: int(kv[0]))):
        raw_rgb = tuple(entry["rgb"])
        color_map[raw_rgb] = FALSE_COLOR_PALETTE[idx % len(FALSE_COLOR_PALETTE)]

    viz: List[Tuple[int, int, int]] = []
    for y in range(h):
        row = y * w
        for x in range(w):
            cur = pixels[row + x]
            # Draw dark contrast border when neighboring pixel has a different ID
            is_edge = False
            if cur != (0, 0, 0):
                if x + 1 < w and pixels[row + x + 1] != cur:
                    is_edge = True
                elif y + 1 < h and pixels[row + w + x] != cur:
                    is_edge = True
            if is_edge:
                viz.append((10, 12, 16))
            else:
                viz.append(color_map.get(cur, (255, 0, 255)))

    write_rgb_png_from_pixels(out_viz_path, w, h, viz)


# ---------------------------------------------------------------------------
# Warm Stdio Daemon Client
# ---------------------------------------------------------------------------


class StdioDaemonClient:
    def __init__(self, binary: Path, project_dir: Path, driver: str = "vulkan") -> None:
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
        self.project_dir.mkdir(parents=True, exist_ok=True)
        cmd = [
            str(self.binary),
            "--headless",
            "--rendering-driver",
            self.driver,
            "--path",
            str(self.project_dir),
            "--daemon-stdio",
        ]
        self.proc = subprocess.Popen(
            cmd,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        self._stderr_thread = threading.Thread(target=self._drain_stderr, daemon=True)
        self._stderr_thread.start()

    def request(self, ops: List[Dict[str, Any]], atomic: bool = False, expect_ok: bool = True) -> Dict[str, Any]:
        assert self.proc is not None and self.proc.stdin is not None and self.proc.stdout is not None
        self._req_id += 1
        req = {"id": f"g3-{self._req_id}", "atomic": atomic, "ops": ops}
        line = (json.dumps(req, separators=(",", ":")) + "\n").encode("utf-8")
        self.proc.stdin.write(line)
        self.proc.stdin.flush()
        resp_line = self.proc.stdout.readline()
        if not resp_line:
            stderr_txt = self.get_stderr()
            raise RuntimeError(f"Daemon EOF on request {req['id']}! stderr:\n{stderr_txt}")
        resp = json.loads(resp_line.decode("utf-8"))
        if expect_ok and not resp.get("ok"):
            raise RuntimeError(
                f"Daemon request {req['id']} failed: {json.dumps(resp, indent=2)}\nstderr:\n{self.get_stderr()}"
            )
        return resp

    def call(self, cmd: str, args: Dict[str, Any], atomic: bool = False, expect_ok: bool = True) -> Dict[str, Any]:
        return self.request([{"cmd": cmd, "args": args}], atomic=atomic, expect_ok=expect_ok)

    def get_stderr(self) -> str:
        return b"".join(self._stderr_chunks).decode("utf-8", errors="replace")

    def shutdown(self) -> Tuple[int, str]:
        if self.proc is None:
            return 0, ""
        try:
            self.call("system.shutdown", {}, expect_ok=False)
        except Exception:
            pass
        try:
            rc = self.proc.wait(timeout=15)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            rc = self.proc.wait(timeout=5)
        if self._stderr_thread is not None:
            self._stderr_thread.join(timeout=5)
        return rc, self.get_stderr()


# ---------------------------------------------------------------------------
# Gate 3 End-to-End Execution
# ---------------------------------------------------------------------------


def run_gate3(binary: Path, qa_dir: Path, verbose: bool = True) -> Dict[str, Any]:
    t_total_start = time.perf_counter()
    raw_dir = qa_dir / "raw_assets"
    proj_dir = qa_dir / "project"
    build_dir = qa_dir / "build"

    # Clean previous Gate 3 outputs
    for d in (raw_dir, proj_dir, build_dir):
        if d.exists():
            shutil.rmtree(d)
    qa_dir.mkdir(parents=True, exist_ok=True)
    raw_dir.mkdir(parents=True, exist_ok=True)
    build_dir.mkdir(parents=True, exist_ok=True)

    # 1. Generate raw external source assets
    raw_glb = raw_dir / "beacon.glb"
    raw_atlas = raw_dir / "terrain_atlas.png"
    raw_floor = raw_dir / "floor_checker.png"
    raw_wav = raw_dir / "chime.wav"

    generate_arch_monument_glb(raw_glb)
    generate_terrain_atlas_png(raw_atlas)
    generate_floor_texture_png(raw_floor)
    generate_chime_wav(raw_wav)

    # Stage ONLY raw source assets into project/assets/ (ZERO .tscn/.tres/.import/project.godot!)
    assets_dir = proj_dir / "assets"
    assets_dir.mkdir(parents=True, exist_ok=True)
    for src in (raw_glb, raw_atlas, raw_floor, raw_wav):
        shutil.copy2(src, assets_dir / src.name)

    if verbose:
        print(f"[Gate 3] Generated raw assets in {raw_dir} and staged to {assets_dir}")

    # 2. Initialize project via one-shot --exec project.init before starting persistent daemon
    init_req = json.dumps(
        {
            "id": "g3-init",
            "atomic": True,
            "ops": [
                {
                    "cmd": "project.init",
                    "args": {
                        "path": str(proj_dir),
                        "name": "Gate3VisualShowcase",
                        "main_scene": "res://scenes/main.tscn",
                        "rendering_method": "forward_plus",
                        "viewport_width": 640,
                        "viewport_height": 480,
                    },
                }
            ],
        },
        separators=(",", ":"),
    )
    p_init = subprocess.run(
        [str(binary), "--headless", "--rendering-driver", "dummy", "--exec", init_req],
        capture_output=True,
        text=True,
        timeout=20,
    )
    assert p_init.returncode == 0 and json.loads(p_init.stdout).get("ok") is True, (
        f"project.init failed: rc={p_init.returncode} out={p_init.stdout} err={p_init.stderr}"
    )

    daemon = StdioDaemonClient(binary=binary, project_dir=proj_dir, driver="vulkan")
    daemon.start()
    report: Dict[str, Any] = {"ok": False}

    try:
        # Configure settings & input map strictly via daemon calls
        daemon.call("system.ping", {})
        daemon.request(
            [
                {
                    "cmd": "project.set_settings",
                    "args": {
                        "settings": {
                            "application/run/main_scene": "res://scenes/main.tscn",
                            "physics/3d/default_gravity": 9.8,
                        }
                    },
                },
                {
                    "cmd": "project.set_input_map",
                    "args": {
                        "action": "move_right",
                        "deadzone": 0.2,
                        "events": [
                            {"type": "key", "keycode": "D"},
                            {"type": "key", "keycode": "Right"},
                        ],
                    },
                },
            ],
            atomic=True,
        )

        # 3. Scan & import all raw assets with deterministic UIDs
        daemon.call("asset.scan", {"deterministic_uid": True, "full": True})
        imported_uids: Dict[str, str] = {}
        for res_path in (
            "res://assets/beacon.glb",
            "res://assets/terrain_atlas.png",
            "res://assets/floor_checker.png",
            "res://assets/chime.wav",
        ):
            imp = daemon.call("asset.import", {"path": res_path, "deterministic_uid": True})["results"][0]
            uid = imp.get("uid", "")
            assert uid.startswith("uid://"), f"Expected deterministic uid:// for {res_path}, got: {imp}"
            # Verify round-trip UID resolution
            resolved = daemon.call("asset.uid_resolve", {"uid": uid})["results"][0]
            assert resolved.get("path") == res_path, f"UID round-trip mismatch: {resolved} != {res_path}"
            imported_uids[res_path] = uid

        # Verify .import sidecars and .godot/imported/ outputs (.scn, .ctex, .sample)
        imported_dir = proj_dir / ".godot" / "imported"
        assert imported_dir.is_dir(), f"Missing .godot/imported dir: {imported_dir}"
        imported_files = [p.name for p in imported_dir.iterdir() if p.is_file()]
        has_scn = any(f.endswith(".scn") and "beacon.glb" in f for f in imported_files)
        has_ctex_atlas = any(f.endswith(".ctex") and "terrain_atlas.png" in f for f in imported_files)
        has_ctex_floor = any(f.endswith(".ctex") and "floor_checker.png" in f for f in imported_files)
        has_sample = any(f.endswith(".sample") and "chime.wav" in f for f in imported_files)
        assert has_scn and has_ctex_atlas and has_ctex_floor and has_sample, (
            f"Missing imported artifacts in .godot/imported/: {imported_files}"
        )
        for name in ("beacon.glb", "terrain_atlas.png", "floor_checker.png", "chime.wav"):
            assert (assets_dir / f"{name}.import").is_file(), f"Missing .import sidecar for {name}"

        if verbose:
            print(f"[Gate 3] Imported 4 raw assets with deterministic UIDs: {imported_uids}")

        # 4. Create all .tres resources strictly via daemon calls
        daemon.request(
            [
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/sky_mat.tres",
                        "class": "ProceduralSkyMaterial",
                        "properties": {
                            "sky_top_color": [0.14, 0.42, 0.82, 1.0],
                            "sky_horizon_color": [0.68, 0.84, 0.98, 1.0],
                            "ground_bottom_color": [0.22, 0.28, 0.36, 1.0],
                            "ground_horizon_color": [0.56, 0.70, 0.84, 1.0],
                        },
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/sky.tres",
                        "class": "Sky",
                        "properties": {"sky_material": "res://assets/sky_mat.tres"},
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/world_env.tres",
                        "class": "Environment",
                        "properties": {
                            "background_mode": 2,
                            "sky": "res://assets/sky.tres",
                            "ambient_light_source": 3,
                            "ambient_light_energy": 0.75,
                            "tonemap_mode": 2,
                        },
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/floor_mesh.tres",
                        "class": "BoxMesh",
                        "properties": {"size": [14.0, 0.5, 10.0]},
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/floor_mat.tres",
                        "class": "StandardMaterial3D",
                        "properties": {
                            "albedo_color": [0.92, 0.94, 0.97, 1.0],
                            "albedo_texture": "res://assets/floor_checker.png",
                            "uv1_scale": [5.0, 4.0, 1.0],
                            "roughness": 0.72,
                        },
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/floor_shape.tres",
                        "class": "BoxShape3D",
                        "properties": {"size": [14.0, 0.5, 10.0]},
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/hero_mesh.tres",
                        "class": "CapsuleMesh",
                        "properties": {"radius": 0.44, "height": 1.42},
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/hero_mat.tres",
                        "class": "StandardMaterial3D",
                        "properties": {
                            "albedo_color": [0.08, 0.84, 0.76, 1.0],
                            "roughness": 0.24,
                            "metallic": 0.15,
                        },
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/hero_shape.tres",
                        "class": "CapsuleShape3D",
                        "properties": {"radius": 0.44, "height": 1.42},
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/crate_mesh.tres",
                        "class": "BoxMesh",
                        "properties": {"size": [1.15, 1.15, 1.15]},
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/crate_mat.tres",
                        "class": "StandardMaterial3D",
                        "properties": {
                            "albedo_color": [0.94, 0.38, 0.14, 1.0],
                            "roughness": 0.34,
                        },
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/crate_shape.tres",
                        "class": "BoxShape3D",
                        "properties": {"size": [1.15, 1.15, 1.15]},
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/nav3d.tres",
                        "class": "NavigationMesh",
                        "properties": {"agent_radius": 0.45, "agent_height": 1.4},
                    },
                },
                {
                    "cmd": "resource.create",
                    "args": {
                        "path": "res://assets/hud_panel_style.tres",
                        "class": "StyleBoxFlat",
                        "properties": {
                            "bg_color": [0.06, 0.09, 0.16, 0.90],
                            "border_color": [0.16, 0.84, 0.76, 0.98],
                            "border_width_left": 2,
                            "border_width_top": 2,
                            "border_width_right": 2,
                            "border_width_bottom": 2,
                            "corner_radius_top_left": 8,
                            "corner_radius_top_right": 8,
                            "corner_radius_bottom_left": 8,
                            "corner_radius_bottom_right": 8,
                            "content_margin_left": 12.0,
                            "content_margin_top": 8.0,
                            "content_margin_right": 12.0,
                            "content_margin_bottom": 8.0,
                        },
                    },
                },
            ],
            atomic=True,
        )

        # 5. Build 2D TileSet from imported terrain_atlas.png via tileset.*
        daemon.request(
            [
                {
                    "cmd": "tileset.create",
                    "args": {
                        "path": "res://assets/terrain_tileset.tres",
                        "tile_size": [32, 32],
                        "physics_layers": 1,
                        "navigation_layers": 1,
                    },
                },
                {
                    "cmd": "tileset.auto_slice_atlas",
                    "args": {
                        "tileset_path": "res://assets/terrain_tileset.tres",
                        "texture_path": "res://assets/terrain_atlas.png",
                        "source_id": 0,
                        "texture_region_size": [32, 32],
                    },
                },
                {
                    "cmd": "tileset.prune_empty_tiles",
                    "args": {
                        "tileset_path": "res://assets/terrain_tileset.tres",
                        "source_id": 0,
                    },
                },
                {
                    "cmd": "tileset.configure_terrains",
                    "args": {
                        "tileset_path": "res://assets/terrain_tileset.tres",
                        "terrain_sets": [
                            {
                                "mode": "match_corners_and_sides",
                                "terrains": [{"name": "MeadowStone", "color": [0.22, 0.82, 0.36, 1.0]}],
                            }
                        ],
                        "tile_assignments": [
                            {
                                "source_id": 0,
                                "atlas_coords": [0, 0],
                                "terrain_set": 0,
                                "terrain": 0,
                                "peering_bits": {
                                    "left_side": 0,
                                    "right_side": 0,
                                    "bottom_side": 0,
                                    "bottom_left_corner": 0,
                                    "bottom_right_corner": 0,
                                },
                            },
                            {
                                "source_id": 0,
                                "atlas_coords": [1, 0],
                                "terrain_set": 0,
                                "terrain": 0,
                                "peering_bits": {
                                    "top_side": 0,
                                    "left_side": 0,
                                    "right_side": 0,
                                    "top_left_corner": 0,
                                    "top_right_corner": 0,
                                },
                            },
                            {
                                "source_id": 0,
                                "atlas_coords": [2, 0],
                                "terrain_set": 0,
                                "terrain": 0,
                                "peering_bits": {
                                    "right_side": 0,
                                    "bottom_side": 0,
                                    "bottom_right_corner": 0,
                                },
                            },
                            {
                                "source_id": 0,
                                "atlas_coords": [3, 0],
                                "terrain_set": 0,
                                "terrain": 0,
                                "peering_bits": {
                                    "left_side": 0,
                                    "bottom_side": 0,
                                    "bottom_left_corner": 0,
                                },
                            },
                            {
                                "source_id": 0,
                                "atlas_coords": [0, 1],
                                "terrain_set": 0,
                                "terrain": 0,
                                "peering_bits": {
                                    "top_side": 0,
                                    "right_side": 0,
                                    "top_right_corner": 0,
                                },
                            },
                            {
                                "source_id": 0,
                                "atlas_coords": [1, 1],
                                "terrain_set": 0,
                                "terrain": 0,
                                "peering_bits": {
                                    "top_side": 0,
                                    "left_side": 0,
                                    "top_left_corner": 0,
                                },
                            },
                        ],
                    },
                },
                {
                    "cmd": "tileset.set_tile_physics",
                    "args": {
                        "tileset_path": "res://assets/terrain_tileset.tres",
                        "source_id": 0,
                        "atlas_coords": [0, 0],
                        "polygons": [[[-16, -16], [16, -16], [16, 16], [-16, 16]]],
                    },
                },
            ],
            atomic=True,
        )

        # 6. Author GDScript controller strictly via script.create
        controller_gd = """extends Node3D

var tick_count: int = 0
var score: int = 0
var audio_triggered: bool = false

func _ready() -> void:
\t_refresh_hud()

func _exit_tree() -> void:
\tvar audio := get_node_or_null("ChimeAudio") as AudioStreamPlayer
\tif audio != null and audio.playing:
\t\taudio.stop()

func _physics_process(delta: float) -> void:
\ttick_count += 1
\tif tick_count == 1:
\t\tvar audio := get_node_or_null("ChimeAudio") as AudioStreamPlayer
\t\tif audio != null and audio.stream != null:
\t\t\taudio.play()
\t\t\taudio_triggered = true
\telif tick_count == 60:
\t\tvar audio := get_node_or_null("ChimeAudio") as AudioStreamPlayer
\t\tif audio != null and audio.playing:
\t\t\taudio.stop()
\tvar player := get_node_or_null("Player") as CharacterBody3D
\tif player != null:
\t\tif not player.is_on_floor():
\t\t\tplayer.velocity.y -= 9.8 * delta
\t\tif Input.is_action_pressed("move_right"):
\t\t\tplayer.velocity.x = 2.6
\t\t\tscore += 2
\t\telse:
\t\t\tplayer.velocity.x = 0.0
\t\tplayer.move_and_slide()
\t_refresh_hud()

func _refresh_hud() -> void:
\tvar stats := get_node_or_null("HUDLayer/HudPanel/HudVBox/StatsLabel") as Label
\tvar player := get_node_or_null("Player") as CharacterBody3D
\tif stats != null and player != null:
\t\tstats.text = "TICK: %03d  |  SCORE: %03d  |  HERO X: %.2f" % [tick_count, score, player.position.x]
"""
        daemon.call(
            "script.create",
            {"path": "res://scripts/showcase_controller.gd", "content": controller_gd, "validate": False},
        )

        # 7. Create combined 2D + 3D + Control UI scene strictly via scene.create + scene.patch
        daemon.call(
            "scene.create",
            {
                "path": "res://scenes/main.tscn",
                "root_class": "Node3D",
                "root_name": "Gate3Showcase",
                "script": "res://scripts/showcase_controller.gd",
                "overwrite": True,
            },
        )
        daemon.call(
            "scene.patch",
            {
                "path": "res://scenes/main.tscn",
                "ops": [
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "WorldEnvironment",
                        "type": "WorldEnvironment",
                        "properties": {"environment": "res://assets/world_env.tres"},
                    },
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "Sun",
                        "type": "DirectionalLight3D",
                        "properties": {
                            "rotation_degrees": [-42.0, 32.0, 0.0],
                            "light_energy": 1.35,
                            "shadow_enabled": True,
                        },
                    },
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "FillLight",
                        "type": "DirectionalLight3D",
                        "properties": {
                            "rotation_degrees": [-22.0, -138.0, 0.0],
                            "light_energy": 0.40,
                            "light_color": [0.76, 0.86, 1.0, 1.0],
                            "shadow_enabled": False,
                        },
                    },
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "MainCamera",
                        "type": "Camera3D",
                        "properties": {
                            "position": [0.0, 2.75, 9.2],
                            "rotation_degrees": [-11.5, 0.0, 0.0],
                            "fov": 46.0,
                            "current": True,
                        },
                    },
                    # 3D NavRegion + Floor + Imported GLB Monument
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "NavRegion3D",
                        "type": "NavigationRegion3D",
                        "properties": {"navigation_mesh": "res://assets/nav3d.tres"},
                    },
                    {
                        "op": "add_node",
                        "parent": "NavRegion3D",
                        "name": "Floor",
                        "type": "StaticBody3D",
                        "properties": {"position": [0.0, -0.25, 0.0]},
                    },
                    {
                        "op": "add_node",
                        "parent": "NavRegion3D/Floor",
                        "name": "FloorMesh",
                        "type": "MeshInstance3D",
                        "properties": {
                            "mesh": "res://assets/floor_mesh.tres",
                            "surface_material_override/0": "res://assets/floor_mat.tres",
                        },
                    },
                    {
                        "op": "add_node",
                        "parent": "NavRegion3D/Floor",
                        "name": "FloorCol",
                        "type": "CollisionShape3D",
                        "properties": {"shape": "res://assets/floor_shape.tres"},
                    },
                    {
                        "op": "instantiate_scene",
                        "parent": "NavRegion3D",
                        "name": "BeaconArch",
                        "scene": "res://assets/beacon.glb",
                        "properties": {"position": [0.25, 0.0, -1.6], "scale": [0.95, 0.95, 0.95]},
                    },
                    # Dynamic 3D Physics Body (RigidBody3D Crate)
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "FallingCrate",
                        "type": "RigidBody3D",
                        "properties": {"position": [-2.6, 4.4, 0.5]},
                    },
                    {
                        "op": "add_node",
                        "parent": "FallingCrate",
                        "name": "CrateMesh",
                        "type": "MeshInstance3D",
                        "properties": {
                            "mesh": "res://assets/crate_mesh.tres",
                            "surface_material_override/0": "res://assets/crate_mat.tres",
                        },
                    },
                    {
                        "op": "add_node",
                        "parent": "FallingCrate",
                        "name": "CrateCol",
                        "type": "CollisionShape3D",
                        "properties": {"shape": "res://assets/crate_shape.tres"},
                    },
                    # Controllable 3D Hero (CharacterBody3D)
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "Player",
                        "type": "CharacterBody3D",
                        "properties": {"position": [-1.8, 0.72, 1.5]},
                    },
                    {
                        "op": "add_node",
                        "parent": "Player",
                        "name": "HeroMesh",
                        "type": "MeshInstance3D",
                        "properties": {
                            "mesh": "res://assets/hero_mesh.tres",
                            "surface_material_override/0": "res://assets/hero_mat.tres",
                        },
                    },
                    {
                        "op": "add_node",
                        "parent": "Player",
                        "name": "HeroCol",
                        "type": "CollisionShape3D",
                        "properties": {"shape": "res://assets/hero_shape.tres"},
                    },
                    # AudioStreamPlayer wired to imported WAV
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "ChimeAudio",
                        "type": "AudioStreamPlayer",
                        "properties": {"stream": "res://assets/chime.wav"},
                    },
                    # 2D TileMapLayer terrain strip along bottom edge of 640x480 frame
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "TileLayer2D",
                        "type": "CanvasLayer",
                        "properties": {"layer": 1},
                    },
                    {
                        "op": "add_node",
                        "parent": "TileLayer2D",
                        "name": "TerrainStrip",
                        "type": "TileMapLayer",
                        "properties": {
                            "tile_set": "res://assets/terrain_tileset.tres",
                            "position": [0.0, 416.0],
                        },
                    },
                    # In-game Control UI HUD layer
                    {
                        "op": "add_node",
                        "parent": ".",
                        "name": "HUDLayer",
                        "type": "CanvasLayer",
                        "properties": {"layer": 2},
                    },
                    {
                        "op": "add_node",
                        "parent": "HUDLayer",
                        "name": "HudPanel",
                        "type": "PanelContainer",
                        "properties": {
                            "offset_left": 12.0,
                            "offset_top": 10.0,
                            "offset_right": 348.0,
                            "offset_bottom": 62.0,
                            "theme_override_styles/panel": "res://assets/hud_panel_style.tres",
                        },
                    },
                    {
                        "op": "add_node",
                        "parent": "HUDLayer/HudPanel",
                        "name": "HudVBox",
                        "type": "VBoxContainer",
                        "properties": {},
                    },
                    {
                        "op": "add_node",
                        "parent": "HUDLayer/HudPanel/HudVBox",
                        "name": "TitleLabel",
                        "type": "Label",
                        "properties": {
                            "text": "GODOT-AGENT GATE 3  |  3D + 2D + UI",
                            "theme_override_font_sizes/font_size": 14,
                            "theme_override_colors/font_color": [0.95, 0.98, 1.0, 1.0],
                        },
                    },
                    {
                        "op": "add_node",
                        "parent": "HUDLayer/HudPanel/HudVBox",
                        "name": "StatsLabel",
                        "type": "Label",
                        "properties": {
                            "text": "TICK: 000  |  SCORE: 000  |  HERO X: -1.80",
                            "theme_override_font_sizes/font_size": 12,
                            "theme_override_colors/font_color": [0.35, 0.96, 0.88, 1.0],
                        },
                    },
                ],
                "save": True,
            },
        )

        # 8. Paint visible 2D terrain floor strip via tilemap.paint_terrain
        paint_res = daemon.call(
            "tilemap.paint_terrain",
            {
                "scene_path": "res://scenes/main.tscn",
                "node_path": "TileLayer2D/TerrainStrip",
                "mode": "rect",
                "rect": [0, 0, 20, 2],
                "terrain_set": 0,
                "terrain": 0,
            },
        )["results"][0]
        tm_cells = daemon.call(
            "tilemap.get_cells",
            {"scene_path": "res://scenes/main.tscn", "node_path": "TileLayer2D/TerrainStrip"},
        )["results"][0]
        painted_count = len(tm_cells.get("cells", []))
        assert painted_count == 40, f"Expected 40 painted 2D terrain cells (20x2), got {painted_count}: {paint_res}"

        # 9. Bake VHACD multi-convex collisions on imported .glb ArchMesh!
        vhacd_res = daemon.call(
            "geom.mesh_create_vhacd_collisions",
            {
                "scene_path": "res://scenes/main.tscn",
                "node_path": "NavRegion3D/BeaconArch/ArchMesh",
                "max_convex_hulls": 8,
                "resolution": 20000,
                "max_concavity": 0.001,
            },
        )["results"][0]
        vhacd_hulls = int(vhacd_res.get("hull_count", 0))
        assert vhacd_hulls >= 2, f"Expected VHACD multi-convex hulls >= 2 on arch .glb, got: {vhacd_res}"

        # 10. Bake 3D NavigationMesh on NavRegion3D!
        nav_res = daemon.call(
            "bake.navigation_mesh_3d",
            {
                "scene_path": "res://scenes/main.tscn",
                "node_path": "NavRegion3D",
                "output_path": "res://assets/baked_nav3d.tres",
            },
        )["results"][0]
        nav_polys = int(nav_res.get("polygon_count", nav_res.get("polygons", 0)))
        assert nav_polys >= 1, f"Expected baked NavigationMesh polygons >= 1, got: {nav_res}"
        assert (assets_dir / "baked_nav3d.tres").is_file(), "Baked navmesh file not saved"

        if verbose:
            print(
                f"[Gate 3] Built scene: 2D tiles={painted_count}, VHACD hulls={vhacd_hulls}, "
                f"NavMesh3D polys={nav_polys}"
            )

        # 11. Clear diagnostics, fast-step 120 physics ticks with scheduled inputs, capture GPU buffers
        daemon.call("debug.clear", {})
        t_sim0 = time.perf_counter()
        sim_resp = daemon.call(
            "sim.step_and_capture",
            {
                "scene_path": "res://scenes/main.tscn",
                "restart": True,
                "viewport_size": [640, 480],
                "seed": 2026,
                "ticks": 120,
                "fixed_dt": 1.0 / 60.0,
                "inputs": [
                    {"tick": 10, "type": "action_press", "action": "move_right"},
                    {"tick": 95, "type": "action_release", "action": "move_right"},
                ],
                "captures": ["rgb", "depth", "node_id_mask"],
                "output_dir": str(qa_dir),
                "prefix": "frame",
                "depth_near": 0.1,
                "depth_far": 22.0,
            },
        )
        sim_ms = (time.perf_counter() - t_sim0) * 1000.0
        sim_res = sim_resp["results"][0]
        arts = {a["kind"]: Path(a["path"]) for a in sim_resp.get("artifacts", [])}
        for kind in ("rgb", "depth", "node_id_mask"):
            assert kind in arts and arts[kind].is_file(), f"Missing capture artifact {kind}: {arts}"

        # Ensure canonical filenames in qa/gate3/
        rgb_path = qa_dir / "frame_rgb.png"
        depth_path = qa_dir / "frame_depth.png"
        raw_mask_path = qa_dir / "node_id_mask.png"
        viz_mask_path = qa_dir / "node_id_mask_viz.png"
        if arts["rgb"].resolve() != rgb_path.resolve():
            shutil.copy2(arts["rgb"], rgb_path)
        if arts["depth"].resolve() != depth_path.resolve():
            shutil.copy2(arts["depth"], depth_path)
        shutil.copy2(arts["node_id_mask"], raw_mask_path)

        # Verify live simulation state & HUD update & audio trigger & zero runtime errors
        q_root = daemon.call("sim.query_node", {"node_path": ".", "properties": ["tick_count", "score", "audio_triggered"]})["results"][0]
        q_player = daemon.call("sim.query_node", {"node_path": "Player", "properties": ["position"]})["results"][0]
        q_crate = daemon.call("sim.query_node", {"node_path": "FallingCrate", "properties": ["position"]})["results"][0]
        q_stats = daemon.call("sim.query_node", {"node_path": "HUDLayer/HudPanel/HudVBox/StatsLabel", "properties": ["text"]})["results"][0]
        diag_res = daemon.call("debug.get_diagnostics", {"include_warnings": False})["results"][0]

        root_props = q_root.get("properties", q_root)
        p_pos = q_player.get("properties", q_player)["position"]
        c_pos = q_crate.get("properties", q_crate)["position"]
        stats_text = q_stats.get("properties", q_stats)["text"]
        player_x = float(p_pos[0] if isinstance(p_pos, list) else p_pos["x"])
        crate_y = float(c_pos[1] if isinstance(c_pos, list) else c_pos["y"])

        assert int(root_props["tick_count"]) == 120, f"Expected 120 physics ticks, got {root_props}"
        assert int(root_props["score"]) >= 160, f"Expected score >= 160, got {root_props}"
        assert bool(root_props["audio_triggered"]) is True, f"AudioStreamPlayer did not trigger: {root_props}"
        assert player_x > 1.5, f"Player did not move right under scheduled inputs: x={player_x}"
        assert crate_y < 1.5, f"FallingCrate did not fall onto platform: y={crate_y}"
        assert "TICK: 120" in stats_text, f"HUD StatsLabel did not update live: {stats_text!r}"

        diags = diag_res.get("diagnostics", [])
        runtime_errs = [d for d in diags if d.get("code") in ("RUNTIME_SCRIPT_ERROR", "SHADER_COMPILE_ERROR")]
        assert len(runtime_errs) == 0, f"Unexpected runtime diagnostics: {runtime_errs}"

        # Stop sim cleanly before export
        daemon.call("sim.stop", {})

        # 12. Verify pixel integrity of rgb, depth, and bit-exact 3D+2D+UI node_id_mask!
        rw, rh, rgb_px = read_png_rgb(rgb_path)
        assert (rw, rh) == (640, 480)
        unique_rgb = len(set(rgb_px))
        assert unique_rgb > 500, f"RGB image looks too flat: unique_rgb={unique_rgb}"

        dw, dh, depth_px = read_png_rgb(depth_path)
        assert (dw, dh) == (640, 480)
        unique_depth = len(set(depth_px))
        assert unique_depth > 40, f"Depth image looks too flat: unique_depth={unique_depth}"

        mw, mh, mask_px = read_png_rgb(raw_mask_path)
        assert (mw, mh) == (640, 480)
        actual_counts: Dict[Tuple[int, int, int], int] = {}
        for px_rgb in mask_px:
            if px_rgb != (0, 0, 0):
                actual_counts[px_rgb] = actual_counts.get(px_rgb, 0) + 1

        legend = sim_res.get("node_id_mask", {}).get("legend") or sim_res.get("legend") or {}
        assert len(legend) >= 6, f"Expected >=6 nodes in node_id_mask legend, got: {legend}"

        legend_rgb_set = set()
        visible_paths: Dict[str, int] = {}
        for id_str, entry in legend.items():
            rgb_tuple = tuple(entry["rgb"])
            legend_rgb_set.add(rgb_tuple)
            expected_count = int(entry["pixel_count"])
            actual_count = actual_counts.get(rgb_tuple, 0)
            assert actual_count == expected_count, (
                f"BIT-EXACT MISMATCH for {entry.get('path')} (id={id_str}, rgb={rgb_tuple}): "
                f"legend={expected_count} vs png={actual_count}"
            )
            if expected_count > 0:
                visible_paths[str(entry.get("path", ""))] = expected_count

        # Verify ZERO stray/blended/AA pixels outside legend
        stray_pixels = sum(cnt for rgb_k, cnt in actual_counts.items() if rgb_k not in legend_rgb_set)
        assert stray_pixels == 0, f"Found {stray_pixels} blended/unmapped pixels in node_id_mask!"

        # Verify all 3 domains are visibly segmented in node_id_mask:
        # 3D (FloorMesh, imported GLB ArchMesh, HeroMesh, CrateMesh), 2D (TerrainStrip), UI (HudPanel/Labels)
        has_glb = any("ArchMesh" in p or "BeaconArch" in p for p in visible_paths)
        has_floor = any("FloorMesh" in p for p in visible_paths)
        has_hero = any("HeroMesh" in p for p in visible_paths)
        has_crate = any("CrateMesh" in p for p in visible_paths)
        has_tilemap = any("TerrainStrip" in p for p in visible_paths)
        has_ui = any("HudPanel" in p or "TitleLabel" in p or "StatsLabel" in p for p in visible_paths)
        assert all([has_glb, has_floor, has_hero, has_crate, has_tilemap, has_ui]), (
            f"Missing expected layer in node_id_mask visible_paths: {visible_paths}"
        )

        # Render false-color visualization for visual inspection
        render_node_id_mask_viz(raw_mask_path, legend, viz_mask_path)

        if verbose:
            print(
                f"[Gate 3] Captured 640x480 GPU buffers in {sim_ms:.1f} ms | "
                f"unique_rgb={unique_rgb}, unique_depth={unique_depth}, "
                f"mask_nodes={len(visible_paths)}, stray_px={stray_pixels}"
            )
            for p, c in sorted(visible_paths.items()):
                print(f"         mask node {p}: {c} px")

        # 13. Export standalone Windows .exe strictly via daemon calls
        export_exe = build_dir / "gate3_game.exe"
        exp_resp = daemon.request(
            [
                {
                    "cmd": "project.export_preset_upsert",
                    "args": {
                        "name": "Windows Desktop",
                        "platform": "Windows Desktop",
                        "export_path": str(export_exe),
                        "runnable": True,
                        "embed_pck": True,
                    },
                },
                {
                    "cmd": "project.export",
                    "args": {
                        "preset": "Windows Desktop",
                        "output_path": str(export_exe),
                        "debug": True,
                    },
                },
            ],
            atomic=True,
        )
        assert export_exe.is_file() and export_exe.stat().st_size > 1_000_000, (
            f"Exported binary missing or too small: {export_exe}"
        )
        export_size = export_exe.stat().st_size

        # 14. Smoke-test exported standalone .exe with --headless --quit-after 5
        t_run0 = time.perf_counter()
        smoke = subprocess.run(
            [str(export_exe), "--headless", "--quit-after", "5"],
            capture_output=True,
            text=True,
            timeout=30,
        )
        smoke_ms = (time.perf_counter() - t_run0) * 1000.0
        assert smoke.returncode == 0, (
            f"Exported exe smoke test failed (rc={smoke.returncode})!\n"
            f"stdout:\n{smoke.stdout}\nstderr:\n{smoke.stderr}"
        )

        # 15. Clean daemon shutdown & leak check
        daemon_rc, daemon_stderr = daemon.shutdown()
        assert daemon_rc == 0, f"Daemon exited with rc={daemon_rc}:\n{daemon_stderr}"
        has_leaks = ("ObjectDB instances leaked" in daemon_stderr) or ("leaked at exit" in daemon_stderr)
        assert not has_leaks, f"ObjectDB leaks detected on daemon exit:\n{daemon_stderr}"

        total_ms = (time.perf_counter() - t_total_start) * 1000.0
        report = {
            "ok": True,
            "binary": str(binary),
            "project_dir": str(proj_dir),
            "imported_uids": imported_uids,
            "tilemap_painted_cells": painted_count,
            "vhacd_hull_count": vhacd_hulls,
            "navmesh_polygon_count": nav_polys,
            "sim_ticks": int(root_props["tick_count"]),
            "sim_score": int(root_props["score"]),
            "sim_player_x": round(player_x, 3),
            "sim_crate_y": round(crate_y, 3),
            "hud_stats_text": stats_text,
            "audio_triggered": bool(root_props["audio_triggered"]),
            "sim_capture_ms": round(sim_ms, 1),
            "unique_rgb_colors": unique_rgb,
            "unique_depth_levels": unique_depth,
            "node_id_mask_visible_nodes": visible_paths,
            "node_id_mask_stray_pixels": stray_pixels,
            "outputs": {
                "rgb": str(rgb_path),
                "depth": str(depth_path),
                "node_id_mask": str(raw_mask_path),
                "node_id_mask_viz": str(viz_mask_path),
                "export_exe": str(export_exe),
            },
            "export_exe_bytes": export_size,
            "export_smoke_rc": smoke.returncode,
            "export_smoke_ms": round(smoke_ms, 1),
            "daemon_rc": daemon_rc,
            "objectdb_leaks": 0,
            "total_ms": round(total_ms, 1),
        }
        (qa_dir / "gate3_report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")

        if verbose:
            print(
                f"[Gate 3] Exported {export_exe} ({export_size:,} B) | "
                f"Smoke test rc={smoke.returncode} ({smoke_ms:.1f} ms) | "
                f"Daemon rc={daemon_rc}, leaks=0 | Total {total_ms:.1f} ms"
            )
            print("GATE 3 RESULT: PASS")
        return report
    finally:
        if daemon.proc is not None and daemon.proc.poll() is None:
            daemon.shutdown()


def main() -> int:
    parser = argparse.ArgumentParser(description="Run Acceptance Gate 3 (Visual & Export E2E).")
    parser.add_argument("--bin", type=Path, default=DEFAULT_BIN, help="Path to godot-agent.exe")
    parser.add_argument("--qa-dir", type=Path, default=DEFAULT_QA_DIR, help="Output directory (default qa/gate3)")
    args = parser.parse_args()
    run_gate3(binary=args.bin, qa_dir=args.qa_dir, verbose=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())

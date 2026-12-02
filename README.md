# Obscura Engine

**Agent-native, zero-GUI game engine and headless GPU authoring daemon built on Godot 4.8.**

Named after the *camera obscura* — a windowless dark chamber that projects full-color lit scenes inside — **Obscura** strips away the human Editor GUI while preserving 100% of Godot's 2D, 3D, UI, physics, navigation, audio, and rendering runtime. Every authoring action — from project creation, asset importing, VHACD/NavMesh/LightmapGI baking, and tile/terrain painting to deterministic simulation, multi-buffer GPU inspection, runtime script debugging, and standalone executable export — executes through a single transactional JSON daemon protocol.

---

## What Obscura Is

- **Zero Human Editor GUI:** `1,766` human-editor UI files removed; `target=authoring` defines `AUTHORING_ENABLED` without `TOOLS_ENABLED`, skipping `editor/SCsub` completely (`0` `EditorNode`, dock, inspector, gizmo, or theme symbols linked into any archive or binary).
- **100% Runtime `ClassDB` Parity:** All `1,000` upstream Godot `4.8.0-rc` runtime classes — including full `scene/gui/` `Control` nodes, `Node2D`, `Node3D`, `PhysicsServer2D/3D`, `NavigationServer2D/3D`, `RenderingServer`, and `AudioServer` — remain untouched, ensuring exported games run identically on standard upstream export templates.
- **14 Native C++ Headless Authoring Services (`118` Commands):** `117` schema-documented commands plus built-in `system.shutdown` across `17` namespaces (`system`, `project`, `scene`, `resource`, `script`, `asset`, `fs`, `geom`, `rig`, `bake`, `tileset`, `tilemap`, `gridmap`, `navpoly`, `anim`, `sim`, `debug`).
- **Full Backward Compatibility:** `bin/obscura.exe` / `tools/obscura-cli.py` / `tools/obscura-mcp.py` and the original `bin/godot-agent.exe` / `tools/godot-agent-cli.py` / `tools/godot-agent-mcp.py` entrypoints share the exact same binary, `.tscn`/`.tres`/`project.godot` format, and wire protocol.

---

## Core Capabilities

### 1. Single-Source Transactional Daemon, CLI & MCP Server
- **Canonical Wire Protocol:** One C++ schema (`authoring/protocol/protocol_schema.{h,cpp}`) drives the in-process daemon (`--daemon-stdio`, `--daemon-socket`, `--exec`, `--exec-file`), the thin Python CLI (`tools/obscura-cli.py`), and the zero-dependency MCP stdio server (`tools/obscura-mcp.py`, dynamically generating `118` MCP tools including `godot_batch`).
- **NDJSON & JSON-RPC 2.0:** Supports newline-delimited JSON and `Content-Length`-framed JSON-RPC 2.0 seamlessly over `stdio`, `AF_UNIX`, or local TCP warm sockets (`.godot/agent_daemon.json` auto-discovery).
- **OS-Level `stdout` Handle Isolation:** Duplicates the original OS `stdout` handle at earliest entry exclusively for framed protocol responses and routes all engine `print_line`, `ERR_PRINT`, Vulkan/D3D12 validation logs, and thirdparty `printf()` calls to `stderr` (`0` stray bytes on `stdout`).
- **Byte-Exact Atomic Rollback (`atomic: true`):** Multi-op batches snapshot affected project files before execution; if any operation fails, disk mutations roll back byte-for-byte and return structured `diagnostics` containing `{op_index, code, target, message, expected_schema}`.

### 2. Windowless Offscreen GPU Rendering (Vulkan & D3D12)
- `DisplayServerHeadless` initializes a surfaceless `RenderingContextDriverVulkan` or `RenderingContextDriverD3D12` with a live `RenderingDevice` and `RendererCompositorRD` — zero OS windows, zero swapchains, and full GPU compute/graphics support.
- `sim.step_and_capture` renders 3D, 2D, and UI `Control` layers into offscreen buffers in a single call:
  - `rgb` — full lit sRGB color PNG
  - `depth` — linearized 3D eye-space depth PNG
  - `normal` — world-space surface normals PNG
  - `node_id_mask` — bit-exact 24-bit per-node segmentation mask across 3D, 2D, and UI nodes (`0` blended/AA pixels) paired with a JSON legend containing exact bounding boxes (`bbox: [x, y, w, h]`).
- Full GPU baking without a window: `bake.lightmap_gi` (`lightmapper_rd`), `bake.voxel_gi`, `bake.particles_sdf_3d`, plus CPU/mesh pipelines (`geom.*`, `rig.*`, `bake.navigation_mesh_3d`, `bake.navigation_polygon_2d`, `bake.occluder_3d`, `tileset.*`, `tilemap.*`, `gridmap.*`, `navpoly.*`, `anim.*`).

### 3. Deterministic Simulation & Structured `ScriptDebugger` Telemetry
- **Unlocked Deterministic Stepping (`sim.*`):** Steps physics and scene trees at fixed `delta` without wall-clock throttling, injects scheduled input events (`action`, `key`, `mouse`), and inspects live node trees, physics bodies, and expressions (`sim.query_tree`, `sim.query_node`, `sim.query_physics`, `sim.eval`).
- **Compile & Runtime Diagnostics (`script.validate`, `debug.*`):** Validates GDScript (`GDScriptParser`/`Analyzer`/`Compiler`) and `.gdshader` (`ShaderLanguage`) before simulation, and captures structured JSON `RUNTIME_SCRIPT_ERROR` telemetry including `script`, `line`, `function`, `stack_trace`, frame `locals`, `Performance` monitors, and `ObjectDB` snapshots.

### 4. Build-Time Agent Docs & Progressive Disclosure
- `--generate-agent-docs docs/api` synthesizes `docs/api/` directly from the compiled binary's live `ClassDB` and `system.schema` (`17` command domain docs, `11` sharded runtime class docs covering `985` `API_CORE` classes, `templates.md`, `errors.md`, and machine-readable `index.json`).
- Concise agent routing entrypoints ([AGENTS.md](AGENTS.md) at `60` lines and [docs/INDEX.md](docs/INDEX.md) at `68` lines) enforce progressive disclosure so autonomous agents load only the 1–2 files relevant to their current step.

---

## Quick Start

### 1. Verify the Binary & Protocol
```powershell
# Print engine version (console subsystem, headless dummy driver)
bin/obscura.exe --headless --rendering-driver dummy --version

# Ping via Python CLI wrapper (uses bin/obscura.exe, falls back to bin/godot-agent.exe)
python tools/obscura-cli.py --driver dummy system.ping
```

### 2. Run a Warm Daemon (Stdio or Socket)
```powershell
# Persistent stdio daemon with headless Vulkan GPU rendering
bin/obscura.exe --headless --rendering-driver vulkan --path ./my_game --daemon-stdio

# Start a persistent background socket daemon (writes ./my_game/.godot/agent_daemon.json)
python tools/obscura-cli.py --project ./my_game --driver vulkan --start-daemon --socket 127.0.0.1:0

# Send authoring commands (automatically routes to the warm daemon)
python tools/obscura-cli.py --project ./my_game project.init name="My Game"
python tools/obscura-cli.py --project ./my_game scene.create '{"path":"res://main.tscn","root_class":"Node3D"}'

# Stop the warm daemon cleanly
python tools/obscura-cli.py --project ./my_game --stop-daemon
```

### 3. Connect an MCP Client (`118` Tools)
```powershell
# Launch the zero-dependency MCP stdio server for your project
python tools/obscura-mcp.py --project ./my_game --driver vulkan
```
*(Legacy aliases `bin/godot-agent.exe`, `tools/godot-agent-cli.py`, and `tools/godot-agent-mcp.py` remain fully supported.)*

### 4. Regenerate Live Agent API Documentation
```powershell
bin/obscura.exe --headless --rendering-driver dummy --generate-agent-docs docs/api
```

---

## Building from Source

Obscura introduces a fourth SCons target, `target=authoring`, alongside upstream `template_debug` and `template_release`.

### Windows (`llvm-mingw`, verified toolchain)
```powershell
# 1. Obscura Authoring Daemon (console subsystem, Vulkan + D3D12 + OpenGL3)
scons platform=windows target=authoring arch=x86_64 `
  use_mingw=yes use_llvm=yes `
  mingw_prefix="<path-to-llvm-mingw>" `
  windows_subsystem=console d3d12=yes vulkan=yes opengl3=yes `
  accesskit=no angle=no scu_build=yes num_jobs=23

# Copy built authoring binary to bin/obscura.exe (and bin/godot-agent.exe)
Copy-Item bin\godot.windows.authoring.x86_64.llvm.exe bin\obscura.exe -Force
Copy-Item bin\godot.windows.authoring.x86_64.llvm.exe bin\godot-agent.exe -Force

# 2. Standalone Export Templates (unmodified runtime, GUI subsystem)
scons platform=windows target=template_release arch=x86_64 `
  use_mingw=yes use_llvm=yes mingw_prefix="<path-to-llvm-mingw>" `
  windows_subsystem=gui d3d12=yes vulkan=yes opengl3=yes `
  accesskit=no angle=no scu_build=yes num_jobs=23

scons platform=windows target=template_debug arch=x86_64 `
  use_mingw=yes use_llvm=yes mingw_prefix="<path-to-llvm-mingw>" `
  windows_subsystem=gui d3d12=yes vulkan=yes opengl3=yes `
  accesskit=no angle=no scu_build=yes num_jobs=23
```

### Windows (MSVC)
```powershell
scons platform=windows target=authoring arch=x86_64 windows_subsystem=console d3d12=yes vulkan=yes opengl3=yes accesskit=no angle=no scu_build=yes
scons platform=windows target=template_release arch=x86_64 windows_subsystem=gui d3d12=yes vulkan=yes opengl3=yes accesskit=no angle=no scu_build=yes
scons platform=windows target=template_debug arch=x86_64 windows_subsystem=gui d3d12=yes vulkan=yes opengl3=yes accesskit=no angle=no scu_build=yes
```

### Linux / BSD
```bash
scons platform=linuxbsd target=authoring arch=x86_64 vulkan=yes opengl3=yes scu_build=yes
scons platform=linuxbsd target=template_release arch=x86_64 vulkan=yes opengl3=yes scu_build=yes
scons platform=linuxbsd target=template_debug arch=x86_64 vulkan=yes opengl3=yes scu_build=yes
```

### macOS
```bash
scons platform=macos target=authoring vulkan=yes metal=yes opengl3=yes scu_build=yes
scons platform=macos target=template_release vulkan=yes metal=yes opengl3=yes scu_build=yes
scons platform=macos target=template_debug vulkan=yes metal=yes opengl3=yes scu_build=yes
```

---

## Verification & Acceptance Gates

All four end-to-end Acceptance Gates are automated and verified passing with `0` ObjectDB leaks:

| Gate | Scope | Verified Result | Status |
| :--- | :--- | :--- | :---: |
| **Gate 1 — Zero-GUI, `<1s` Boot & `ClassDB` Parity** | `llvm-nm` symbol audit (`67` `.a` archives + binary), warm stdio `system.ping`, runtime `ClassDB` diff | **`0`** `EditorNode`/dock/inspector symbols; **`362.7 ms`** Vulkan / **`91.6 ms`** dummy warm boot (`0` stray stdout bytes); **`100.0%`** runtime `ClassDB` parity (`1,000` upstream classes, `0` missing) | **PASS** |
| **Gate 2 — Authoring Parity Audit** | Full integration suite covering all `14` services, atomic rollback, sockets, CLI, MCP, and parity matrix | **`12 / 12`** parity tests passed (`4,617.1 ms`); **`149 / 149` (`100.0%`)** `extract_to_authoring_service` parity matrix items verified | **PASS** |
| **Gate 3 — Visual & Export E2E** | 100% daemon-built 2D+3D+UI scene (`.glb`/`.png`/`.wav` import, TileSet terrains, VHACD hulls, NavMesh3D, 120-tick Vulkan GPU capture, `.exe` export) | `40` terrain tiles, `6` VHACD hulls, `19` NavMesh polys, 4-buffer `640x480` GPU capture in `111.5 ms`, bit-exact `8/8` `node_id_mask` (`0` stray/AA pixels), exported standalone `.exe` headless smoke **`rc=0`** | **PASS** |
| **Gate 4 — True Blind Subagent Proof** | Clean-room autonomous agent given ONLY `bin/`, `templates/`, `tools/`, `AGENTS.md`, `docs/` (zero C++ source access) | Built complete 3D game with zero first-attempt command failures reading only `6` doc files, diagnosed seeded `RUNTIME_SCRIPT_ERROR` via stack trace + `locals`, verified bit-exact `9/9` `node_id_mask`, and exported standalone `.exe` (**`rc=0`**) | **PASS** |

### Running the Verification Suites
```powershell
# Run the 12-test Authoring Parity Suite (includes 149/149 parity_matrix.json audit)
python tests/agent_parity/run_parity_suite.py --bin bin/obscura.exe

# Run unified Acceptance Gates 1, 2, and 3
python tests/gates/run_all_gates.py --bin bin/obscura.exe
```

---

## Documentation Map

- **[AGENTS.md](AGENTS.md)** — Compact autonomous agent operating contract (`60` lines).
- **[docs/INDEX.md](docs/INDEX.md)** — Progressive-disclosure router to protocol, workflow, command, and `ClassDB` reference docs (`68` lines).
- **[docs/api/index.json](docs/api/index.json)** — Machine-readable index of all `118` commands, `985` `API_CORE` runtime classes, and diagnostic error codes.

---

## License & Upstream Attribution

Obscura Engine is distributed under the permissive **MIT License** — see [LICENSE.txt](LICENSE.txt) and [COPYRIGHT.txt](COPYRIGHT.txt) for full details.

Obscura is built upon upstream **Godot Engine `4.8.0-rc`** (pinned at upstream commit [`40be60ed71f431c4907e4e3f82607fd2d62f4387`](https://github.com/godotengine/godot/commit/40be60ed71f431c4907e4e3f82607fd2d62f4387)). Deep gratitude to **Juan Linietsky**, **Ariel Manzur**, and all **Godot Engine contributors** for creating and maintaining Godot Engine.

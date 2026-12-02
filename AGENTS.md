# Obscura (`obscura` / `godot-agent`) — Autonomous Agent Operating Contract

Zero-GUI, headless-first authoring engine built on Godot 4.8. All project mutations, asset imports, geometry/lighting bakes, deterministic physics simulations, offscreen GPU captures, script diagnostics, and standalone exports execute through one typed JSON daemon protocol (`117` schema commands + `system.shutdown`).

## 1. Quick Start & Invocation

| Mode | Command | Use When |
| :--- | :--- | :--- |
| **Warm stdio daemon (GPU)** | `bin/obscura.exe --headless --rendering-driver vulkan --path <proj> --daemon-stdio` | Multi-step authoring + `sim.step_and_capture` / `bake.lightmap_gi` / `bake.voxel_gi` |
| **Warm stdio daemon (fast)** | `bin/obscura.exe --headless --rendering-driver dummy --path <proj> --daemon-stdio` | Fast (~92 ms boot) scene/script/asset/export work without GPU renders |
| **Warm socket daemon** | `bin/obscura.exe --headless --rendering-driver vulkan --path <proj> --daemon-socket 127.0.0.1:0` | Persistent daemon shared across CLI/MCP calls (writes `<proj>/.godot/agent_daemon.json`) |
| **One-shot `--exec`** | `bin/obscura.exe --headless --rendering-driver dummy --path <proj> --exec-file req.json` | Single stateless batch execution (`--exec '<json>'` for inline JSON) |
| **Python CLI wrapper** | `python tools/obscura-cli.py --project <proj> [--driver vulkan\|dummy] <cmd> [json\|k=v]` | Shell invocation (`tools/godot-agent-cli.py` alias); auto-discovers `.godot/agent_daemon.json` |
| **MCP stdio server** | `python tools/obscura-mcp.py --project <proj> [--driver vulkan\|dummy]` | Exposes `118` auto-generated MCP tools (`godot_<domain>_<action>` + `godot_batch`; `tools/godot-agent-mcp.py` alias) |
| **Regenerate API docs** | `bin/obscura.exe --headless --rendering-driver dummy --generate-agent-docs docs/api` | Rebuilds `docs/api/**` from live `ClassDB` + `system.schema` (`bin/godot-agent.exe` alias supported) |

## 2. Canonical Protocol Envelope

Wire framing: **NDJSON** (1 JSON object/line) or **Content-Length** framed JSON-RPC 2.0 over isolated `stdout` (all engine logs route to `stderr`).

```json
// DaemonRequest (native)
{"id":"req-1","atomic":true,"ops":[{"cmd":"scene.create","args":{"path":"res://scenes/main.tscn","root_class":"Node3D"}}]}
```

```json
// DaemonResponse
{"id":"req-1","ok":true,"results":[{"path":"res://scenes/main.tscn"}],"diagnostics":[],"artifacts":[{"kind":"rgb","path":"..."}]}
```

JSON-RPC 2.0 shorthand (`{"jsonrpc":"2.0","id":1,"method":"<cmd>","params":{...}}` or `method:"daemon.execute"`) is accepted identically.

## 3. Critical Rules

1. **Batch atomically (`atomic: true`, default):** Group related ops into one request. On any op failure, disk mutations roll back byte-for-byte and `diagnostics[0]` reports `{op_index, code, target, message, expected_schema}`.
2. **Use `res://` and `uid://` URIs:** Pass `res://...` paths for project files. Run `asset.import` / `asset.scan` with `deterministic_uid: true` for raw `.png`/`.wav`/`.glb`/`.ttf`/`.csv` before referencing them.
3. **GPU driver for capture & GI:** `sim.step_and_capture`, `bake.lightmap_gi`, and `bake.voxel_gi` require `--rendering-driver vulkan` (or `d3d12`). Under `dummy`, they return `GPU_REQUIRED`.
4. **Never guess property names or types:** `scene.patch` / `resource.create` strictly validate against `ClassDB`. Vectors are JSON arrays (`[x,y,z]`), Colors are `[r,g,b,a]` or `"#rrggbb"`, Resources are `"res://..."` / `"uid://..."` / `{"class":"BoxMesh","properties":{"size":[2,2,2]}}`. On `INVALID_PROPERTY_TYPE` or `UNKNOWN_PROPERTY`, read `diagnostic.expected_schema` or `system.class_info`.
5. **Validate code & inspect runtime errors:** Always run `script.validate` after writing `.gd`/`.gdshader`, and call `debug.get_diagnostics` after `sim.step` / `sim.step_and_capture` to catch `RUNTIME_SCRIPT_ERROR` (`script`, `line`, `function`, `stack_trace`, `locals`).
6. **Progressive disclosure:** Do **not** load all docs at once. Open **only** the 1–2 files matching your current task below (or read `docs/INDEX.md`).

## 4. Task Intent -> Doc File & Namespace Router

| Task Intent | Read First | API Schema (`docs/api/`) | Daemon Namespace |
| :--- | :--- | :--- | :--- |
| Protocol framing, batching, Variant JSON, artifacts | `docs/protocol/envelope.md` | `docs/api/commands/system.md` | `system.*` |
| CLI wrapper, warm socket daemon, MCP tools | `docs/protocol/cli_and_mcp.md` | `docs/api/index.json` | `system.*` |
| Init project, settings, input map, autoloads | `docs/workflows/project_and_scenes.md` | `docs/api/commands/project.md` | `project.*` |
| Create/inspect/patch `.tscn`, `.tres`, `.gd`/`.gdshader` | `docs/workflows/project_and_scenes.md` | `docs/api/commands/{scene,resource,script}.md` | `scene.*`, `resource.*`, `script.*` |
| Import `.glb`/`.png`/`.wav`/`.ttf`/`.csv`, UIDs, ref-safe FS | `docs/workflows/assets_and_import.md` | `docs/api/commands/{asset,fs}.md` | `asset.*`, `fs.*` |
| Sprite2D silhouettes, Mesh collisions/VHACD/UV2/LOD, CSG | `docs/workflows/geometry_tiles_and_baking.md` | `docs/api/commands/geom.md` | `geom.*` |
| TileSet slicing/terrains, TileMapLayer, GridMap, NavPoly | `docs/workflows/geometry_tiles_and_baking.md` | `docs/api/commands/{tileset,tilemap,gridmap,navpoly}.md` | `tileset.*`, `tilemap.*`, `gridmap.*`, `navpoly.*` |
| NavMesh 3D/2D, Occluder, VoxelGI, LightmapGI, SDF, MeshLib | `docs/workflows/geometry_tiles_and_baking.md` | `docs/api/commands/bake.md` | `bake.*` |
| Skeleton3D ragdoll/retargeting, Animation tracks/keyframes | `docs/workflows/geometry_tiles_and_baking.md` | `docs/api/commands/{rig,anim}.md` | `rig.*`, `anim.*` |
| Deterministic sim, input injection, GPU multi-buffer capture | `docs/workflows/sim_capture_and_debug.md` | `docs/api/commands/sim.md` | `sim.*` |
| Runtime script errors, locals/stack traces, metrics, ObjectDB | `docs/workflows/sim_capture_and_debug.md` | `docs/api/commands/debug.md` | `debug.*` |
| Export presets, Windows `.exe`/`.pck`/`.zip`, headless smoke test | `docs/workflows/export_and_packaging.md` | `docs/api/commands/project.md` | `project.export*` |
| Godot runtime node/resource properties, enums, signals | `docs/INDEX.md` | `docs/api/classes/<category>.md` | `system.class_info` |
| Canonical `.tscn`/`.tres`/`.gd`/`.gdshader` starters | `docs/api/templates.md` | `docs/api/templates.md` | `scene.*`, `script.*` |
| Recover from any error diagnostic code | `docs/api/errors.md` | `docs/api/errors.md` | — |

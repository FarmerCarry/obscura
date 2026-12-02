# Workflow: Deterministic Simulation, GPU Capture & Debugging (`docs/workflows/sim_capture_and_debug.md`)

API references: `docs/api/commands/sim.md`, `docs/api/commands/debug.md`.

**Driver requirement:** Launch daemon with `--headless --rendering-driver vulkan` (or `d3d12`) for `sim.step_and_capture`. (`sim.start`/`sim.step`/`sim.query_*`/`debug.*` also work under `dummy`.)

## 1. Deterministic Simulation & Offscreen GPU Multi-Buffer Capture

`sim.step_and_capture` starts (or restarts) a scene inside an offscreen `SubViewport`, runs unlocked deterministic physics ticks with scheduled input events, and renders up to 4 buffers:

```json
{
  "cmd": "sim.step_and_capture",
  "args": {
    "scene_path": "res://scenes/sim_arena.tscn",
    "restart": true,
    "viewport_size": [512, 384],
    "seed": 1337,
    "ticks": 120,
    "fixed_dt": 0.0166667,
    "inputs": [
      {"tick": 10, "type": "action_press", "action": "move_right"},
      {"tick": 90, "type": "action_release", "action": "move_right"}
    ],
    "captures": ["rgb", "depth", "normal", "node_id_mask"],
    "output_dir": "./captures",
    "prefix": "run01",
    "depth_near": 0.1,
    "depth_far": 30.0
  }
}
```
Optional camera overrides: `camera_path` (select a specific `Camera3D`) or `camera_transform` (12-float `Transform3D` array).

### Output Artifacts & Bit-Exact `node_id_mask` Legend

- `artifacts[]` in `DaemonResponse` lists emitted files (`kind: "rgb" | "depth" | "node_id_mask"`); `normal` writes `<output_dir>/<prefix>_normal.png`.
- `rgb`: Full Forward+ lit render (3D + 2D `CanvasLayer` HUD).
- `depth`: Linearized eye-space depth mapped from `[depth_near, depth_far]` -> `[0..255]`.
- `normal`: View-space surface normals mapped from `[-1..1]` -> `[0..255]`.
- `node_id_mask`: AA-disabled, tonemap-bypassed, **bit-exact** segmentation mask covering both 3D `GeometryInstance3D` and 2D `CanvasItem` nodes using sequential 24-bit integer RGB IDs (`[0, 0, 1]`, `[0, 0, 2]`, ... — raw PNG appears near-black visually unless false-colored). Every non-black pixel matches an entry in `results[i].captures.node_id_mask.legend` (also mirrored at `results[i].legend`), with `unmatched_pixels: 0` and `bbox` formatted as `[x, y, width, height]`:
  ```json
  {
    "1": {"path": "Floor/FloorMesh", "class": "MeshInstance3D", "domain": "3d", "rgb": [0, 0, 1], "hex": "#000001", "pixel_count": 72410, "bbox": [0, 180, 512, 204]},
    "2": {"path": "Player/HeroMesh", "class": "MeshInstance3D", "domain": "3d", "rgb": [0, 0, 2], "hex": "#000002", "pixel_count": 6420, "bbox": [210, 120, 80, 80]}
  }
  ```
  Use `pixel_count` and `bbox` (`[x, y, width, height]`) in `legend` to verify visibility, framing, and occlusion programmatically without guessing from raw RGB pixels.

## 2. Live Simulation State Inspection & Teardown

While a simulation is running (`sim.start` or after `sim.step_and_capture`), query nodes, physics, or evaluate GDScript expressions, then call `sim.stop`:

```json
{"cmd": "sim.query_tree", "args": {"max_depth": 4}}
```
```json
{"cmd": "sim.query_node", "args": {"node_path": "Player", "properties": ["position", "velocity"]}}
```
```json
{"cmd": "sim.query_physics", "args": {"space": "3d", "query_type": "ray", "from": [0.0, 5.0, 0.0], "to": [0.0, -5.0, 0.0]}}
```
```json
{"cmd": "sim.eval", "args": {"node_path": "Player", "expression": "position.x"}}
```
```json
{"cmd": "sim.stop", "args": {}}
```

## 3. Runtime GDScript Error Diagnosis & Fix Loop (`debug.*`)

Always clear diagnostics before a test run and inspect them immediately after stepping:

```json
{
  "id": "debug-run",
  "atomic": false,
  "ops": [
    {"cmd": "debug.clear", "args": {}},
    {"cmd": "sim.start", "args": {"scene_path": "res://scenes/main.tscn", "viewport_size": [256, 256]}},
    {"cmd": "sim.step", "args": {"ticks": 10}},
    {"cmd": "debug.get_diagnostics", "args": {"include_warnings": true}}
  ]
}
```
When a GDScript runtime error fires, `debug.get_diagnostics` returns a structured entry:
```json
{
  "code": "RUNTIME_SCRIPT_ERROR",
  "script": "res://scripts/crash_seed.gd",
  "line": 9,
  "function": "trigger_bug",
  "message": "Invalid call. Nonexistent function 'explode' in base 'Nil'.",
  "stack_trace": [
    {
      "file": "res://scripts/crash_seed.gd",
      "line": 9,
      "function": "trigger_bug",
      "locals": {"depth": 3, "hp": 42, "tag": "hero", "target": null},
      "members": {"triggered": true}
    }
  ]
}
```
Fix loop:
1. Read `script`, `line`, `function`, `message`, and `stack_trace[0].locals` / `stack_trace[0].members`.
2. Patch the script via `script.patch` (using `edits: [{"old_text": "...", "new_text": "..."}]` and `validate: true`).
3. Call `sim.stop`, `debug.clear`, then re-run `sim.start` + `sim.step` + `debug.get_diagnostics` until `diagnostics` has `0` `RUNTIME_SCRIPT_ERROR` entries.

## 4. Performance Metrics, ObjectDB & Remote Debugger Server

- **Live `Performance` monitors** (`memory/static`, `time/fps`, `object/node_count`, `render/total_draw_calls_in_frame`, etc.):
  `{"cmd": "debug.get_metrics", "args": {}}`
- **Leak check / `ObjectDB` snapshot:**
  `{"cmd": "debug.objectdb_snapshot", "args": {"include_objects": false}}`
- **Remote child process debugging:** `debug.start_server` (`{"port": 6007}`) -> `debug.run_project` (`{"project_path": ".", "headless": true}`) -> `debug.poll` (`{"timeout_ms": 500}`) -> `debug.get_stack_trace` (`{"include_locals": true}`) -> `debug.stop_server` (`{"kill_child": true}`).

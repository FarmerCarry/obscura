# Diagnostic Error Codes & Recovery Reference (`godot-agent`)

Every failed operation emits a structured `diagnostics[]` entry: `{op_index, code, target, message, expected_schema?}`.
When `atomic: true` (default), any op failure rolls back all file mutations and closes dirty cached scenes.

## Protocol, Schema & ClassDB Errors

| Code | Cause | Deterministic Recovery |
| :--- | :--- | :--- |
| `PARSE_ERROR` | Malformed JSON input frame | Validate JSON syntax and UTF-8 encoding; ensure one JSON object per NDJSON line or accurate byte `Content-Length`. |
| `INVALID_REQUEST` | Envelope missing `ops` array, non-boolean `atomic`, or invalid JSON-RPC 2.0 `method`/`params` | Send `{id, atomic?, ops:[{cmd, args}]}` or valid JSON-RPC 2.0 `{jsonrpc:"2.0", id, method, params}`. |
| `UNKNOWN_COMMAND` | No registered service handles `cmd` | Query `system.schema` or check `docs/api/index.json` for exact `<domain>.<action>` name. |
| `INVALID_ARGS` | Missing required argument, unknown arg when disallowed, or JSON type/enum mismatch | Read `diagnostic.expected_schema` and `docs/api/commands/<domain>.md`; supply exact arg names and types. |
| `UNKNOWN_CLASS` | Class does not exist in `ClassDB` or is not instantiable | Call `system.list_classes` or inspect `docs/api/classes/*.md` for valid instantiable class names. |
| `UNKNOWN_PROPERTY` | Property name does not exist on target class or attached script | Inspect `diagnostic.expected_schema.valid_properties` or call `system.class_info`. |
| `INVALID_PROPERTY_TYPE` | Property value cannot be converted to Godot `Variant::Type` or enum hint | Match `diagnostic.expected_schema` (`Vector3` -> `[x,y,z]`, `Color` -> `[r,g,b,a]` or `#rrggbb`, `Object` -> `res://...` or `{class,properties}`). |
| `MISSING_UID` | `uid://...` cannot be resolved in `ResourceUID` cache | Run `asset.scan` / `asset.import` with `deterministic_uid: true` or pass the `res://` path directly. |
| `INVALID_UID` | Malformed `uid://` string | Use `asset.uid_resolve` with `res://` path and `ensure_uid: true`. |
| `TRANSACTION_ROLLED_BACK` | Atomic batch aborted on an earlier op | Fix the failing op at `op_index` and re-run the batch; disk state is unchanged. |

## Scene, Resource, FileSystem & Asset Errors

| Code | Cause | Deterministic Recovery |
| :--- | :--- | :--- |
| `NODE_NOT_FOUND` | Node path does not exist inside scene or active sim tree | Call `scene.inspect` or `sim.query_tree` to verify exact relative node path (`"."` for root). |
| `SCENE_NOT_FOUND` | Target `.tscn` file missing or unreadable | Create scene first with `scene.create` or check `res://` path casing. |
| `SCENE_LOAD_FAILED` / `SCENE_INSTANTIATE_FAILED` | `.tscn` failed to parse or instantiate | Check broken external `res://` / `uid://` deps via `fs.deps` and `fs.fix_deps`. |
| `RESOURCE_NOT_FOUND` | Target `.tres`/`.res` missing or failed to load | Create via `resource.create` or import raw asset via `asset.import`. |
| `FILE_NOT_FOUND` | Source path does not exist on disk | Verify path relative to project root (`res://...`) and run `asset.scan`. |
| `ALREADY_EXISTS` | Target path already exists and `overwrite: false` | Pass `overwrite: true` or choose a new destination path. |
| `DEPENDENCY_CONFLICT` / `DEPENDENCY_BLOCKED` | `fs.remove` blocked because other scenes/resources reference the file | Inspect referrers with `fs.owners`, update or remove references first, or pass `force: true`. |
| `IMPORT_FAILED` | Importer failed or unrecognized raw file format | Verify file bytes/extension, check `asset.get_import_options`, and retry `asset.import`. |
| `IO_ERROR` / `SAVE_FAILED` / `LOAD_FAILED` | Filesystem read/write/save failure | Verify parent directory permissions, free disk space, and valid `res://` path. |
| `INVALID_NODE_TYPE` / `INVALID_RESOURCE_TYPE` | Node/resource class does not match command expectation (e.g. non-`MeshInstance3D` for mesh op) | Verify node class via `scene.inspect` and pass the exact child node path. |

## Script, Shader, Simulation, Baking, Export & Debugger Errors

| Code | Cause | Deterministic Recovery |
| :--- | :--- | :--- |
| `GDSCRIPT_COMPILE_ERROR` | GDScript parser, analyzer, or compiler error in `script.validate` / `script.create` | Read `target` (`path:line`) and `message`; fix syntax/type error and re-run `script.patch` with `validate: true`. |
| `SHADER_COMPILE_ERROR` | `ShaderLanguage` error in `.gdshader` | Fix reported line/symbol in shader code and re-validate via `script.validate` (`language: "gdshader"`). |
| `RUNTIME_SCRIPT_ERROR` | Unhandled GDScript runtime error captured during `sim.step` / `debug.run_project` | Call `debug.get_diagnostics` to inspect `script`, `line`, `function`, `stack_trace`, and `locals`; patch script and re-simulate. |
| `ENGINE_ERROR` / `ENGINE_WARNING` | Engine `ERR_PRINT` / `WARN_PRINT` emitted during execution | Read `debug.get_diagnostics` message & source location; resolve underlying engine call or resource state. |
| `GPU_REQUIRED` | GPU command (`sim.step_and_capture`, `bake.lightmap_gi`, `bake.voxel_gi`) invoked under `--rendering-driver dummy` | Relaunch daemon with `--headless --rendering-driver vulkan` (or `d3d12`). |
| `SIM_NOT_RUNNING` | `sim.step`, `sim.query_*`, or `sim.eval` called before `sim.start` | Call `sim.start` (or `sim.step_and_capture` with `scene_path`). |
| `CAPTURE_FAILED` | Offscreen SubViewport texture capture or PNG write failed | Ensure GPU driver (`vulkan`/`d3d12`), active `Camera3D`/`Camera2D`, and writable `output_dir`. |
| `EVAL_PARSE_ERROR` / `EVAL_EXEC_ERROR` | `sim.eval` expression failed to parse or execute | Check GDScript expression syntax and valid target `node_path`. |
| `BAKE_FAILED` / `BAKE_NO_GEOMETRY` / `BAKE_ERROR_NO_MESHES` | Baking found no valid source geometry or failed | Ensure meshes exist under region, have `gi_mode = 1` (STATIC) and UV2 (`geom.mesh_unwrap_uv2`) for LightmapGI. |
| `VHACD_FAILED` / `UNWRAP_FAILED` / `LOD_FAILED` / `OUTLINE_FAILED` | Geometry processing failed on mesh | Ensure non-empty triangle `ArrayMesh` (pass `convert_primitive_to_array_mesh: true` for primitives). |
| `EMPTY_MESH` / `EMPTY_SILHOUETTE` / `EMPTY_SKELETON` / `EMPTY_CSG` | Input mesh, sprite alpha mask, skeleton, or CSG tree produced empty geometry | Populate valid non-transparent texture, mesh surfaces, bones, or CSG primitives first. |
| `MISSING_TILESET` / `MISSING_MESH_LIBRARY` / `MISSING_NAVPOLY` | Node lacks required resource (`tile_set`, `mesh_library`, `navigation_polygon`) | Create and assign the required resource via `tileset.create`, `bake.mesh_library`, or `navpoly.set_outlines`. |
| `EXPORT_FAILED` | Export preset missing, template binary missing, or PCK/EXE write failed | Upsert preset via `project.export_preset_upsert`, verify `templates/windows_{debug,release}_x86_64.exe` exists, and retry `project.export`. |
| `DEBUG_SERVER_ERROR` / `NO_REMOTE_SESSION` / `PROCESS_LAUNCH_FAILED` | Remote debugger port busy, no connected peer, or executable launch failed | Start server on an open port (`debug.start_server`), launch target with `debug.run_project`, and poll via `debug.poll`. |
| `INTERNAL_ERROR` | Unexpected internal failure | Inspect `message` and `stderr` log; retry with clean session state. |

# Obscura (`obscura` / `godot-agent`) Documentation Router (`docs/INDEX.md`)

Progressive-disclosure index for autonomous agents. Load only the 1–2 files needed for the current step. Machine-readable lookup map: `docs/api/index.json`.

## 1. Protocol & Transports (`docs/protocol/`)

| File | Contents |
| :--- | :--- |
| `docs/protocol/envelope.md` | `DaemonRequest`/`DaemonResponse`, NDJSON & Content-Length JSON-RPC 2.0, atomic rollback, `artifacts`, Variant JSON types |
| `docs/protocol/cli_and_mcp.md` | Binary flags (`bin/obscura.exe` / `bin/godot-agent.exe`), warm socket discovery, `tools/obscura-{cli,mcp}.py` & `tools/godot-agent-{cli,mcp}.py` |

## 2. End-to-End Agent Workflows (`docs/workflows/`)

| File | Covers |
| :--- | :--- |
| `docs/workflows/project_and_scenes.md` | `project.*` init/settings/input/autoloads, `scene.*` graph patches (all 8 ops), `resource.*`, `script.*` compile validation |
| `docs/workflows/assets_and_import.md` | Raw asset import (`.glb`, `.fbx`, `.png`, `.wav`, `.ttf`, `.csv`), deterministic `uid://`, reference-safe `fs.*` moves/deletes |
| `docs/workflows/geometry_tiles_and_baking.md` | `geom.*` (Sprite2D/Mesh3D/VHACD/xatlas/CSG), `tileset.*`/`tilemap.*`, `gridmap.*`, `navpoly.*`, `bake.*`, `rig.*`, `anim.*` |
| `docs/workflows/sim_capture_and_debug.md` | `sim.*` deterministic ticks, scheduled inputs, GPU `rgb`/`depth`/`normal`/`node_id_mask` + legend, `debug.*` runtime trace + locals |
| `docs/workflows/export_and_packaging.md` | `project.export_preset_upsert`, `project.export`/`.pck`/`.zip`, template auto-discovery, standalone `.exe` headless smoke test |

## 3. Generated Command Reference (`docs/api/commands/`)

Regenerated from live `system.schema` (`118` commands across `17` namespaces).

| Domain | File | Commands |
| :--- | :--- | :--- |
| `system` | `docs/api/commands/system.md` | `ping`, `schema`, `class_info`, `list_classes`, `shutdown` |
| `project` | `docs/api/commands/project.md` | `init`, `get_settings`, `set_settings`, `set_input_map`, `add_autoload`, `export_preset_upsert`, `export`, `export_pack`, `export_zip` |
| `scene` | `docs/api/commands/scene.md` | `create`, `open`, `inspect`, `patch`, `save` |
| `resource` | `docs/api/commands/resource.md` | `create`, `patch`, `inspect` |
| `script` | `docs/api/commands/script.md` | `create`, `patch`, `validate` |
| `asset` | `docs/api/commands/asset.md` | `scan`, `import`, `reimport`, `get_import_options`, `set_import_options`, `list`, `uid_resolve`, `deps`, `slice_sprite_sheet` |
| `fs` | `docs/api/commands/fs.md` | `move`, `rename`, `remove`, `duplicate`, `deps`, `owners`, `fix_deps`, `orphans` |
| `geom` | `docs/api/commands/geom.md` | `sprite_to_*`, `mesh_create_*`, `mesh_unwrap_uv2`, `mesh_generate_lods`, `multimesh_populate`, `csg_bake_*` |
| `rig` | `docs/api/commands/rig.md` | `create_physical_skeleton`, `generate_bone_map`, `retarget_skeleton`, `pose_to_rest`, `reset_pose`, `skeleton2d_overwrite_rest`, `export_skeleton_profile` |
| `bake` | `docs/api/commands/bake.md` | `navigation_mesh_3d`, `navigation_polygon_2d`, `occluder_3d`, `voxel_gi`, `lightmap_gi`, `particles_sdf_3d`, `mesh_library` |
| `tileset` | `docs/api/commands/tileset.md` | `create`, `auto_slice_atlas`, `prune_empty_tiles`, `merge_atlases`, `configure_terrains`, `set_tile_physics`, `set_tile_navigation` |
| `tilemap` | `docs/api/commands/tilemap.md` | `set_cells`, `fill_rect`, `clear`, `paint_terrain`, `get_cells` |
| `gridmap` | `docs/api/commands/gridmap.md` | `set_cells`, `fill_box`, `clear`, `get_cells` |
| `navpoly` | `docs/api/commands/navpoly.md` | `set_outlines`, `get_polygons`, `clear` |
| `anim` | `docs/api/commands/anim.md` | `create_library`, `create`, `add_track`, `set_keyframes`, `bake_linear`, `optimize`, `cleanup`, `create_reset`, `inspect` |
| `sim` | `docs/api/commands/sim.md` | `start`, `step`, `step_and_capture`, `stop`, `query_tree`, `query_node`, `query_physics`, `eval` |
| `debug` | `docs/api/commands/debug.md` | `start_server`, `stop_server`, `run_project`, `poll`, `get_diagnostics`, `get_stack_trace`, `get_metrics`, `objectdb_snapshot`, `send_command`, `clear` |

## 4. Generated Runtime `ClassDB` Reference (`docs/api/classes/`)

Sharded `API_CORE` runtime classes (`985` classes) with live property types, defaults, enums, signals, and valid node/resource compositions.

| Category | File | Scope |
| :--- | :--- | :--- |
| Core Nodes | `docs/api/classes/core_nodes.md` | `Node`, `Viewport`, `SubViewport`, `Window`, `CanvasLayer`, `Timer`, `HTTPRequest`, `Multiplayer*` |
| 2D Nodes | `docs/api/classes/2d_nodes.md` | `CanvasItem`, `Node2D`, `Sprite2D`, `AnimatedSprite2D`, `Camera2D`, `Polygon2D`, `PointLight2D`, `Skeleton2D` |
| 3D Nodes | `docs/api/classes/3d_nodes.md` | `Node3D`, `MeshInstance3D`, `Camera3D`, `DirectionalLight3D`, `WorldEnvironment`, `CSG*`, `LightmapGI`, `VoxelGI`, `Skeleton3D` |
| UI Controls | `docs/api/classes/ui_controls.md` | `Control`, `Label`, `Button`, `ColorRect`, `TextureRect`, `BoxContainer`, `MarginContainer`, `ProgressBar`, `Panel` |
| Physics 2D/3D | `docs/api/classes/physics_2d_3d.md` | `StaticBody*`, `RigidBody*`, `CharacterBody*`, `Area*`, `CollisionShape*`, `RayCast*`, `Shape2D`/`Shape3D`, `Joint*` |
| Navigation | `docs/api/classes/navigation.md` | `NavigationRegion2D/3D`, `NavigationAgent2D/3D`, `NavigationMesh`, `NavigationPolygon`, `NavigationLink*` |
| Rendering & Materials | `docs/api/classes/rendering_materials.md` | `BoxMesh`, `SphereMesh`, `ArrayMesh`, `StandardMaterial3D`, `ShaderMaterial`, `Shader`, `Environment`, `Sky`, `Texture*` |
| Animation & Audio | `docs/api/classes/animation_audio.md` | `AnimationPlayer`, `AnimationTree`, `Animation`, `Tween`, `AudioStreamPlayer*`, `AudioStream*`, `BoneMap` |
| TileMap & GridMap | `docs/api/classes/tilemap_gridmap.md` | `TileMapLayer`, `TileSet`, `TileSetAtlasSource`, `TileData`, `GridMap`, `MeshLibrary` |
| Core Resources | `docs/api/classes/resources.md` | `Resource`, `PackedScene`, `Script`, `GDScript`, `Theme`, `StyleBox*`, `Font*`, `InputEvent*`, `AStar*` |
| Servers & Singletons | `docs/api/classes/servers.md` | `RenderingServer`, `PhysicsServer2D/3D`, `NavigationServer*`, `Input`, `InputMap`, `ProjectSettings`, `Performance` |

## 5. Templates, Errors & Machine Index

- `docs/api/index.json` — Compact JSON router (`command_domains`, `class_categories`, `class_to_category`, `diagnostic_codes`).
- `docs/api/templates.md` — Minimal canonical `.tscn`, `.tres`, `.gd`, and `.gdshader` starters.
- `docs/api/errors.md` — Stable diagnostic error codes and deterministic recovery actions.

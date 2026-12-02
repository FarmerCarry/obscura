# Daemon Commands: `navpoly.*`

Namespace `navpoly` exposes **3** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `navpoly.set_outlines` `[mutates_project]`

Set declarative 2D navigation polygon outlines (outer rings + holes/obstructions) and bake polygons on a NavigationRegion2D or .tres.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | res:// path to .tscn scene containing a NavigationRegion2D. |
| `node_path` | `string` | no | Node path to the NavigationRegion2D inside the scene (default '.'). |
| `resource_path` | `string` | no | Standalone res:// path to a NavigationPolygon .tres (alternative to scene_path). |
| `outlines` | `array<array>` | yes | Polygon outlines [[[x,y], ...], ...] (outer rings and nested holes). |
| `obstruction_outlines` | `array<array>` | no | Optional explicit obstruction polygons to carve out. |
| `agent_radius` | `number` | no | Navigation agent radius for offset baking. |
| `cell_size` | `number` | no | Rasterization cell size. |
| `border_size` | `number` | no | Border size around baking rect. |
| `partition_type` | `string (convex_partition|triangulate)` | no | Polygon partition type. |
| `bake_mode` | `string (auto|make_polygons|server_bake)` | no | Baking mode (default auto). |

```json
{"cmd":"navpoly.set_outlines","args":{"outlines":[[[0,0],[64,0],[64,64]]]}}
```

## `navpoly.get_polygons`

Inspect outlines, vertices, and baked convex/triangulated polygons of a NavigationPolygon.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | res:// path to .tscn scene containing a NavigationRegion2D. |
| `node_path` | `string` | no | Node path to the NavigationRegion2D (default '.'). |
| `resource_path` | `string` | no | Standalone res:// path to a NavigationPolygon .tres. |

```json
{"cmd":"navpoly.get_polygons","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `navpoly.clear` `[mutates_project]`

Clear all outlines, vertices, and baked polygons from a NavigationPolygon.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | res:// path to .tscn scene containing a NavigationRegion2D. |
| `node_path` | `string` | no | Node path to the NavigationRegion2D (default '.'). |
| `resource_path` | `string` | no | Standalone res:// path to a NavigationPolygon .tres. |

```json
{"cmd":"navpoly.clear","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```


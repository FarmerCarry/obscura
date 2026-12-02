# Daemon Commands: `tilemap.*`

Namespace `tilemap` exposes **5** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `tilemap.set_cells` `[mutates_project]`

Set cells on a TileMapLayer node inside a .tscn declaratively (no hand-crafted binary tile_map_data).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | res:// path to the .tscn scene. |
| `node_path` | `string` | no | Node path to the TileMapLayer inside the scene (default '.'). |
| `cells` | `array<object>` | no | List of cells to place or erase (optional if 'cells_flat' is provided). |
| `cells_flat` | `array<integer>` | no | Optional flat packed integer array of cells [x, y, source_id, atlas_x, atlas_y, alt_tile, ...] (stride 6). |
| `tileset_path` | `string` | no | Optional TileSet .tres path to assign to the TileMapLayer. |

```json
{"cmd":"tilemap.set_cells","args":{"scene_path":"res://scenes/main.tscn"}}
```

## `tilemap.fill_rect` `[mutates_project]`

Fill a rectangular region of cells on a TileMapLayer node inside a .tscn.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | res:// path to the .tscn scene. |
| `node_path` | `string` | no | Node path to the TileMapLayer (default '.'). |
| `rect` | `any` | no | Rectangle {x, y, w, h} or [x, y, w, h]. |
| `from` | `array<integer>` | no | 2D integer coordinate [x, y]. |
| `to` | `array<integer>` | no | 2D integer coordinate [x, y]. |
| `source_id` | `integer` | no | Source ID (default 0; -1 erases). |
| `atlas_coords` | `array<integer>` | no | 2D integer coordinate [x, y]. |
| `alternative_tile` | `integer` | no | Alternative tile ID (default 0). |
| `hollow` | `boolean` | no | Fill only the perimeter border (default false). |

```json
{"cmd":"tilemap.fill_rect","args":{"scene_path":"res://scenes/main.tscn"}}
```

## `tilemap.clear` `[mutates_project]`

Clear all cells (or a rectangular sub-region) on a TileMapLayer node inside a .tscn.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | res:// path to the .tscn scene. |
| `node_path` | `string` | no | Node path to the TileMapLayer (default '.'). |
| `rect` | `any` | no | Optional rectangle {x, y, w, h} or [x, y, w, h] to clear. |

```json
{"cmd":"tilemap.clear","args":{"scene_path":"res://scenes/main.tscn"}}
```

## `tilemap.paint_terrain` `[mutates_project]`

Run Godot's terrain/autotile constraint solver over cells or a rect on a TileMapLayer and save the .tscn.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | res:// path to the .tscn scene. |
| `node_path` | `string` | no | Node path to the TileMapLayer (default '.'). |
| `mode` | `string (connect|path|rect)` | no | Terrain paint mode: connect, path, or rect (default connect). |
| `cells` | `array<array>` | no | Cell coordinates [[x, y], ...] for connect/path modes. |
| `rect` | `any` | no | Rectangle {x, y, w, h} or [x, y, w, h] for rect mode. |
| `terrain_set` | `integer` | no | Terrain set index (default 0). |
| `terrain` | `integer` | yes | Terrain index (-1 erases terrain). |
| `ignore_empty_terrains` | `boolean` | no | Ignore empty neighbor peering bits (default true). |

```json
{"cmd":"tilemap.paint_terrain","args":{"scene_path":"res://scenes/main.tscn","terrain":0}}
```

## `tilemap.get_cells`

Decode opaque binary tile_map_data from a TileMapLayer into legible JSON cell records.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | res:// path to the .tscn scene. |
| `node_path` | `string` | no | Node path to the TileMapLayer (default '.'). |
| `rect` | `any` | no | Optional rectangle filter {x, y, w, h} or [x, y, w, h]. |

```json
{"cmd":"tilemap.get_cells","args":{"scene_path":"res://scenes/main.tscn"}}
```


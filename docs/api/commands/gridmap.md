# Daemon Commands: `gridmap.*`

Namespace `gridmap` exposes **4** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `gridmap.set_cells` `[mutates_project]`

Set cells on a GridMap node inside a .tscn declaratively (no manual octant bit-packing).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | res:// path to the .tscn scene. |
| `node_path` | `string` | no | Node path to the GridMap inside the scene (default '.'). |
| `cells` | `array<object>` | no | List of 3D cells to place or clear (optional if 'cells_flat' is provided). |
| `cells_flat` | `array<integer>` | no | Optional flat packed integer array of 3D cells [x, y, z, item, orientation, ...] (stride 5). |
| `mesh_library_path` | `string` | no | Optional MeshLibrary .tres path to assign to the GridMap. |

```json
{"cmd":"gridmap.set_cells","args":{"scene_path":"res://scenes/main.tscn"}}
```

## `gridmap.fill_box` `[mutates_project]`

Fill an axis-aligned 3D integer box (solid or hollow) on a GridMap node inside a .tscn.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | res:// path to the .tscn scene. |
| `node_path` | `string` | no | Node path to the GridMap (default '.'). |
| `from` | `array<integer>` | yes | 3D integer cell coordinate [x, y, z]. |
| `to` | `array<integer>` | yes | 3D integer cell coordinate [x, y, z]. |
| `item` | `any` | no | MeshLibrary item ID (int, -1 to clear) or item name. |
| `item_name` | `string` | no | MeshLibrary item name. |
| `orientation` | `integer` | no | Orthogonal rotation index 0..23 (default 0). |
| `hollow` | `boolean` | no | Fill only the outer 6 faces of the box (default false). |
| `mesh_library_path` | `string` | no | Optional MeshLibrary .tres path to assign to the GridMap. |

```json
{"cmd":"gridmap.fill_box","args":{"scene_path":"res://scenes/main.tscn","from":[0,0,0],"to":[0,0,0]}}
```

## `gridmap.clear` `[mutates_project]`

Clear all cells (or a 3D box region) on a GridMap node inside a .tscn.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | res:// path to the .tscn scene. |
| `node_path` | `string` | no | Node path to the GridMap (default '.'). |
| `from` | `array<integer>` | no | 3D integer cell coordinate [x, y, z]. |
| `to` | `array<integer>` | no | 3D integer cell coordinate [x, y, z]. |

```json
{"cmd":"gridmap.clear","args":{"scene_path":"res://scenes/main.tscn"}}
```

## `gridmap.get_cells`

Decode bit-packed GridMap octants into clean JSON cell records.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | res:// path to the .tscn scene. |
| `node_path` | `string` | no | Node path to the GridMap (default '.'). |
| `from` | `array<integer>` | no | 3D integer cell coordinate [x, y, z]. |
| `to` | `array<integer>` | no | 3D integer cell coordinate [x, y, z]. |
| `item` | `integer` | no | Optional item ID filter. |

```json
{"cmd":"gridmap.get_cells","args":{"scene_path":"res://scenes/main.tscn"}}
```


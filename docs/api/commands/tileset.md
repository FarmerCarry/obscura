# Daemon Commands: `tileset.*`

Namespace `tileset` exposes **7** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `tileset.create` `[mutates_project]`

Create a TileSet resource (.tres) with declarative shape, layers, and terrain sets.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Target res:// path for the .tres TileSet resource. |
| `tile_size` | `array<integer>` | no | 2D integer coordinate [x, y]. |
| `tile_shape` | `string (square|isometric|half_offset_square|hexagon)` | no | Tile shape. |
| `tile_layout` | `string` | no | Tile layout (stacked, stacked_offset, stairs_right, stairs_down, diamond_right, diamond_down). |
| `tile_offset_axis` | `string` | no | Tile offset axis (horizontal or vertical). |
| `physics_layers` | `any` | no | Physics layer count (int) or array of {collision_layer, collision_mask, collision_priority}. |
| `navigation_layers` | `any` | no | Navigation layer count (int) or array of {layers}. |
| `occlusion_layers` | `any` | no | Occlusion layer count (int) or array of {light_mask, sdf_collision}. |
| `terrain_sets` | `array<object>` | no | Optional terrain set definitions [{mode, terrains:[{name, color}]}]. |
| `custom_data_layers` | `array<object>` | no | Optional custom data layers [{name, type}]. |

```json
{"cmd":"tileset.create","args":{"path":"res://scenes/main.tscn"}}
```

## `tileset.auto_slice_atlas` `[mutates_project]`

Add or update a TileSetAtlasSource from a texture and auto-create tiles for every non-transparent cell.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `tileset_path` | `string` | yes | Path to the TileSet .tres resource. |
| `texture_path` | `string` | yes | res:// path to the source Texture2D/image. |
| `source_id` | `integer` | no | Optional source ID override (-1 for next available). |
| `source_name` | `string` | no | Optional atlas source name. |
| `texture_region_size` | `array<integer>` | no | 2D integer coordinate [x, y]. |
| `margins` | `array<integer>` | no | 2D integer coordinate [x, y]. |
| `separation` | `array<integer>` | no | 2D integer coordinate [x, y]. |
| `alpha_threshold` | `number` | no | Minimum alpha (0.0..1.0) to treat a pixel as opaque (default 0.0). |
| `use_texture_padding` | `boolean` | no | Enable texture padding (default true). |
| `replace_existing_tiles` | `boolean` | no | Clear existing tiles in the source before slicing (default false). |

```json
{"cmd":"tileset.auto_slice_atlas","args":{"tileset_path":"res://assets/tileset.tres","texture_path":"res://assets/sprite.png"}}
```

## `tileset.prune_empty_tiles` `[mutates_project]`

Remove tiles whose texture regions are fully transparent (or outside texture bounds).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `tileset_path` | `string` | yes | Path to the TileSet .tres resource. |
| `source_id` | `integer` | no | Optional source ID (omit to prune all atlas sources). |
| `alpha_threshold` | `number` | no | Alpha threshold (default 0.0). |
| `remove_outside_texture` | `boolean` | no | Also remove tiles outside texture bounds (default true). |

```json
{"cmd":"tileset.prune_empty_tiles","args":{"tileset_path":"res://assets/tileset.tres"}}
```

## `tileset.merge_atlases` `[mutates_project]`

Merge multiple TileSetAtlasSource entries into a single packed atlas texture and TileSetAtlasSource.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `tileset_path` | `string` | yes | Path to the TileSet .tres resource. |
| `output_texture_path` | `string` | yes | res:// output PNG path for the merged atlas texture. |
| `source_ids` | `array<integer>` | no | Source IDs to merge (omit to merge all atlas sources). |
| `max_columns` | `integer` | no | Wrap to next row after this many columns (default 20). |
| `delete_originals` | `boolean` | no | Remove original atlas sources and add coordinate tile proxies (default false). |
| `merged_source_name` | `string` | no | Optional name for the merged atlas source. |

```json
{"cmd":"tileset.merge_atlases","args":{"tileset_path":"res://assets/tileset.tres","output_texture_path":"res://assets/output.tres"}}
```

## `tileset.configure_terrains` `[mutates_project]`

Declaratively configure terrain sets, named terrains, and per-tile terrain & peering bit assignments.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `tileset_path` | `string` | yes | Path to the TileSet .tres resource. |
| `terrain_sets` | `array<object>` | no | Terrain set definitions [{index?, mode, terrains:[{index?, name, color?}]}]. |
| `tile_assignments` | `array<object>` | no | Per-tile terrain assignments [{source_id, atlas_coords:[x,y], alternative_tile?, terrain_set, terrain, peering_bits:{top_side,...}}]. |

```json
{"cmd":"tileset.configure_terrains","args":{"tileset_path":"res://assets/tileset.tres"}}
```

## `tileset.set_tile_physics` `[mutates_project]`

Assign declarative collision polygons to a specific atlas tile on a physics layer.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `tileset_path` | `string` | yes | Path to the TileSet .tres resource. |
| `source_id` | `integer` | no | Atlas source ID (default 0). |
| `atlas_coords` | `array<integer>` | yes | 2D integer coordinate [x, y]. |
| `alternative_tile` | `integer` | no | Alternative tile ID (default 0). |
| `physics_layer` | `integer` | no | Physics layer index (default 0). |
| `polygons` | `array` | yes | Array of polygons ([[x,y],...] or {points:[[x,y],...], one_way?, one_way_margin?}). |
| `linear_velocity` | `array<number>` | no | 2D floating-point coordinate [x, y]. |
| `angular_velocity` | `number` | no | Constant angular velocity. |

```json
{"cmd":"tileset.set_tile_physics","args":{"tileset_path":"res://assets/tileset.tres","atlas_coords":[0,0],"polygons":[[[0,0],[64,0],[64,64]]]}}
```

## `tileset.set_tile_navigation` `[mutates_project]`

Assign declarative navigation polygon outlines to a specific atlas tile on a navigation layer.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `tileset_path` | `string` | yes | Path to the TileSet .tres resource. |
| `source_id` | `integer` | no | Atlas source ID (default 0). |
| `atlas_coords` | `array<integer>` | yes | 2D integer coordinate [x, y]. |
| `alternative_tile` | `integer` | no | Alternative tile ID (default 0). |
| `navigation_layer` | `integer` | no | Navigation layer index (default 0). |
| `outlines` | `array<array>` | no | Array of polygon outlines [[[x,y],...], ...]. |
| `polygon` | `array<array>` | no | Polygon points [[x, y], ...]. |

```json
{"cmd":"tileset.set_tile_navigation","args":{"tileset_path":"res://assets/tileset.tres","atlas_coords":[0,0]}}
```


# Runtime ClassDB Reference: TileMap, TileSet & GridMap (`tilemap_gridmap`)

TileMapLayer, TileMap, TileSet, TileSetAtlasSource, TileData, GridMap, and MeshLibrary. (**10** `API_CORE` classes).
Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.

## Valid Node & Resource Compositions

| Parent / Node | Property | Expected Type & Authoring Command |
| :--- | :--- | :--- |
| `TileMapLayer` | `tile_set` | `TileSet` (`.tres`, authored via `tileset.*`, painted via `tilemap.*`) |
| `TileSet` | sources (`TileSetAtlasSource`) | Added via `tileset.auto_slice_atlas`, physics via `tileset.set_tile_physics` |
| `GridMap` | `mesh_library` | `MeshLibrary` (`.meshlib`, baked via `bake.mesh_library`, populated via `gridmap.*`) |

## `GridMap` : `Node3D` `[instantiable]`

**Properties:**
- `mesh_library`: `MeshLibrary`
- `physics_material`: `PhysicsMaterial`
- `cell_size`: `Vector3` = `Vector3(2, 2, 2)`
- `cell_octant_size`: `int` = `8`
- `cell_center_x`: `bool` = `true`
- `cell_center_y`: `bool` = `true`
- `cell_center_z`: `bool` = `true`
- `cell_scale`: `float` = `1.0`
- `collision_layer`: `int` = `1`
- `collision_mask`: `int` = `1`
- `collision_priority`: `float` = `1.0`
- `collision_visibility_mode`: `int enum(Default,Force Show,Force Hide)` = `0`
- `bake_navigation`: `bool` = `false`
- `debug_show_octants`: `bool` = `false`
- `debug_octant_color`: `Color` = `Color(1, 1, 1, 1)`

**Enums:**
- `DebugVisibilityMode`: DEBUG_VISIBILITY_MODE_DEFAULT=0, DEBUG_VISIBILITY_MODE_FORCE_SHOW=1, DEBUG_VISIBILITY_MODE_FORCE_HIDE=2

**Signals:** `cell_size_changed(cell_size: Vector3)`, `changed()`

## `MeshLibrary` : `Resource` `[instantiable]`

## `TileData` : `Object` `[instantiable]`

**Properties:**
- `flip_h`: `bool` = `false`
- `flip_v`: `bool` = `false`
- `transpose`: `bool` = `false`
- `texture_origin`: `Vector2i` = `Vector2i(0, 0)`
- `modulate`: `Color` = `Color(1, 1, 1, 1)`
- `material`: `CanvasItemMaterial,ShaderMaterial`
- `z_index`: `int` = `0`
- `y_sort_origin`: `int` = `0`
- `terrain_set`: `int` = `-1`
- `terrain`: `int` = `-1`
- `probability`: `float` = `1.0`

**Signals:** `changed()`

## `TileMap` : `Node2D` `[instantiable]`

**Properties:**
- `tile_set`: `TileSet`
- `rendering_quadrant_size`: `int` = `16`
- `collision_animatable`: `bool` = `false`
- `collision_visibility_mode`: `int enum(Default,Force Show,Force Hide)` = `0`
- `navigation_visibility_mode`: `int enum(Default,Force Show,Force Hide)` = `0`
- `layers`: `Nil`

**Enums:**
- `VisibilityMode`: VISIBILITY_MODE_DEFAULT=0, VISIBILITY_MODE_FORCE_HIDE=2, VISIBILITY_MODE_FORCE_SHOW=1

**Signals:** `changed()`

## `TileMapLayer` : `Node2D` `[instantiable]`

**Properties:**
- `tile_map_data`: `PackedByteArray` = `PackedByteArray()`
- `enabled`: `bool` = `true`
- `tile_set`: `TileSet`
- `occlusion_enabled`: `bool` = `true`
- `y_sort_origin`: `int` = `0`
- `x_draw_order_reversed`: `bool` = `false`
- `rendering_quadrant_size`: `int` = `16`
- `collision_enabled`: `bool` = `true`
- `use_kinematic_bodies`: `bool` = `false`
- `collision_visibility_mode`: `int enum(Default,Force Show,Force Hide)` = `0`
- `physics_quadrant_size`: `int` = `16`
- `navigation_enabled`: `bool` = `true`
- `navigation_visibility_mode`: `int enum(Default,Force Show,Force Hide)` = `0`

**Enums:**
- `DebugVisibilityMode`: DEBUG_VISIBILITY_MODE_DEFAULT=0, DEBUG_VISIBILITY_MODE_FORCE_HIDE=2, DEBUG_VISIBILITY_MODE_FORCE_SHOW=1

**Signals:** `changed()`

## `TileMapPattern` : `Resource` `[instantiable]`

## `TileSet` : `Resource` `[instantiable]`

**Properties:**
- `tile_shape`: `int enum(Square,Isometric,Half-Offset Square,Hexagon)` = `0`
- `tile_layout`: `int enum(Stacked,Stacked Offset,Stairs Right,Stairs Down,Diamond Right,Diamond Down)` = `0`
- `tile_offset_axis`: `int enum(Horizontal Offset,Vertical Offset)` = `0`
- `tile_size`: `Vector2i` = `Vector2i(16, 16)`
- `uv_clipping`: `bool` = `false`
- `occlusion_layers`: `Nil`
- `physics_layers`: `Nil`
- `terrain_sets`: `Nil`
- `navigation_layers`: `Nil`
- `custom_data_layers`: `Nil`

**Enums:**
- `TileShape`: TILE_SHAPE_SQUARE=0, TILE_SHAPE_ISOMETRIC=1, TILE_SHAPE_HALF_OFFSET_SQUARE=2, TILE_SHAPE_HEXAGON=3
- `TileLayout`: TILE_LAYOUT_STACKED=0, TILE_LAYOUT_STACKED_OFFSET=1, TILE_LAYOUT_STAIRS_RIGHT=2, TILE_LAYOUT_STAIRS_DOWN=3, TILE_LAYOUT_DIAMOND_RIGHT=4, TILE_LAYOUT_DIAMOND_DOWN=5
- `TileOffsetAxis`: TILE_OFFSET_AXIS_HORIZONTAL=0, TILE_OFFSET_AXIS_VERTICAL=1
- `CellNeighbor`: CELL_NEIGHBOR_RIGHT_SIDE=0, CELL_NEIGHBOR_RIGHT_CORNER=1, CELL_NEIGHBOR_BOTTOM_RIGHT_SIDE=2, CELL_NEIGHBOR_BOTTOM_RIGHT_CORNER=3, CELL_NEIGHBOR_BOTTOM_SIDE=4, CELL_NEIGHBOR_BOTTOM_CORNER=5, CELL_NEIGHBOR_BOTTOM_LEFT_SIDE=6, CELL_NEIGHBOR_BOTTOM_LEFT_CORNER=7, CELL_NEIGHBOR_LEFT_SIDE=8, CELL_NEIGHBOR_LEFT_CORNER=9, CELL_NEIGHBOR_TOP_LEFT_SIDE=10, CELL_NEIGHBOR_TOP_LEFT_CORNER=11, CELL_NEIGHBOR_TOP_SIDE=12, CELL_NEIGHBOR_TOP_CORNER=13, CELL_NEIGHBOR_TOP_RIGHT_SIDE=14, CELL_NEIGHBOR_TOP_RIGHT_CORNER=15
- `TerrainMode`: TERRAIN_MODE_MATCH_CORNERS_AND_SIDES=0, TERRAIN_MODE_MATCH_CORNERS=1, TERRAIN_MODE_MATCH_SIDES=2

## `TileSetAtlasSource` : `TileSetSource` `[instantiable]`

**Properties:**
- `texture`: `Texture2D`
- `margins`: `Vector2i` = `Vector2i(0, 0)`
- `separation`: `Vector2i` = `Vector2i(0, 0)`
- `texture_region_size`: `Vector2i` = `Vector2i(16, 16)`
- `use_texture_padding`: `bool` = `true`

**Enums:**
- `TileAnimationMode`: TILE_ANIMATION_MODE_DEFAULT=0, TILE_ANIMATION_MODE_RANDOM_START_TIMES=1, TILE_ANIMATION_MODE_MAX=2

## `TileSetScenesCollectionSource` : `TileSetSource` `[instantiable]`

## `TileSetSource` : `Resource` `[abstract/singleton]`


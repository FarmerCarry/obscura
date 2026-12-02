# Runtime ClassDB Reference: Navigation 2D & 3D (`navigation`)

NavigationRegion2D/3D, NavigationAgent2D/3D, links, obstacles, NavigationMesh, and NavigationPolygon. (**16** `API_CORE` classes).
Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.

## Valid Node & Resource Compositions

| Parent / Node | Property | Expected Type & Authoring Command |
| :--- | :--- | :--- |
| `NavigationRegion3D` | `navigation_mesh` | `NavigationMesh` (baked via `bake.navigation_mesh_3d`) |
| `NavigationRegion2D` | `navigation_polygon` | `NavigationPolygon` (authored via `navpoly.set_outlines` + `bake.navigation_polygon_2d`) |
| `NavigationAgent3D` / `2D` | Child of `CharacterBody3D` / `Node2D` | Runtime pathfinding agent |

## `NavigationAgent2D` : `Node` `[instantiable]`

**Properties:**
- `target_position`: `Vector2` = `Vector2(0, 0)`
- `path_desired_distance`: `float` = `20.0`
- `target_desired_distance`: `float` = `10.0`
- `path_max_distance`: `float` = `100.0`
- `navigation_layers`: `int` = `1`
- `pathfinding_algorithm`: `int enum(AStar)` = `0`
- `path_postprocessing`: `int enum(Corridorfunnel,Edgecentered,None)` = `0`
- `path_metadata_flags`: `int flags(Include Types,Include RIDs,Include Owners)` = `7`
- `simplify_path`: `bool` = `false`
- `simplify_epsilon`: `float` = `0.0`
- `path_return_max_length`: `float` = `0.0`
- `path_return_max_radius`: `float` = `0.0`
- `path_search_max_polygons`: `int` = `4096`
- `path_search_max_distance`: `float` = `0.0`
- `avoidance_enabled`: `bool` = `false`
- `velocity`: `Vector2` = `Vector2(0, 0)`
- `radius`: `float` = `10.0`
- `neighbor_distance`: `float` = `500.0`
- `max_neighbors`: `int` = `10`
- `time_horizon_agents`: `float` = `1.0`
- `time_horizon_obstacles`: `float` = `0.0`
- `max_speed`: `float` = `100.0`
- `avoidance_layers`: `int` = `1`
- `avoidance_mask`: `int` = `1`
- `avoidance_priority`: `float` = `1.0`
- `debug_enabled`: `bool` = `false`
- `debug_use_custom`: `bool` = `false`
- `debug_path_custom_color`: `Color` = `Color(1, 1, 1, 1)`
- `debug_path_custom_point_size`: `float` = `4.0`
- `debug_path_custom_line_width`: `float` = `-1.0`

**Signals:** `path_changed()`, `target_reached()`, `waypoint_reached(details: Dictionary)`, `link_reached(details: Dictionary)`, `navigation_finished()`, `velocity_computed(safe_velocity: Vector2)`

## `NavigationAgent3D` : `Node` `[instantiable]`

**Properties:**
- `target_position`: `Vector3` = `Vector3(0, 0, 0)`
- `path_desired_distance`: `float` = `1.0`
- `target_desired_distance`: `float` = `1.0`
- `path_height_offset`: `float` = `0.0`
- `path_max_distance`: `float` = `5.0`
- `navigation_layers`: `int` = `1`
- `pathfinding_algorithm`: `int enum(AStar)` = `0`
- `path_postprocessing`: `int enum(Corridorfunnel,Edgecentered,None)` = `0`
- `path_metadata_flags`: `int flags(Include Types,Include RIDs,Include Owners)` = `7`
- `simplify_path`: `bool` = `false`
- `simplify_epsilon`: `float` = `0.0`
- `path_return_max_length`: `float` = `0.0`
- `path_return_max_radius`: `float` = `0.0`
- `path_search_max_polygons`: `int` = `4096`
- `path_search_max_distance`: `float` = `0.0`
- `avoidance_enabled`: `bool` = `false`
- `velocity`: `Vector3` = `Vector3(0, 0, 0)`
- `height`: `float` = `1.0`
- `radius`: `float` = `0.5`
- `neighbor_distance`: `float` = `50.0`
- `max_neighbors`: `int` = `10`
- `time_horizon_agents`: `float` = `1.0`
- `time_horizon_obstacles`: `float` = `0.0`
- `max_speed`: `float` = `10.0`
- `use_3d_avoidance`: `bool` = `false`
- `keep_y_velocity`: `bool` = `true`
- `avoidance_layers`: `int` = `1`
- `avoidance_mask`: `int` = `1`
- `avoidance_priority`: `float` = `1.0`
- `debug_enabled`: `bool` = `false`
- `debug_use_custom`: `bool` = `false`
- `debug_path_custom_color`: `Color` = `Color(1, 1, 1, 1)`
- `debug_path_custom_point_size`: `float` = `4.0`

**Signals:** `path_changed()`, `target_reached()`, `waypoint_reached(details: Dictionary)`, `link_reached(details: Dictionary)`, `navigation_finished()`, `velocity_computed(safe_velocity: Vector3)`

## `NavigationLink2D` : `Node2D` `[instantiable]`

**Properties:**
- `enabled`: `bool` = `true`
- `bidirectional`: `bool` = `true`
- `navigation_layers`: `int` = `1`
- `start_position`: `Vector2` = `Vector2(0, 0)`
- `end_position`: `Vector2` = `Vector2(0, 0)`
- `enter_cost`: `float` = `0.0`
- `travel_cost`: `float` = `1.0`

## `NavigationLink3D` : `Node3D` `[instantiable]`

**Properties:**
- `enabled`: `bool` = `true`
- `bidirectional`: `bool` = `true`
- `navigation_layers`: `int` = `1`
- `start_position`: `Vector3` = `Vector3(0, 0, 0)`
- `end_position`: `Vector3` = `Vector3(0, 0, 0)`
- `enter_cost`: `float` = `0.0`
- `travel_cost`: `float` = `1.0`

## `NavigationMesh` : `Resource` `[instantiable]`

**Properties:**
- `sample_partition_type`: `int enum(Watershed,Monotone,Layers)` = `0`
- `geometry_parsed_geometry_type`: `int enum(Mesh Instances,Static Colliders,Both)` = `2`
- `geometry_collision_mask`: `int` = `4294967295`
- `geometry_source_geometry_mode`: `int enum(Root Node Children,Group With Children,Group Explicit)` = `0`
- `geometry_source_group_name`: `String` = `&"navigation_mesh_source_group"`
- `cell_size`: `float` = `0.25`
- `cell_height`: `float` = `0.25`
- `border_size`: `float` = `0.0`
- `agent_height`: `float` = `1.5`
- `agent_radius`: `float` = `0.5`
- `agent_max_climb`: `float` = `0.25`
- `agent_max_slope`: `float` = `45.0`
- `region_min_size`: `float` = `2.0`
- `region_merge_size`: `float` = `20.0`
- `edge_max_length`: `float` = `0.0`
- `edge_max_error`: `float` = `1.3`
- `vertices_per_polygon`: `float` = `6.0`
- `detail_sample_distance`: `float` = `6.0`
- `detail_sample_max_error`: `float` = `1.0`
- `filter_low_hanging_obstacles`: `bool` = `false`
- `filter_ledge_spans`: `bool` = `false`
- `filter_walkable_low_height_spans`: `bool` = `false`
- `filter_baking_aabb`: `AABB` = `AABB(0, 0, 0, 0, 0, 0)`
- `filter_baking_aabb_offset`: `Vector3` = `Vector3(0, 0, 0)`

**Enums:**
- `SamplePartitionType`: SAMPLE_PARTITION_WATERSHED=0, SAMPLE_PARTITION_MONOTONE=1, SAMPLE_PARTITION_LAYERS=2, SAMPLE_PARTITION_MAX=3
- `ParsedGeometryType`: PARSED_GEOMETRY_MESH_INSTANCES=0, PARSED_GEOMETRY_STATIC_COLLIDERS=1, PARSED_GEOMETRY_BOTH=2, PARSED_GEOMETRY_MAX=3
- `SourceGeometryMode`: SOURCE_GEOMETRY_ROOT_NODE_CHILDREN=0, SOURCE_GEOMETRY_GROUPS_WITH_CHILDREN=1, SOURCE_GEOMETRY_GROUPS_EXPLICIT=2, SOURCE_GEOMETRY_MAX=3

## `NavigationMeshSourceGeometryData2D` : `Resource` `[instantiable]`

## `NavigationMeshSourceGeometryData3D` : `Resource` `[instantiable]`

## `NavigationObstacle2D` : `Node2D` `[instantiable]`

**Properties:**
- `radius`: `float` = `0.0`
- `vertices`: `PackedVector2Array` = `PackedVector2Array()`
- `affect_navigation_mesh`: `bool` = `false`
- `carve_navigation_mesh`: `bool` = `false`
- `avoidance_enabled`: `bool` = `true`
- `velocity`: `Vector2` = `Vector2(0, 0)`
- `avoidance_layers`: `int` = `1`

## `NavigationObstacle3D` : `Node3D` `[instantiable]`

**Properties:**
- `radius`: `float` = `0.0`
- `height`: `float` = `1.0`
- `vertices`: `PackedVector3Array` = `PackedVector3Array()`
- `affect_navigation_mesh`: `bool` = `false`
- `carve_navigation_mesh`: `bool` = `false`
- `avoidance_enabled`: `bool` = `true`
- `velocity`: `Vector3` = `Vector3(0, 0, 0)`
- `avoidance_layers`: `int` = `1`
- `use_3d_avoidance`: `bool` = `false`

## `NavigationPathQueryParameters2D` : `RefCounted` `[instantiable]`

**Properties:**
- `map`: `RID` = `RID()`
- `start_position`: `Vector2` = `Vector2(0, 0)`
- `target_position`: `Vector2` = `Vector2(0, 0)`
- `navigation_layers`: `int` = `1`
- `pathfinding_algorithm`: `int enum(AStar)` = `0`
- `path_postprocessing`: `int enum(Corridorfunnel,Edgecentered,None)` = `0`
- `metadata_flags`: `int flags(Include Types,Include RIDs,Include Owners)` = `7`
- `simplify_path`: `bool` = `false`
- `simplify_epsilon`: `float` = `0.0`
- `excluded_regions`: `Array` = `[]`
- `included_regions`: `Array` = `[]`
- `path_return_max_length`: `float` = `0.0`
- `path_return_max_radius`: `float` = `0.0`
- `path_search_max_polygons`: `int` = `4096`
- `path_search_max_distance`: `float` = `0.0`

**Enums:**
- `PathfindingAlgorithm`: PATHFINDING_ALGORITHM_ASTAR=0
- `PathPostProcessing`: PATH_POSTPROCESSING_CORRIDORFUNNEL=0, PATH_POSTPROCESSING_EDGECENTERED=1, PATH_POSTPROCESSING_NONE=2
- `PathMetadataFlags`: PATH_METADATA_INCLUDE_NONE=0, PATH_METADATA_INCLUDE_TYPES=1, PATH_METADATA_INCLUDE_RIDS=2, PATH_METADATA_INCLUDE_OWNERS=4, PATH_METADATA_INCLUDE_ALL=7

## `NavigationPathQueryParameters3D` : `RefCounted` `[instantiable]`

**Properties:**
- `map`: `RID` = `RID()`
- `start_position`: `Vector3` = `Vector3(0, 0, 0)`
- `target_position`: `Vector3` = `Vector3(0, 0, 0)`
- `navigation_layers`: `int` = `1`
- `pathfinding_algorithm`: `int enum(AStar)` = `0`
- `path_postprocessing`: `int enum(Corridorfunnel,Edgecentered,None)` = `0`
- `metadata_flags`: `int flags(Include Types,Include RIDs,Include Owners)` = `7`
- `simplify_path`: `bool` = `false`
- `simplify_epsilon`: `float` = `0.0`
- `excluded_regions`: `Array` = `[]`
- `included_regions`: `Array` = `[]`
- `path_return_max_length`: `float` = `0.0`
- `path_return_max_radius`: `float` = `0.0`
- `path_search_max_polygons`: `int` = `4096`
- `path_search_max_distance`: `float` = `0.0`

**Enums:**
- `PathfindingAlgorithm`: PATHFINDING_ALGORITHM_ASTAR=0
- `PathPostProcessing`: PATH_POSTPROCESSING_CORRIDORFUNNEL=0, PATH_POSTPROCESSING_EDGECENTERED=1, PATH_POSTPROCESSING_NONE=2
- `PathMetadataFlags`: PATH_METADATA_INCLUDE_NONE=0, PATH_METADATA_INCLUDE_TYPES=1, PATH_METADATA_INCLUDE_RIDS=2, PATH_METADATA_INCLUDE_OWNERS=4, PATH_METADATA_INCLUDE_ALL=7

## `NavigationPathQueryResult2D` : `RefCounted` `[instantiable]`

**Properties:**
- `path`: `PackedVector2Array` = `PackedVector2Array()`
- `path_types`: `PackedInt32Array` = `PackedInt32Array()`
- `path_rids`: `Array` = `[]`
- `path_owner_ids`: `PackedInt64Array` = `PackedInt64Array()`
- `path_length`: `float` = `0.0`

**Enums:**
- `PathSegmentType`: PATH_SEGMENT_TYPE_REGION=0, PATH_SEGMENT_TYPE_LINK=1

## `NavigationPathQueryResult3D` : `RefCounted` `[instantiable]`

**Properties:**
- `path`: `PackedVector3Array` = `PackedVector3Array()`
- `path_types`: `PackedInt32Array` = `PackedInt32Array()`
- `path_rids`: `Array` = `[]`
- `path_owner_ids`: `PackedInt64Array` = `PackedInt64Array()`
- `path_length`: `float` = `0.0`

**Enums:**
- `PathSegmentType`: PATH_SEGMENT_TYPE_REGION=0, PATH_SEGMENT_TYPE_LINK=1

## `NavigationPolygon` : `Resource` `[instantiable]`

**Properties:**
- `sample_partition_type`: `int enum(Convex Partition,Triangulate)` = `0`
- `parsed_geometry_type`: `int enum(Mesh Instances,Static Colliders,Meshes and Static Colliders)` = `2`
- `parsed_collision_mask`: `int` = `4294967295`
- `source_geometry_mode`: `int enum(Root Node Children,Group With Children,Group Explicit)` = `0`
- `source_geometry_group_name`: `String` = `&"navigation_polygon_source_geometry_group"`
- `cell_size`: `float` = `1.0`
- `border_size`: `float` = `0.0`
- `agent_radius`: `float` = `10.0`
- `baking_rect`: `Rect2` = `Rect2(0, 0, 0, 0)`
- `baking_rect_offset`: `Vector2` = `Vector2(0, 0)`

**Enums:**
- `SamplePartitionType`: SAMPLE_PARTITION_CONVEX_PARTITION=0, SAMPLE_PARTITION_TRIANGULATE=1, SAMPLE_PARTITION_MAX=2
- `ParsedGeometryType`: PARSED_GEOMETRY_MESH_INSTANCES=0, PARSED_GEOMETRY_STATIC_COLLIDERS=1, PARSED_GEOMETRY_BOTH=2, PARSED_GEOMETRY_MAX=3
- `SourceGeometryMode`: SOURCE_GEOMETRY_ROOT_NODE_CHILDREN=0, SOURCE_GEOMETRY_GROUPS_WITH_CHILDREN=1, SOURCE_GEOMETRY_GROUPS_EXPLICIT=2, SOURCE_GEOMETRY_MAX=3

## `NavigationRegion2D` : `Node2D` `[instantiable]`

**Properties:**
- `navigation_polygon`: `NavigationPolygon`
- `enabled`: `bool` = `true`
- `use_edge_connections`: `bool` = `true`
- `navigation_layers`: `int` = `1`
- `enter_cost`: `float` = `0.0`
- `travel_cost`: `float` = `1.0`

**Signals:** `navigation_polygon_changed()`, `bake_finished()`

## `NavigationRegion3D` : `Node3D` `[instantiable]`

**Properties:**
- `navigation_mesh`: `NavigationMesh`
- `enabled`: `bool` = `true`
- `use_edge_connections`: `bool` = `true`
- `navigation_layers`: `int` = `1`
- `enter_cost`: `float` = `0.0`
- `travel_cost`: `float` = `1.0`

**Signals:** `navigation_mesh_changed()`, `bake_finished()`


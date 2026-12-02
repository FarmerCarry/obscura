# Daemon Commands: `geom.*`

Namespace `geom` exposes **13** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `geom.sprite_to_polygon` `[mutates_project]`

Extract alpha silhouette from a Sprite2D or Texture2D and create/update a Polygon2D with UVs and vertices.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path containing the Sprite2D or destination scene. |
| `node_path` | `string` | no | Path to source Sprite2D node inside the scene. |
| `texture_path` | `string` | no | Optional standalone Texture2D / image path if no Sprite2D node is referenced. |
| `target_node_path` | `string` | no | Optional existing Polygon2D node path to update in place. |
| `replace_sprite` | `boolean` | no | Replace the Sprite2D node with the new Polygon2D (default false). |
| `output_name` | `string` | no | Optional node name for newly created Polygon2D. |
| `simplification` | `number` | no | Polygon simplification epsilon in pixels (default 2.0). |
| `shrink_pixels` | `integer` | no | Mask shrink iterations in pixels (default 0). |
| `grow_pixels` | `integer` | no | Mask grow iterations in pixels (default 2). |
| `alpha_threshold` | `number` | no | Alpha threshold in [0, 1] for BitMap mask (default 0.1). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `polygon_count`: `integer`, `vertex_count`: `integer`

```json
{"cmd":"geom.sprite_to_polygon","args":{"scene_path":"res://scenes/main.tscn"}}
```

## `geom.sprite_to_mesh` `[mutates_project]`

Triangulate a Sprite2D or Texture2D alpha silhouette into an ArrayMesh on a MeshInstance2D.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | no | Path to source Sprite2D node. |
| `texture_path` | `string` | no | Optional standalone Texture2D / image path. |
| `replace_sprite` | `boolean` | no | Replace Sprite2D with MeshInstance2D (default false). |
| `output_name` | `string` | no | Optional node name for created MeshInstance2D. |
| `output_mesh_path` | `string` | no | Optional res:// path to save generated ArrayMesh resource. |
| `simplification` | `number` | no | Simplification epsilon in pixels (default 2.0). |
| `shrink_pixels` | `integer` | no | Mask shrink pixels (default 0). |
| `grow_pixels` | `integer` | no | Mask grow pixels (default 2). |
| `alpha_threshold` | `number` | no | Alpha threshold in [0, 1] (default 0.1). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `vertex_count`: `integer`, `triangle_count`: `integer`, `mesh_path`: `string`

```json
{"cmd":"geom.sprite_to_mesh","args":{"scene_path":"res://scenes/main.tscn"}}
```

## `geom.sprite_to_collision` `[mutates_project]`

Generate CollisionPolygon2D node(s) from a Sprite2D alpha silhouette.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to source Sprite2D node. |
| `parent_node_path` | `string` | no | Optional parent node path (e.g. StaticBody2D) to attach CollisionPolygon2D children. |
| `create_static_body` | `boolean` | no | Wrap created CollisionPolygon2D nodes inside a new StaticBody2D child (default false). |
| `simplification` | `number` | no | Simplification epsilon in pixels (default 2.0). |
| `shrink_pixels` | `integer` | no | Mask shrink pixels (default 0). |
| `grow_pixels` | `integer` | no | Mask grow pixels (default 2). |
| `alpha_threshold` | `number` | no | Alpha threshold in [0, 1] (default 0.1). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `created_nodes`: `array<string>`, `polygon_count`: `integer`, `total_vertices`: `integer`

```json
{"cmd":"geom.sprite_to_collision","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `geom.sprite_to_occluder` `[mutates_project]`

Generate LightOccluder2D node(s) with OccluderPolygon2D from a Sprite2D alpha silhouette.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to source Sprite2D node. |
| `simplification` | `number` | no | Simplification epsilon in pixels (default 2.0). |
| `shrink_pixels` | `integer` | no | Mask shrink pixels (default 0). |
| `grow_pixels` | `integer` | no | Mask grow pixels (default 2). |
| `alpha_threshold` | `number` | no | Alpha threshold in [0, 1] (default 0.1). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `created_nodes`: `array<string>`, `occluder_count`: `integer`, `total_vertices`: `integer`

```json
{"cmd":"geom.sprite_to_occluder","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `geom.mesh_create_trimesh_collision` `[mutates_project]`

Create StaticBody3D + CollisionShape3D (or sibling CollisionShape3D) with ConcavePolygonShape3D from a MeshInstance3D.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to MeshInstance3D node. |
| `placement` | `string (static_body_child|sibling)` | no | Collision placement mode (default 'static_body_child'). |
| `body_name` | `string` | no | Optional StaticBody3D node name. |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `shape_type`: `string`, `face_count`: `integer`, `created_nodes`: `array<string>`

```json
{"cmd":"geom.mesh_create_trimesh_collision","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `geom.mesh_create_convex_collision` `[mutates_project]`

Create single clean/simplified ConvexPolygonShape3D collision from a MeshInstance3D.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to MeshInstance3D node. |
| `clean` | `boolean` | no | Clean duplicate/interior vertices (default true). |
| `simplify` | `boolean` | no | Simplify convex hull (default false). |
| `placement` | `string (static_body_child|sibling)` | no | Collision placement mode (default 'static_body_child'). |
| `body_name` | `string` | no | Optional StaticBody3D node name. |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `shape_type`: `string`, `point_count`: `integer`, `created_nodes`: `array<string>`

```json
{"cmd":"geom.mesh_create_convex_collision","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `geom.mesh_create_vhacd_collisions` `[mutates_project]`

Decompose a MeshInstance3D into multiple ConvexPolygonShape3D hulls via VHACD.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to MeshInstance3D node. |
| `placement` | `string (static_body_child|sibling)` | no | Collision placement mode (default 'static_body_child'). |
| `body_name` | `string` | no | Optional StaticBody3D node name. |
| `max_convex_hulls` | `integer` | no | Maximum convex hulls (default 32). |
| `max_concavity` | `number` | no | Maximum concavity tolerance (default 0.001). |
| `resolution` | `integer` | no | VHACD voxelization resolution (default 10000). |
| `max_num_vertices_per_convex_hull` | `integer` | no | Max vertices per hull (default 32). |
| `min_volume_per_convex_hull` | `number` | no | Minimum hull volume (default 0.0001). |
| `convex_hull_approximation` | `boolean` | no | Enable convex hull approximation (default true). |
| `mode` | `string (voxel|tetrahedron)` | no | Decomposition mode: voxel or tetrahedron (default 'voxel'). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `hull_count`: `integer`, `created_nodes`: `array<string>`

```json
{"cmd":"geom.mesh_create_vhacd_collisions","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `geom.mesh_unwrap_uv2` `[mutates_project]`

Unwrap UV2 lightmap coordinates on an ArrayMesh (via xatlas) or enable add_uv2 on a PrimitiveMesh.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | Scene res:// path containing the MeshInstance3D (optional if mesh_path is provided). |
| `node_path` | `string` | no | Path to MeshInstance3D node inside scene_path. |
| `mesh_path` | `string` | no | Standalone Mesh resource path to unwrap (optional if scene_path + node_path provided). |
| `output_mesh_path` | `string` | no | Optional res:// path to save the unwrapped ArrayMesh. |
| `texel_size` | `number` | no | Lightmap texel size in meters (default 0.05). |
| `convert_primitive_to_array_mesh` | `boolean` | no | Convert PrimitiveMesh into an xatlas-unwrapped ArrayMesh (default false). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `surface_count`: `integer`, `uv2_vertex_count`: `integer`, `lightmap_size_hint`: `array<integer>`, `mesh_path`: `string`

```json
{"cmd":"geom.mesh_unwrap_uv2","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `geom.mesh_generate_lods` `[mutates_project]`

Generate mesh LOD levels using ImporterMesh::generate_lods (meshoptimizer).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | Scene res:// path containing MeshInstance3D (optional if mesh_path provided). |
| `node_path` | `string` | no | Path to MeshInstance3D node. |
| `mesh_path` | `string` | no | Standalone Mesh resource path. |
| `output_mesh_path` | `string` | no | Optional res:// path to save the resulting ArrayMesh. |
| `normal_merge_angle` | `number` | no | Normal merge angle in degrees (default 60.0). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `surface_count`: `integer`, `lod_counts`: `array<integer>`, `total_lods`: `integer`

```json
{"cmd":"geom.mesh_generate_lods","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `geom.mesh_create_outline` `[mutates_project]`

Create an inverted-hull outline MeshInstance3D child from a MeshInstance3D.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to source MeshInstance3D node. |
| `margin` | `number` | no | Outline extrusion margin (default 0.05). |
| `output_name` | `string` | no | Optional child node name. |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `surface_count`: `integer`, `margin`: `number`

```json
{"cmd":"geom.mesh_create_outline","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `geom.multimesh_populate` `[mutates_project]`

Area-weighted surface scatter of MultiMeshInstance3D instances onto a target MeshInstance3D surface.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to MultiMeshInstance3D node. |
| `surface_node_path` | `string` | yes | Path to target MeshInstance3D surface node. |
| `mesh_node_path` | `string` | no | Optional source MeshInstance3D node path. |
| `mesh_path` | `string` | no | Optional source Mesh resource path. |
| `amount` | `integer` | no | Number of instances to scatter (default 128). |
| `axis` | `string (x|y|z)` | no | Mesh up axis (default 'y'). |
| `tilt_random` | `number` | no | Random tilt in [0, 1] (default 0.0). |
| `rotate_random` | `number` | no | Random rotation in [0, 1] (default 0.0). |
| `scale_random` | `number` | no | Random scale jitter (default 0.0). |
| `scale` | `number` | no | Base instance scale (default 1.0). |
| `seed` | `integer` | no | Optional deterministic RNG seed. |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `instance_count`: `integer`, `surface_face_count`: `integer`, `total_surface_area`: `number`

```json
{"cmd":"geom.multimesh_populate","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName","surface_node_path":"NodeName"}}
```

## `geom.csg_bake_mesh` `[mutates_project]`

Update and bake a CSGShape3D root hierarchy into a static ArrayMesh resource and/or MeshInstance3D.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to root CSGShape3D node. |
| `output_mesh_path` | `string` | no | Optional res:// path to save baked ArrayMesh (.tres/.res). |
| `add_to_scene` | `boolean` | no | Add baked MeshInstance3D to the scene (default true). |
| `output_name` | `string` | no | Node name for created MeshInstance3D (default 'CSGBakedMeshInstance3D'). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `mesh_path`: `string`, `surface_count`: `integer`, `vertex_count`: `integer`

```json
{"cmd":"geom.csg_bake_mesh","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `geom.csg_bake_collision` `[mutates_project]`

Update and bake a CSGShape3D root hierarchy into a ConcavePolygonShape3D and/or CollisionShape3D.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to root CSGShape3D node. |
| `output_shape_path` | `string` | no | Optional res:// path to save baked ConcavePolygonShape3D (.tres/.res). |
| `add_to_scene` | `boolean` | no | Add CollisionShape3D to scene (default true). |
| `create_static_body` | `boolean` | no | Wrap created CollisionShape3D inside a StaticBody3D (default false). |
| `output_name` | `string` | no | Node name for created node (default 'CSGBakedCollisionShape3D'). |
| `save_scene` | `boolean` | no | Persist scene after mutation (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `shape_path`: `string`, `face_count`: `integer`

```json
{"cmd":"geom.csg_bake_collision","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```


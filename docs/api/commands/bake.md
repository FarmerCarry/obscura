# Daemon Commands: `bake.*`

Namespace `bake` exposes **7** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `bake.navigation_mesh_3d` `[mutates_project]`

Parse 3D source geometry and synchronously bake NavigationMesh on a NavigationRegion3D.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to NavigationRegion3D node. |
| `output_path` | `string` | no | Optional external res:// path (.tres/.res) to save baked NavigationMesh. |
| `clear_only` | `boolean` | no | Clear NavigationMesh data instead of baking (default false). |
| `save_scene` | `boolean` | no | Persist scene after baking (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `output_path`: `string`, `vertex_count`: `integer`, `polygon_count`: `integer`

```json
{"cmd":"bake.navigation_mesh_3d","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `bake.navigation_polygon_2d` `[mutates_project]`

Parse 2D source geometry and synchronously bake NavigationPolygon on a NavigationRegion2D.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to NavigationRegion2D node. |
| `output_path` | `string` | no | Optional external res:// path (.tres/.res) to save baked NavigationPolygon. |
| `clear_only` | `boolean` | no | Clear NavigationPolygon data instead of baking (default false). |
| `save_scene` | `boolean` | no | Persist scene after baking (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `output_path`: `string`, `vertex_count`: `integer`, `polygon_count`: `integer`, `outline_count`: `integer`

```json
{"cmd":"bake.navigation_polygon_2d","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `bake.occluder_3d` `[mutates_project]`

Bake scene meshes into an ArrayOccluder3D (.occ) via OccluderInstance3D::bake_scene.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to OccluderInstance3D node. |
| `output_path` | `string` | no | Optional .occ output res:// path (default: <scene_basename>.occ). |
| `from_node_path` | `string` | no | Optional root subtree node path to bake from (default: parent or self). |
| `save_scene` | `boolean` | no | Persist scene after baking (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `output_path`: `string`, `vertex_count`: `integer`, `index_count`: `integer`, `triangle_count`: `integer`

```json
{"cmd":"bake.occluder_3d","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `bake.voxel_gi` `[mutates_project]`

Bake a VoxelGI node and save its VoxelGIData resource (.res).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to VoxelGI node. |
| `output_path` | `string` | no | Optional .res output res:// path for VoxelGIData. |
| `from_node_path` | `string` | no | Optional subtree node path to bake from (default: parent). |
| `save_scene` | `boolean` | no | Persist scene after baking (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `output_path`: `string`, `estimated_cell_size`: `array<integer>`, `octree_bytes`: `integer`, `data_bytes`: `integer`

```json
{"cmd":"bake.voxel_gi","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `bake.lightmap_gi` `[mutates_project, requires_gpu]`

Bake LightmapGI lightmaps using LightmapperRD on windowless offscreen GPU and save .lmbake + atlases.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to LightmapGI node. |
| `output_path` | `string` | no | Optional .lmbake output res:// path (default: <scene_basename>.lmbake). |
| `from_node_path` | `string` | no | Optional subtree root node path to bake from (default: parent or self). |
| `save_scene` | `boolean` | no | Persist scene after baking (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `output_path`: `string`, `user_count`: `integer`, `texture_count`: `integer`, `probe_count`: `integer`

```json
{"cmd":"bake.lightmap_gi","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `bake.particles_sdf_3d` `[mutates_project]`

Bake GPUParticlesCollisionSDF3D signed distance field into an ImageTexture3D (.res/.tres) or .exr.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene res:// path. |
| `node_path` | `string` | yes | Path to GPUParticlesCollisionSDF3D node. |
| `output_path` | `string` | no | Optional output res:// path (.res/.tres for ImageTexture3D or .exr). |
| `save_scene` | `boolean` | no | Persist scene after baking (default true). |

**Returns:** `scene_path`: `string`, `node_path`: `string`, `output_path`: `string`, `width`: `integer`, `height`: `integer`, `depth`: `integer`

```json
{"cmd":"bake.particles_sdf_3d","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `bake.mesh_library` `[mutates_project]`

Convert a 3D scene of MeshInstance3D nodes (plus StaticBody3D collisions and NavigationRegion3D navmeshes) into a saved MeshLibrary .tres/.res.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Source 3D scene res:// path. |
| `output_path` | `string` | yes | Output MeshLibrary res:// path (.tres/.res/.meshlib). |
| `merge` | `boolean` | no | Merge into existing MeshLibrary at output_path if present (default false). |
| `apply_transforms` | `boolean` | no | Bake MeshInstance3D transforms into library item transforms (default false). |

**Returns:** `scene_path`: `string`, `output_path`: `string`, `item_count`: `integer`, `items`: `array<object>`

```json
{"cmd":"bake.mesh_library","args":{"scene_path":"res://scenes/main.tscn","output_path":"res://assets/output.tres"}}
```


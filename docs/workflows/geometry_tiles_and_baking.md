# Workflow: Geometry, TileMaps, GridMaps, Rigging, Baking & Animation (`docs/workflows/geometry_tiles_and_baking.md`)

API references: `docs/api/commands/{geom,tileset,tilemap,gridmap,navpoly,bake,rig,anim}.md`.

## 1. `Sprite2D` Silhouettes & 3D Mesh / CSG Geometry (`geom.*`)

Convert an imported `Sprite2D` alpha silhouette into polygon, mesh, collision, or light occluder nodes inside a scene:
```json
{"cmd": "geom.sprite_to_polygon", "args": {"scene_path": "res://scenes/level2d.tscn", "node_path": "HeroSprite"}}
```
```json
{"cmd": "geom.sprite_to_collision", "args": {"scene_path": "res://scenes/level2d.tscn", "node_path": "HeroSprite"}}
```
Also available: `geom.sprite_to_mesh`, `geom.sprite_to_occluder`.

Generate 3D collisions (trimesh, convex, VHACD), `xatlas` UV2 lightmap unwrapping, LODs, outlines, MultiMesh scatter, and CSG bakes:
```json
{"cmd": "geom.mesh_create_trimesh_collision", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "TerrainMesh"}}
```
```json
{"cmd": "geom.mesh_create_vhacd_collisions", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "ArchMesh", "max_convex_hulls": 4, "resolution": 10000}}
```
```json
{"cmd": "geom.mesh_unwrap_uv2", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "WallMesh", "output_mesh_path": "res://assets/wall_uv2.tres", "texel_size": 0.2, "convert_primitive_to_array_mesh": true}}
```
```json
{"cmd": "geom.multimesh_populate", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "GrassMM", "surface_node_path": "TerrainMesh", "mesh_path": "res://assets/grass_blade.tres", "amount": 64, "seed": 7}}
```
```json
{"cmd": "geom.csg_bake_mesh", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "CSGRoot", "output_mesh_path": "res://assets/csg_baked.tres"}}
```
```json
{"cmd": "geom.csg_bake_collision", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "CSGRoot", "output_shape_path": "res://assets/csg_col.tres"}}
```
Also available: `geom.mesh_create_convex_collision`, `geom.mesh_generate_lods`, `geom.mesh_create_outline`.

## 2. `TileSet` & `TileMapLayer` Terrain Solver (`tileset.*`, `tilemap.*`)

```json
{
  "id": "tiles-setup",
  "atomic": true,
  "ops": [
    {"cmd": "tileset.create", "args": {"path": "res://assets/world_tiles.tres", "tile_size": [32, 32], "physics_layers": 1, "navigation_layers": 1}},
    {"cmd": "tileset.auto_slice_atlas", "args": {"tileset_path": "res://assets/world_tiles.tres", "texture_path": "res://assets/tileset_atlas.png", "source_id": 0, "texture_region_size": [32, 32]}},
    {"cmd": "tileset.prune_empty_tiles", "args": {"tileset_path": "res://assets/world_tiles.tres", "source_id": 0}},
    {
      "cmd": "tileset.configure_terrains",
      "args": {
        "tileset_path": "res://assets/world_tiles.tres",
        "terrain_sets": [{"mode": "match_corners_and_sides", "terrains": [{"name": "Grass", "color": [0.2, 0.8, 0.3, 1.0]}]}],
        "tile_assignments": [
          {"source_id": 0, "atlas_coords": [0, 0], "terrain_set": 0, "terrain": 0, "peering_bits": {"top_side": 0, "bottom_side": 0, "left_side": 0, "right_side": 0}}
        ]
      }
    },
    {"cmd": "tileset.set_tile_physics", "args": {"tileset_path": "res://assets/world_tiles.tres", "source_id": 0, "atlas_coords": [0, 0], "polygons": [[[-16, -16], [16, -16], [16, 16], [-16, 16]]]}}
  ]
}
```
Paint a `TileMapLayer` using auto-tiling terrain solver (`mode: "rect" | "connect" | "path"`):
```json
{"cmd": "tilemap.paint_terrain", "args": {"scene_path": "res://scenes/level2d.tscn", "node_path": "Ground", "mode": "rect", "rect": [0, 0, 8, 4], "terrain_set": 0, "terrain": 0}}
```
Other commands: `tileset.set_tile_navigation`, `tileset.merge_atlases`, `tilemap.set_cells`, `tilemap.fill_rect`, `tilemap.get_cells`, `tilemap.clear`.

## 3. `GridMap` & `MeshLibrary` (`bake.mesh_library`, `gridmap.*`)

Bake a scene of `MeshInstance3D` nodes into a `.meshlib`, assign it to `GridMap.mesh_library`, then populate cells:
```json
{"cmd": "bake.mesh_library", "args": {"scene_path": "res://scenes/blocks.tscn", "output_path": "res://assets/blocks.meshlib"}}
```
```json
{"cmd": "gridmap.fill_box", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "Grid", "from": [0, 0, 0], "to": [4, 0, 4], "item": 0}}
```
Other commands: `gridmap.set_cells`, `gridmap.get_cells`, `gridmap.clear`.

## 4. Navigation, Occlusion & Global Illumination Baking (`bake.*`, `navpoly.*`)

- **3D NavigationMesh:** Place geometry under `NavigationRegion3D` (with `navigation_mesh` resource assigned):
  `{"cmd": "bake.navigation_mesh_3d", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "Nav3D", "output_path": "res://assets/nav3d.tres"}}`
- **2D NavigationPolygon:** Define outlines first, then bake:
  `{"cmd": "navpoly.set_outlines", "args": {"scene_path": "res://scenes/level2d.tscn", "node_path": "Nav2D", "outlines": [[[0, 0], [400, 0], [400, 300], [0, 300]]]}}`
  `{"cmd": "bake.navigation_polygon_2d", "args": {"scene_path": "res://scenes/level2d.tscn", "node_path": "Nav2D"}}`
- **Occluder3D:** `{"cmd": "bake.occluder_3d", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "Occ3D", "output_path": "res://assets/occ.occ"}}`
- **VoxelGI & LightmapGI (requires `--rendering-driver vulkan` or `d3d12`):** Set static meshes to `gi_mode: 1` (STATIC); for `LightmapGI`, unwrap UV2 first via `geom.mesh_unwrap_uv2`:
  `{"cmd": "bake.voxel_gi", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "VGI", "output_path": "res://assets/vgi.res"}}`
  `{"cmd": "bake.lightmap_gi", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "LMGI", "output_path": "res://assets/lmgi.lmbake"}}`
- **GPUParticlesCollisionSDF3D:** `{"cmd": "bake.particles_sdf_3d", "args": {"scene_path": "res://scenes/level3d.tscn", "node_path": "PSDF", "output_path": "res://assets/sdf.exr"}}`

## 5. Rigging & Animation (`rig.*`, `anim.*`)

**Skeleton3D / Skeleton2D:**
```json
{"cmd": "rig.create_physical_skeleton", "args": {"scene_path": "res://scenes/char.tscn", "node_path": "Skel3D"}}
```
```json
{"cmd": "rig.generate_bone_map", "args": {"scene_path": "res://scenes/char.tscn", "node_path": "Skel3D", "output_path": "res://assets/bonemap.tres"}}
```
Also available: `rig.retarget_skeleton`, `rig.pose_to_rest`, `rig.reset_pose`, `rig.export_skeleton_profile`, `rig.skeleton2d_overwrite_rest`.

**AnimationPlayer tracks & keyframes:**
```json
{
  "id": "anim-build",
  "atomic": true,
  "ops": [
    {"cmd": "anim.create_library", "args": {"scene_path": "res://scenes/char.tscn", "node_path": "Anim", "library_name": ""}},
    {"cmd": "anim.create", "args": {"scene_path": "res://scenes/char.tscn", "node_path": "Anim", "animation_name": "slide", "length": 1.0, "loop_mode": "linear"}},
    {"cmd": "anim.add_track", "args": {"scene_path": "res://scenes/char.tscn", "node_path": "Anim", "animation_name": "slide", "type": "value", "path": "Actor:position"}},
    {
      "cmd": "anim.set_keyframes",
      "args": {
        "scene_path": "res://scenes/char.tscn",
        "node_path": "Anim",
        "animation_name": "slide",
        "track_index": 0,
        "value_type": "Vector3",
        "keyframes": [
          {"time": 0.0, "value": [0.0, 0.0, 0.0]},
          {"time": 1.0, "value": [4.0, 0.0, 0.0]}
        ]
      }
    },
    {"cmd": "anim.create_reset", "args": {"scene_path": "res://scenes/char.tscn", "node_path": "Anim"}}
  ]
}
```
Post-processing: `anim.bake_linear`, `anim.optimize`, `anim.cleanup`, `anim.inspect`.

# Runtime ClassDB Reference: 3D Nodes (Node3D / VisualInstance3D) (`3d_nodes`)

3D transforms, meshes, lights, cameras, environments, GI, occluders, CSG, skeletons, and particles. (**95** `API_CORE` classes).
Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.

## Valid Node & Resource Compositions

| Parent / Node | Property or Child | Expected Type |
| :--- | :--- | :--- |
| `MeshInstance3D` | `mesh` | `BoxMesh`, `SphereMesh`, `CapsuleMesh`, `CylinderMesh`, `PlaneMesh`, `ArrayMesh` |
| `MeshInstance3D` | `surface_material_override/0` or `material_override` | `StandardMaterial3D`, `ORMMaterial3D`, `ShaderMaterial` |
| `WorldEnvironment` | `environment` -> `sky` -> `sky_material` | `Environment` -> `Sky` -> `ProceduralSkyMaterial` / `PhysicalSkyMaterial` |
| `Camera3D` | `current = true` | Active 3D camera inside SubViewport/SceneTree |
| `DirectionalLight3D` / `OmniLight3D` / `SpotLight3D` | `shadow_enabled = true` | Lit shadows in Vulkan/D3D12 offscreen capture |
| `CSGCombiner3D` | children `CSGBox3D` / `CSGSphere3D` / `CSGCylinder3D` | `operation`: `0` (Union), `1` (Intersection), `2` (Subtraction) |
| `MultiMeshInstance3D` | `multimesh` | `MultiMesh` (populated via `geom.multimesh_populate`) |
| `LightmapGI` / `VoxelGI` | scene meshes with `gi_mode = 1` (STATIC) + UV2 | Baked via `bake.lightmap_gi` / `bake.voxel_gi` |

## `AimModifier3D` : `BoneConstraint3D` `[instantiable]`

**Properties:**
- `setting_count`: `int` = `0`

## `AnimatedSprite3D` : `SpriteBase3D` `[instantiable]`

**Properties:**
- `sprite_frames`: `SpriteFrames`
- `animation`: `StringName` = `&"default"`
- `autoplay`: `StringName` = `""`
- `frame`: `int` = `0`
- `frame_progress`: `float` = `0.0`
- `speed_scale`: `float` = `1.0`

**Signals:** `sprite_frames_changed()`, `animation_changed()`, `frame_changed()`, `animation_looped()`, `animation_finished()`

## `AreaLight3D` : `Light3D` `[instantiable]`

**Properties:**
- `area_range`: `float` = `5.0`
- `area_attenuation`: `float` = `1.0`
- `area_normalize_energy`: `bool` = `true`
- `area_size`: `Vector2` = `Vector2(1, 1)`
- `area_texture`: `Texture2D,-AnimatedTexture,-AtlasTexture,-CameraTexture,-CanvasTexture,-MeshTexture,-Texture2DRD,-ViewportTexture`

## `BoneAttachment3D` : `Node3D` `[instantiable]`

**Properties:**
- `bone_name`: `StringName` = `""`
- `bone_idx`: `int` = `-1`
- `override_pose`: `bool` = `false`
- `use_external_skeleton`: `bool` = `false`
- `external_skeleton`: `NodePath`

## `BoneConstraint3D` : `SkeletonModifier3D` `[instantiable]`

**Enums:**
- `ReferenceType`: REFERENCE_TYPE_BONE=0, REFERENCE_TYPE_NODE=1

## `BoneSpaceAdjuster3D` : `SkeletonModifier3D` `[instantiable]`

**Properties:**
- `use_bone_skin_scale_for_all_bones`: `bool` = `true`
- `setting_size`: `int`

## `BoneTwistDisperser3D` : `SkeletonModifier3D` `[instantiable]`

**Properties:**
- `mutable_bone_axes`: `bool` = `true`
- `setting_count`: `int` = `0`

**Enums:**
- `DisperseMode`: DISPERSE_MODE_EVEN=0, DISPERSE_MODE_WEIGHTED=1, DISPERSE_MODE_CUSTOM=2

## `CCDIK3D` : `IterateIK3D` `[instantiable]`

## `CPUParticles3D` : `GeometryInstance3D` `[instantiable]`

**Properties:**
- `emitting`: `bool` = `true`
- `amount`: `int` = `8`
- `lifetime`: `float` = `1.0`
- `one_shot`: `bool` = `false`
- `preprocess`: `float` = `0.0`
- `speed_scale`: `float` = `1.0`
- `explosiveness`: `float` = `0.0`
- `randomness`: `float` = `0.0`
- `use_fixed_seed`: `bool` = `false`
- `seed`: `int` = `0`
- `lifetime_randomness`: `float` = `0.0`
- `fixed_fps`: `int` = `0`
- `fract_delta`: `bool` = `true`
- `visibility_aabb`: `AABB` = `AABB(0, 0, 0, 0, 0, 0)`
- `local_coords`: `bool` = `false`
- `draw_order`: `int enum(Index,Lifetime,View Depth)` = `0`
- `mesh`: `QuadMesh,BoxMesh,SphereMesh,CapsuleMesh,CylinderMesh,PrismMesh,TorusMesh,PlaneMesh,TextMesh,RibbonTrailMesh,TubeTrailMesh,PointMesh,ArrayMesh,ImmediateMesh,PlaceholderMesh,Mesh`
- `emission_shape`: `int enum(Point,Sphere,Sphere Surface,Box,Points,Directed Points,Ring)` = `0`
- `emission_sphere_radius`: `float`
- `emission_box_extents`: `Vector3`
- `emission_points`: `PackedVector3Array`
- `emission_normals`: `PackedVector3Array`
- `emission_colors`: `PackedColorArray` = `PackedColorArray()`
- `emission_ring_axis`: `Vector3`
- `emission_ring_height`: `float`
- `emission_ring_radius`: `float`
- `emission_ring_inner_radius`: `float`
- `emission_ring_cone_angle`: `float`
- `particle_flag_align_y`: `bool` = `false`
- `particle_flag_rotate_y`: `bool` = `false`
- `particle_flag_disable_z`: `bool` = `false`
- `direction`: `Vector3` = `Vector3(1, 0, 0)`
- `spread`: `float` = `45.0`
- `flatness`: `float` = `0.0`
- `gravity`: `Vector3` = `Vector3(0, -9.8, 0)`
- `initial_velocity_min`: `float` = `0.0`
- `initial_velocity_max`: `float` = `0.0`
- `angular_velocity_min`: `float` = `0.0`
- `angular_velocity_max`: `float` = `0.0`
- `angular_velocity_curve`: `Curve`
- `orbit_velocity_min`: `float`
- `orbit_velocity_max`: `float`
- `orbit_velocity_curve`: `Curve`
- `linear_accel_min`: `float` = `0.0`
- `linear_accel_max`: `float` = `0.0`
- `linear_accel_curve`: `Curve`
- `radial_accel_min`: `float` = `0.0`
- `radial_accel_max`: `float` = `0.0`
- `radial_accel_curve`: `Curve`
- `tangential_accel_min`: `float` = `0.0`
- `tangential_accel_max`: `float` = `0.0`
- `tangential_accel_curve`: `Curve`
- `damping_min`: `float` = `0.0`
- `damping_max`: `float` = `0.0`
- `damping_curve`: `Curve`
- `angle_min`: `float` = `0.0`
- `angle_max`: `float` = `0.0`
- `angle_curve`: `Curve`
- `scale_amount_min`: `float` = `1.0`
- `scale_amount_max`: `float` = `1.0`
- `scale_amount_curve`: `Curve`
- `split_scale`: `bool` = `false`
- `scale_curve_x`: `Curve`
- `scale_curve_y`: `Curve`
- `scale_curve_z`: `Curve`
- `color`: `Color` = `Color(1, 1, 1, 1)`
- `color_ramp`: `Gradient`
- `color_initial_ramp`: `Gradient`
- `hue_variation_min`: `float` = `0.0`
- `hue_variation_max`: `float` = `0.0`
- `hue_variation_curve`: `Curve`
- `anim_speed_min`: `float` = `0.0`
- `anim_speed_max`: `float` = `0.0`
- `anim_speed_curve`: `Curve`
- `anim_offset_min`: `float` = `0.0`
- `anim_offset_max`: `float` = `0.0`
- `anim_offset_curve`: `Curve`

**Enums:**
- `DrawOrder`: DRAW_ORDER_INDEX=0, DRAW_ORDER_LIFETIME=1, DRAW_ORDER_VIEW_DEPTH=2
- `Parameter`: PARAM_INITIAL_LINEAR_VELOCITY=0, PARAM_ANGULAR_VELOCITY=1, PARAM_ORBIT_VELOCITY=2, PARAM_LINEAR_ACCEL=3, PARAM_RADIAL_ACCEL=4, PARAM_TANGENTIAL_ACCEL=5, PARAM_DAMPING=6, PARAM_ANGLE=7, PARAM_SCALE=8, PARAM_HUE_VARIATION=9, PARAM_ANIM_SPEED=10, PARAM_ANIM_OFFSET=11, PARAM_MAX=12
- `ParticleFlags`: PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY=0, PARTICLE_FLAG_ROTATE_Y=1, PARTICLE_FLAG_DISABLE_Z=2, PARTICLE_FLAG_MAX=3
- `EmissionShape`: EMISSION_SHAPE_POINT=0, EMISSION_SHAPE_SPHERE=1, EMISSION_SHAPE_SPHERE_SURFACE=2, EMISSION_SHAPE_BOX=3, EMISSION_SHAPE_POINTS=4, EMISSION_SHAPE_DIRECTED_POINTS=5, EMISSION_SHAPE_RING=6, EMISSION_SHAPE_MAX=7

**Signals:** `finished()`

## `CSGBox3D` : `CSGPrimitive3D` `[instantiable]`

**Properties:**
- `size`: `Vector3` = `Vector3(1, 1, 1)`
- `material`: `BaseMaterial3D,ShaderMaterial`

## `CSGCombiner3D` : `CSGShape3D` `[instantiable]`

## `CSGCylinder3D` : `CSGPrimitive3D` `[instantiable]`

**Properties:**
- `radius`: `float` = `0.5`
- `height`: `float` = `2.0`
- `sides`: `int` = `8`
- `cone`: `bool` = `false`
- `smooth_faces`: `bool` = `true`
- `material`: `BaseMaterial3D,ShaderMaterial`

## `CSGMesh3D` : `CSGPrimitive3D` `[instantiable]`

**Properties:**
- `mesh`: `Mesh,-PlaneMesh,-PointMesh,-QuadMesh,-RibbonTrailMesh`
- `material`: `BaseMaterial3D,ShaderMaterial`

## `CSGPolygon3D` : `CSGPrimitive3D` `[instantiable]`

**Properties:**
- `polygon`: `PackedVector2Array` = `PackedVector2Array(0, 0, 0, 1, 1, 1, 1, 0)`
- `mode`: `int enum(Depth,Spin,Path)` = `0`
- `depth`: `float` = `1.0`
- `spin_degrees`: `float`
- `spin_sides`: `int`
- `path_node`: `NodePath`
- `path_interval_type`: `int enum(Distance,Subdivide)`
- `path_interval`: `float`
- `path_simplify_angle`: `float`
- `path_rotation`: `int enum(Polygon,Path,PathFollow)`
- `path_rotation_accurate`: `bool`
- `path_local`: `bool`
- `path_continuous_u`: `bool`
- `path_u_distance`: `float`
- `path_joined`: `bool`
- `smooth_faces`: `bool` = `false`
- `material`: `BaseMaterial3D,ShaderMaterial`

**Enums:**
- `Mode`: MODE_DEPTH=0, MODE_SPIN=1, MODE_PATH=2
- `PathRotation`: PATH_ROTATION_POLYGON=0, PATH_ROTATION_PATH=1, PATH_ROTATION_PATH_FOLLOW=2
- `PathIntervalType`: PATH_INTERVAL_DISTANCE=0, PATH_INTERVAL_SUBDIVIDE=1

## `CSGPrimitive3D` : `CSGShape3D` `[abstract/singleton]`

**Properties:**
- `flip_faces`: `bool`

## `CSGShape3D` : `GeometryInstance3D` `[abstract/singleton]`

**Properties:**
- `autosmooth`: `bool`
- `smoothing_angle`: `float`
- `operation`: `int enum(Union,Intersection,Subtraction)`
- `calculate_tangents`: `bool`
- `use_collision`: `bool`
- `collision_layer`: `int`
- `collision_mask`: `int`
- `collision_priority`: `float`

**Enums:**
- `Operation`: OPERATION_UNION=0, OPERATION_INTERSECTION=1, OPERATION_SUBTRACTION=2

## `CSGSphere3D` : `CSGPrimitive3D` `[instantiable]`

**Properties:**
- `radius`: `float` = `0.5`
- `radial_segments`: `int` = `12`
- `rings`: `int` = `6`
- `smooth_faces`: `bool` = `true`
- `material`: `BaseMaterial3D,ShaderMaterial`

## `CSGTorus3D` : `CSGPrimitive3D` `[instantiable]`

**Properties:**
- `inner_radius`: `float` = `0.5`
- `outer_radius`: `float` = `1.0`
- `sides`: `int` = `8`
- `ring_sides`: `int` = `6`
- `smooth_faces`: `bool` = `true`
- `material`: `BaseMaterial3D,ShaderMaterial`

## `Camera3D` : `Node3D` `[instantiable]`

**Properties:**
- `keep_aspect`: `int enum(Keep Width,Keep Height)` = `1`
- `cull_mask`: `int` = `1048575`
- `environment`: `Environment`
- `attributes`: `CameraAttributesPractical,CameraAttributesPhysical`
- `compositor`: `Compositor`
- `h_offset`: `float` = `0.0`
- `v_offset`: `float` = `0.0`
- `doppler_tracking`: `int enum(Disabled,Idle,Physics)` = `0`
- `projection`: `int enum(Perspective,Orthogonal,Frustum)` = `0`
- `current`: `bool` = `false`
- `fov`: `float` = `75.0`
- `size`: `float` = `1.0`
- `frustum_offset`: `Vector2` = `Vector2(0, 0)`
- `near`: `float` = `0.05`
- `far`: `float` = `4000.0`

**Enums:**
- `ProjectionType`: PROJECTION_PERSPECTIVE=0, PROJECTION_ORTHOGONAL=1, PROJECTION_FRUSTUM=2
- `KeepAspect`: KEEP_WIDTH=0, KEEP_HEIGHT=1
- `DopplerTracking`: DOPPLER_TRACKING_DISABLED=0, DOPPLER_TRACKING_IDLE_STEP=1, DOPPLER_TRACKING_PHYSICS_STEP=2

## `ChainIK3D` : `IKModifier3D` `[abstract/singleton]`

## `ConvertTransformModifier3D` : `BoneConstraint3D` `[instantiable]`

**Properties:**
- `setting_count`: `int` = `0`

**Enums:**
- `TransformMode`: TRANSFORM_MODE_POSITION=0, TRANSFORM_MODE_ROTATION=1, TRANSFORM_MODE_SCALE=2

## `CopyTransformModifier3D` : `BoneConstraint3D` `[instantiable]`

**Properties:**
- `setting_count`: `int` = `0`

**Enums:**
- `TransformFlag`: TRANSFORM_FLAG_POSITION=1, TRANSFORM_FLAG_ROTATION=2, TRANSFORM_FLAG_SCALE=4, TRANSFORM_FLAG_ALL=7
- `AxisFlag`: AXIS_FLAG_X=1, AXIS_FLAG_Y=2, AXIS_FLAG_Z=4, AXIS_FLAG_ALL=7

## `Decal` : `VisualInstance3D` `[instantiable]`

**Properties:**
- `size`: `Vector3` = `Vector3(2, 2, 2)`
- `texture_albedo`: `Texture2D,-AnimatedTexture,-AtlasTexture,-CameraTexture,-CanvasTexture,-MeshTexture,-Texture2DRD,-ViewportTexture,-StreamedTexture2D`
- `texture_normal`: `Texture2D,-AnimatedTexture,-AtlasTexture,-CameraTexture,-CanvasTexture,-MeshTexture,-Texture2DRD,-ViewportTexture,-StreamedTexture2D`
- `texture_orm`: `Texture2D,-AnimatedTexture,-AtlasTexture,-CameraTexture,-CanvasTexture,-MeshTexture,-Texture2DRD,-ViewportTexture,-StreamedTexture2D`
- `texture_emission`: `Texture2D,-AnimatedTexture,-AtlasTexture,-CameraTexture,-CanvasTexture,-MeshTexture,-Texture2DRD,-ViewportTexture,-StreamedTexture2D`
- `emission_energy`: `float` = `1.0`
- `modulate`: `Color` = `Color(1, 1, 1, 1)`
- `albedo_mix`: `float` = `1.0`
- `normal_fade`: `float` = `0.0`
- `upper_fade`: `float` = `0.3`
- `lower_fade`: `float` = `0.3`
- `distance_fade_enabled`: `bool` = `false`
- `distance_fade_begin`: `float` = `40.0`
- `distance_fade_length`: `float` = `10.0`
- `cull_mask`: `int` = `1048575`

**Enums:**
- `DecalTexture`: TEXTURE_ALBEDO=0, TEXTURE_NORMAL=1, TEXTURE_ORM=2, TEXTURE_EMISSION=3, TEXTURE_MAX=4

## `DirectionalLight3D` : `Light3D` `[instantiable]`

**Properties:**
- `sky_mode`: `int enum(Light and Sky,Light Only,Sky Only)` = `0`
- `directional_shadow_mode`: `int enum(Orthogonal (Fast),PSSM 2 Splits (Average),PSSM 4 Splits (Slow))` = `2`
- `directional_shadow_split_1`: `float` = `0.1`
- `directional_shadow_split_2`: `float` = `0.2`
- `directional_shadow_split_3`: `float` = `0.5`
- `directional_shadow_blend_splits`: `bool` = `false`
- `directional_shadow_fade_start`: `float` = `0.8`
- `directional_shadow_max_distance`: `float` = `100.0`
- `directional_shadow_pancake_size`: `float` = `20.0`

**Enums:**
- `ShadowMode`: SHADOW_ORTHOGONAL=0, SHADOW_PARALLEL_2_SPLITS=1, SHADOW_PARALLEL_4_SPLITS=2
- `SkyMode`: SKY_MODE_LIGHT_AND_SKY=0, SKY_MODE_LIGHT_ONLY=1, SKY_MODE_SKY_ONLY=2

## `FABRIK3D` : `IterateIK3D` `[instantiable]`

## `FogVolume` : `VisualInstance3D` `[instantiable]`

**Properties:**
- `size`: `Vector3` = `Vector3(2, 2, 2)`
- `shape`: `int enum(Ellipsoid (Local),Cone (Local),Cylinder (Local),Box (Local),World (Global))` = `3`
- `material`: `FogMaterial,ShaderMaterial`

## `GPUParticles3D` : `GeometryInstance3D` `[instantiable]`

**Properties:**
- `emitting`: `bool` = `true`
- `amount`: `int` = `8`
- `amount_ratio`: `float` = `1.0`
- `sub_emitter`: `NodePath` = `NodePath("")`
- `lifetime`: `float` = `1.0`
- `interp_to_end`: `float` = `0.0`
- `one_shot`: `bool` = `false`
- `preprocess`: `float` = `0.0`
- `speed_scale`: `float` = `1.0`
- `explosiveness`: `float` = `0.0`
- `randomness`: `float` = `0.0`
- `use_fixed_seed`: `bool` = `false`
- `seed`: `int` = `0`
- `fixed_fps`: `int` = `30`
- `interpolate`: `bool` = `true`
- `fract_delta`: `bool` = `true`
- `collision_base_size`: `float` = `0.01`
- `visibility_aabb`: `AABB` = `AABB(-4, -4, -4, 8, 8, 8)`
- `local_coords`: `bool` = `false`
- `draw_order`: `int enum(Index,Lifetime,Reverse Lifetime,View Depth)` = `0`
- `transform_align`: `int enum(Disabled,Billboard,Align to Velocity,Trails,Local Billboard)` = `0`
- `transform_align_axis`: `int enum(X,Y)`
- `transform_align_channel_filter`: `int enum(Disabled,X,Y,Z,W)`
- `trail_enabled`: `bool` = `false`
- `trail_lifetime`: `float` = `0.3`
- `process_material`: `ParticleProcessMaterial,ShaderMaterial`
- `draw_passes`: `int` = `1`
- `draw_pass_1`: `QuadMesh,BoxMesh,SphereMesh,CapsuleMesh,CylinderMesh,PrismMesh,TorusMesh,PlaneMesh,TextMesh,RibbonTrailMesh,TubeTrailMesh,PointMesh,ArrayMesh,ImmediateMesh,PlaceholderMesh,Mesh`
- `draw_pass_2`: `QuadMesh,BoxMesh,SphereMesh,CapsuleMesh,CylinderMesh,PrismMesh,TorusMesh,PlaneMesh,TextMesh,RibbonTrailMesh,TubeTrailMesh,PointMesh,ArrayMesh,ImmediateMesh,PlaceholderMesh,Mesh`
- `draw_pass_3`: `QuadMesh,BoxMesh,SphereMesh,CapsuleMesh,CylinderMesh,PrismMesh,TorusMesh,PlaneMesh,TextMesh,RibbonTrailMesh,TubeTrailMesh,PointMesh,ArrayMesh,ImmediateMesh,PlaceholderMesh,Mesh`
- `draw_pass_4`: `QuadMesh,BoxMesh,SphereMesh,CapsuleMesh,CylinderMesh,PrismMesh,TorusMesh,PlaneMesh,TextMesh,RibbonTrailMesh,TubeTrailMesh,PointMesh,ArrayMesh,ImmediateMesh,PlaceholderMesh,Mesh`
- `draw_skin`: `Skin`

**Enums:**
- `DrawOrder`: DRAW_ORDER_INDEX=0, DRAW_ORDER_LIFETIME=1, DRAW_ORDER_REVERSE_LIFETIME=2, DRAW_ORDER_VIEW_DEPTH=3
- `EmitFlags`: EMIT_FLAG_POSITION=1, EMIT_FLAG_ROTATION_SCALE=2, EMIT_FLAG_VELOCITY=4, EMIT_FLAG_COLOR=8, EMIT_FLAG_CUSTOM=16
- `TransformAlign`: TRANSFORM_ALIGN_DISABLED=0, TRANSFORM_ALIGN_Z_BILLBOARD=1, TRANSFORM_ALIGN_Y_TO_VELOCITY=2, TRANSFORM_ALIGN_Z_BILLBOARD_Y_TO_VELOCITY=3, TRANSFORM_ALIGN_LOCAL_BILLBOARD=4

**Signals:** `finished()`

## `GPUParticlesAttractor3D` : `VisualInstance3D` `[abstract/singleton]`

**Properties:**
- `strength`: `float`
- `attenuation`: `float`
- `directionality`: `float`
- `cull_mask`: `int`

## `GPUParticlesAttractorBox3D` : `GPUParticlesAttractor3D` `[instantiable]`

**Properties:**
- `size`: `Vector3` = `Vector3(2, 2, 2)`

## `GPUParticlesAttractorSphere3D` : `GPUParticlesAttractor3D` `[instantiable]`

**Properties:**
- `radius`: `float` = `1.0`

## `GPUParticlesAttractorVectorField3D` : `GPUParticlesAttractor3D` `[instantiable]`

**Properties:**
- `size`: `Vector3` = `Vector3(2, 2, 2)`
- `texture`: `Texture3D`

## `GPUParticlesCollision3D` : `VisualInstance3D` `[abstract/singleton]`

**Properties:**
- `cull_mask`: `int`

## `GPUParticlesCollisionBox3D` : `GPUParticlesCollision3D` `[instantiable]`

**Properties:**
- `size`: `Vector3` = `Vector3(2, 2, 2)`

## `GPUParticlesCollisionHeightField3D` : `GPUParticlesCollision3D` `[instantiable]`

**Properties:**
- `size`: `Vector3` = `Vector3(2, 2, 2)`
- `resolution`: `int enum(256 (Fastest),512 (Fast),1024 (Average),2048 (Slow),4096 (Slower),8192 (Slowest))` = `2`
- `update_mode`: `int enum(When Moved (Fast),Always (Slow))` = `0`
- `follow_camera_enabled`: `bool` = `false`
- `heightfield_mask`: `int` = `1048575`

**Enums:**
- `Resolution`: RESOLUTION_256=0, RESOLUTION_512=1, RESOLUTION_1024=2, RESOLUTION_2048=3, RESOLUTION_4096=4, RESOLUTION_8192=5, RESOLUTION_MAX=6
- `UpdateMode`: UPDATE_MODE_WHEN_MOVED=0, UPDATE_MODE_ALWAYS=1

## `GPUParticlesCollisionSDF3D` : `GPUParticlesCollision3D` `[instantiable]`

**Properties:**
- `size`: `Vector3` = `Vector3(2, 2, 2)`
- `resolution`: `int enum(16,32,64,128,256,512)` = `2`
- `thickness`: `float` = `1.0`
- `bake_mask`: `int` = `4294967295`
- `texture`: `Texture3D`

**Enums:**
- `Resolution`: RESOLUTION_16=0, RESOLUTION_32=1, RESOLUTION_64=2, RESOLUTION_128=3, RESOLUTION_256=4, RESOLUTION_512=5, RESOLUTION_MAX=6

## `GPUParticlesCollisionSphere3D` : `GPUParticlesCollision3D` `[instantiable]`

**Properties:**
- `radius`: `float` = `1.0`

## `GeometryInstance3D` : `VisualInstance3D` `[instantiable]`

**Properties:**
- `material_override`: `BaseMaterial3D,ShaderMaterial`
- `material_overlay`: `BaseMaterial3D,ShaderMaterial`
- `transparency`: `float`
- `cast_shadow`: `int enum(Off,On,Double-Sided,Shadows Only)`
- `extra_cull_margin`: `float`
- `custom_aabb`: `AABB`
- `lod_bias`: `float`
- `ignore_occlusion_culling`: `bool`
- `gi_mode`: `int enum(Disabled,Static,Dynamic)`
- `gi_lightmap_texel_scale`: `float`
- `visibility_range_begin`: `float`
- `visibility_range_begin_margin`: `float`
- `visibility_range_end`: `float`
- `visibility_range_end_margin`: `float`
- `visibility_range_fade_mode`: `int enum(Disabled,Self,Dependencies)`

**Enums:**
- `ShadowCastingSetting`: SHADOW_CASTING_SETTING_OFF=0, SHADOW_CASTING_SETTING_ON=1, SHADOW_CASTING_SETTING_DOUBLE_SIDED=2, SHADOW_CASTING_SETTING_SHADOWS_ONLY=3
- `GIMode`: GI_MODE_DISABLED=0, GI_MODE_STATIC=1, GI_MODE_DYNAMIC=2
- `LightmapScale`: LIGHTMAP_SCALE_1X=0, LIGHTMAP_SCALE_2X=1, LIGHTMAP_SCALE_4X=2, LIGHTMAP_SCALE_8X=3, LIGHTMAP_SCALE_MAX=4
- `VisibilityRangeFadeMode`: VISIBILITY_RANGE_FADE_DISABLED=0, VISIBILITY_RANGE_FADE_SELF=1, VISIBILITY_RANGE_FADE_DEPENDENCIES=2

## `IKModifier3D` : `SkeletonModifier3D` `[abstract/singleton]`

**Properties:**
- `mutable_bone_axes`: `bool`

## `ImporterMeshInstance3D` : `Node3D` `[instantiable]`

**Properties:**
- `mesh`: `ImporterMesh`
- `skin`: `Skin`
- `skeleton_path`: `NodePath` = `NodePath("")`
- `layer_mask`: `int` = `1`
- `cast_shadow`: `int enum(Off,On,Double-Sided,Shadows Only)` = `1`
- `visibility_range_begin`: `float` = `0.0`
- `visibility_range_begin_margin`: `float` = `0.0`
- `visibility_range_end`: `float` = `0.0`
- `visibility_range_end_margin`: `float` = `0.0`
- `visibility_range_fade_mode`: `int enum(Disabled,Self,Dependencies)` = `0`

## `IterateIK3D` : `ChainIK3D` `[abstract/singleton]`

**Properties:**
- `max_iterations`: `int`
- `min_distance`: `float`
- `angular_delta_limit`: `float`
- `deterministic`: `bool`
- `setting_count`: `int`

## `JacobianIK3D` : `IterateIK3D` `[instantiable]`

## `Label3D` : `GeometryInstance3D` `[instantiable]`

**Properties:**
- `pixel_size`: `float` = `0.005`
- `offset`: `Vector2` = `Vector2(0, 0)`
- `billboard`: `int enum(Disabled,Enabled,Y-Billboard)` = `0`
- `shaded`: `bool` = `false`
- `double_sided`: `bool` = `true`
- `no_depth_test`: `bool` = `false`
- `fixed_size`: `bool` = `false`
- `alpha_cut`: `int enum(Disabled,Discard,Opaque Pre-Pass,Alpha Hash)` = `0`
- `alpha_scissor_threshold`: `float` = `0.5`
- `alpha_hash_scale`: `float` = `1.0`
- `alpha_antialiasing_mode`: `int enum(Disabled,Alpha Edge Blend,Alpha Edge Clip)` = `0`
- `alpha_antialiasing_edge`: `float` = `0.0`
- `texture_filter`: `int enum(Nearest,Linear,Nearest Mipmap,Linear Mipmap,Nearest Mipmap Anisotropic,Linear Mipmap Anisotropic)` = `3`
- `render_priority`: `int` = `0`
- `outline_render_priority`: `int` = `-1`
- `modulate`: `Color` = `Color(1, 1, 1, 1)`
- `outline_modulate`: `Color` = `Color(0, 0, 0, 1)`
- `text`: `String` = `""`
- `font`: `Font`
- `font_size`: `int` = `32`
- `outline_size`: `int` = `12`
- `horizontal_alignment`: `int enum(Left,Center,Right,Fill)` = `1`
- `vertical_alignment`: `int enum(Top,Center,Bottom)` = `1`
- `uppercase`: `bool` = `false`
- `line_spacing`: `float` = `0.0`
- `autowrap_mode`: `int enum(Off,Arbitrary,Word,Word (Smart))` = `0`
- `autowrap_trim_flags`: `int flags(Trim Spaces After Break:64,Trim Spaces Before Break:128)` = `192`
- `justification_flags`: `int flags(Kashida Justification:1,Word Justification:2,Justify Only After Last Tab:8,Skip Last Line:32,Skip Last Line With Visible Characters:64,Do Not Skip Single Line:128)` = `163`
- `width`: `float` = `500.0`
- `text_direction`: `int enum(Auto,Left-to-Right,Right-to-Left)` = `0`
- `language`: `String` = `""`
- `structured_text_bidi_override`: `int enum(Default,URI,File,Email,List,None,Custom)` = `0`
- `structured_text_bidi_override_options`: `Array` = `[]`

**Enums:**
- `DrawFlags`: FLAG_SHADED=0, FLAG_DOUBLE_SIDED=1, FLAG_DISABLE_DEPTH_TEST=2, FLAG_FIXED_SIZE=3, FLAG_MAX=4
- `AlphaCutMode`: ALPHA_CUT_DISABLED=0, ALPHA_CUT_DISCARD=1, ALPHA_CUT_OPAQUE_PREPASS=2, ALPHA_CUT_HASH=3

## `Light3D` : `VisualInstance3D` `[abstract/singleton]`

**Properties:**
- `light_intensity_lumens`: `float`
- `light_intensity_lux`: `float`
- `light_temperature`: `float`
- `light_color`: `Color`
- `light_energy`: `float`
- `light_indirect_energy`: `float`
- `light_volumetric_fog_energy`: `float`
- `light_projector`: `Texture2D,-AnimatedTexture,-AtlasTexture,-CameraTexture,-CanvasTexture,-MeshTexture,-Texture2DRD,-ViewportTexture`
- `light_size`: `float`
- `light_angular_distance`: `float`
- `light_negative`: `bool`
- `light_specular`: `float`
- `light_bake_mode`: `int enum(Disabled,Static,Dynamic)`
- `light_cull_mask`: `int`
- `shadow_enabled`: `bool`
- `shadow_bias`: `float`
- `shadow_normal_bias`: `float`
- `shadow_reverse_cull_face`: `bool`
- `shadow_transmittance_bias`: `float`
- `shadow_opacity`: `float`
- `shadow_blur`: `float`
- `shadow_caster_mask`: `int`
- `shadow_contact_shadows_allow`: `bool`
- `shadow_contact_shadows_blur`: `float`
- `distance_fade_enabled`: `bool`
- `distance_fade_begin`: `float`
- `distance_fade_shadow`: `float`
- `distance_fade_length`: `float`
- `editor_only`: `bool`

**Enums:**
- `Param`: PARAM_ENERGY=0, PARAM_INDIRECT_ENERGY=1, PARAM_VOLUMETRIC_FOG_ENERGY=2, PARAM_SPECULAR=3, PARAM_RANGE=4, PARAM_SIZE=5, PARAM_ATTENUATION=6, PARAM_SPOT_ANGLE=7, PARAM_SPOT_ATTENUATION=8, PARAM_SHADOW_MAX_DISTANCE=9, PARAM_SHADOW_SPLIT_1_OFFSET=10, PARAM_SHADOW_SPLIT_2_OFFSET=11, PARAM_SHADOW_SPLIT_3_OFFSET=12, PARAM_SHADOW_FADE_START=13, PARAM_SHADOW_NORMAL_BIAS=14, PARAM_SHADOW_BIAS=15, PARAM_SHADOW_PANCAKE_SIZE=16, PARAM_SHADOW_OPACITY=17, PARAM_SHADOW_BLUR=18, PARAM_TRANSMITTANCE_BIAS=19, PARAM_INTENSITY=20, PARAM_CONTACT_SHADOW_BLUR=21, PARAM_MAX=22
- `BakeMode`: BAKE_DISABLED=0, BAKE_STATIC=1, BAKE_DYNAMIC=2

## `LightmapGI` : `VisualInstance3D` `[instantiable]`

**Properties:**
- `quality`: `int enum(Low,Medium,High,Ultra)` = `1`
- `supersampling`: `bool` = `false`
- `supersampling_factor`: `float` = `2.0`
- `bounces`: `int` = `3`
- `bounce_indirect_energy`: `float` = `1.0`
- `directional`: `bool` = `false`
- `specular_intensity`: `float` = `0.0`
- `shadowmask_mode`: `int enum(None,Replace,Overlay)` = `0`
- `use_texture_for_bounces`: `bool` = `true`
- `interior`: `bool` = `false`
- `use_denoiser`: `bool` = `true`
- `denoiser_strength`: `float` = `0.1`
- `denoiser_range`: `int` = `10`
- `bias`: `float` = `0.0005`
- `texel_scale`: `float` = `1.0`
- `max_texture_size`: `int` = `16384`
- `environment_mode`: `int enum(Disabled,Scene,Custom Sky,Custom Color)` = `1`
- `environment_custom_sky`: `Sky`
- `environment_custom_color`: `Color` = `Color(1, 1, 1, 1)`
- `environment_custom_energy`: `float` = `1.0`
- `camera_attributes`: `CameraAttributesPractical,CameraAttributesPhysical`
- `generate_probes_subdiv`: `int enum(Disabled,4,8,16,32)` = `2`
- `light_data`: `LightmapGIData`

**Enums:**
- `BakeQuality`: BAKE_QUALITY_LOW=0, BAKE_QUALITY_MEDIUM=1, BAKE_QUALITY_HIGH=2, BAKE_QUALITY_ULTRA=3
- `GenerateProbes`: GENERATE_PROBES_DISABLED=0, GENERATE_PROBES_SUBDIV_4=1, GENERATE_PROBES_SUBDIV_8=2, GENERATE_PROBES_SUBDIV_16=3, GENERATE_PROBES_SUBDIV_32=4
- `BakeError`: BAKE_ERROR_OK=0, BAKE_ERROR_NO_SCENE_ROOT=1, BAKE_ERROR_FOREIGN_DATA=2, BAKE_ERROR_NO_LIGHTMAPPER=3, BAKE_ERROR_NO_SAVE_PATH=4, BAKE_ERROR_NO_MESHES=5, BAKE_ERROR_MESHES_INVALID=6, BAKE_ERROR_CANT_CREATE_IMAGE=7, BAKE_ERROR_USER_ABORTED=8, BAKE_ERROR_TEXTURE_SIZE_TOO_SMALL=9, BAKE_ERROR_LIGHTMAP_TOO_SMALL=10, BAKE_ERROR_ATLAS_TOO_SMALL=11, BAKE_ERROR_TEXTURE_EXCEEDS_DEVICE_LIMIT=12
- `EnvironmentMode`: ENVIRONMENT_MODE_DISABLED=0, ENVIRONMENT_MODE_SCENE=1, ENVIRONMENT_MODE_CUSTOM_SKY=2, ENVIRONMENT_MODE_CUSTOM_COLOR=3

## `LightmapProbe` : `Node3D` `[instantiable]`

## `LimitAngularVelocityModifier3D` : `SkeletonModifier3D` `[instantiable]`

**Properties:**
- `max_angular_velocity`: `float` = `6.2831855`
- `exclude`: `bool` = `false`
- `chain_count`: `int` = `0`
- `joint_count`: `int` = `0`

## `LineBase3D` : `GeometryInstance3D` `[abstract/singleton]`

**Enums:**
- `MeshAlignment`: MESH_ALIGNMENT_LOCAL=0, MESH_ALIGNMENT_BILLBOARD=1, MESH_ALIGNMENT_MAX=2
- `TilingMode`: TILING_MODE_STRETCH=0, TILING_MODE_TILE=1, TILING_MAX=2
- `MaterialMode`: MATERIAL_MODE_MIX=0, MATERIAL_MODE_ADD=1, MATERIAL_MODE_CUSTOM=2, MATERIAL_MODE_MAX=3

## `LookAtModifier3D` : `SkeletonModifier3D` `[instantiable]`

**Properties:**
- `target_node`: `NodePath` = `NodePath("")`
- `bone_name`: `String` = `""`
- `bone`: `int` = `-1`
- `forward_axis`: `int enum(+X,-X,+Y,-Y,+Z,-Z)` = `4`
- `primary_rotation_axis`: `int enum(X,Y,Z)` = `1`
- `use_secondary_rotation`: `bool` = `true`
- `relative`: `bool` = `false`
- `origin_from`: `int enum(Self,SpecificBone,ExternalNode)` = `0`
- `origin_bone_name`: `String`
- `origin_bone`: `int`
- `origin_external_node`: `NodePath`
- `origin_offset`: `Vector3` = `Vector3(0, 0, 0)`
- `origin_safe_margin`: `float` = `0.1`
- `duration`: `float` = `0.0`
- `transition_type`: `int enum(Linear,Sine,Quint,Quart,Quad,Expo,Elastic,Cubic,Circ,Bounce,Back,Spring)` = `0`
- `ease_type`: `int enum(In,Out,InOut,OutIn)` = `0`
- `use_angle_limitation`: `bool` = `false`
- `use_rest_for_limitation`: `bool`
- `symmetry_limitation`: `bool`
- `primary_limit_angle`: `float`
- `primary_damp_threshold`: `float`
- `primary_positive_limit_angle`: `float`
- `primary_positive_damp_threshold`: `float`
- `primary_negative_limit_angle`: `float`
- `primary_negative_damp_threshold`: `float`
- `secondary_limit_angle`: `float`
- `secondary_damp_threshold`: `float`
- `secondary_positive_limit_angle`: `float`
- `secondary_positive_damp_threshold`: `float`
- `secondary_negative_limit_angle`: `float`
- `secondary_negative_damp_threshold`: `float`

**Enums:**
- `OriginFrom`: ORIGIN_FROM_SELF=0, ORIGIN_FROM_SPECIFIC_BONE=1, ORIGIN_FROM_EXTERNAL_NODE=2

## `Marker3D` : `Node3D` `[instantiable]`

**Properties:**
- `gizmo_extents`: `float` = `0.25`

## `MeshInstance3D` : `GeometryInstance3D` `[instantiable]`

**Properties:**
- `mesh`: `BoxMesh,SphereMesh,CapsuleMesh,CylinderMesh,PrismMesh,TorusMesh,PlaneMesh,QuadMesh,TextMesh,RibbonTrailMesh,TubeTrailMesh,PointMesh,ArrayMesh,ImmediateMesh,PlaceholderMesh,Mesh`
- `skin`: `Skin`
- `skeleton`: `NodePath` = `NodePath("")`

## `ModifierBoneTarget3D` : `SkeletonModifier3D` `[instantiable]`

**Properties:**
- `bone_name`: `String` = `""`
- `bone`: `int` = `-1`

## `MultiMeshInstance3D` : `GeometryInstance3D` `[instantiable]`

**Properties:**
- `multimesh`: `MultiMesh`

## `Node3D` : `Node` `[instantiable]`

**Properties:**
- `transform`: `Transform3D` = `Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)`
- `position`: `Vector3` = `Vector3(0, 0, 0)`
- `rotation`: `Vector3` = `Vector3(0, 0, 0)`
- `quaternion`: `Quaternion`
- `basis`: `Basis`
- `scale`: `Vector3` = `Vector3(1, 1, 1)`
- `rotation_edit_mode`: `int enum(Euler,Quaternion,Basis)` = `0`
- `rotation_order`: `int enum(XYZ,XZY,YXZ,YZX,ZXY,ZYX)` = `2`
- `top_level`: `bool` = `false`
- `visible`: `bool` = `true`
- `visibility_parent`: `NodePath` = `NodePath("")`

**Enums:**
- `RotationEditMode`: ROTATION_EDIT_MODE_EULER=0, ROTATION_EDIT_MODE_QUATERNION=1, ROTATION_EDIT_MODE_BASIS=2

**Signals:** `visibility_changed()`

## `OccluderInstance3D` : `VisualInstance3D` `[instantiable]`

**Properties:**
- `occluder`: `Occluder3D`
- `bake_mask`: `int` = `4294967295`
- `bake_simplification_distance`: `float` = `0.1`

## `OmniLight3D` : `Light3D` `[instantiable]`

**Properties:**
- `omni_range`: `float` = `5.0`
- `omni_attenuation`: `float` = `1.0`
- `omni_shadow_mode`: `int enum(Dual Paraboloid,Cube)` = `1`

**Enums:**
- `ShadowMode`: SHADOW_DUAL_PARABOLOID=0, SHADOW_CUBE=1

## `OpenXRCompositionLayer` : `Node3D` `[abstract/singleton]`

**Properties:**
- `layer_viewport`: `SubViewport`
- `use_android_surface`: `bool`
- `protected_content`: `bool`
- `android_surface_size`: `Vector2i`
- `sort_order`: `int`
- `alpha_blend`: `bool`
- `enable_hole_punch`: `bool`
- `eye_visibility`: `int enum(Both,Left,Right)`
- `swapchain_state_min_filter`: `int enum(Nearest,Linear,Cubic)`
- `swapchain_state_mag_filter`: `int enum(Nearest,Linear,Cubic)`
- `swapchain_state_mipmap_mode`: `int enum(Disabled,Nearest,Linear)`
- `swapchain_state_horizontal_wrap`: `int enum(Clamp to Border,Clamp to Edge,Repeat,Mirrored Repeat,Mirror Clamp to Edge)`
- `swapchain_state_vertical_wrap`: `int enum(Clamp to Border,Clamp to Edge,Repeat,Mirrored Repeat,Mirror Clamp to Edge)`
- `swapchain_state_red_swizzle`: `int enum(Red,Green,Blue,Alpha,Zero,One)`
- `swapchain_state_green_swizzle`: `int enum(Red,Green,Blue,Alpha,Zero,One)`
- `swapchain_state_blue_swizzle`: `int enum(Red,Green,Blue,Alpha,Zero,One)`
- `swapchain_state_alpha_swizzle`: `int enum(Red,Green,Blue,Alpha,Zero,One)`
- `swapchain_state_max_anisotropy`: `float`
- `swapchain_state_border_color`: `Color`

**Enums:**
- `Filter`: FILTER_NEAREST=0, FILTER_LINEAR=1, FILTER_CUBIC=2
- `MipmapMode`: MIPMAP_MODE_DISABLED=0, MIPMAP_MODE_NEAREST=1, MIPMAP_MODE_LINEAR=2
- `Wrap`: WRAP_CLAMP_TO_BORDER=0, WRAP_CLAMP_TO_EDGE=1, WRAP_REPEAT=2, WRAP_MIRRORED_REPEAT=3, WRAP_MIRROR_CLAMP_TO_EDGE=4
- `Swizzle`: SWIZZLE_RED=0, SWIZZLE_GREEN=1, SWIZZLE_BLUE=2, SWIZZLE_ALPHA=3, SWIZZLE_ZERO=4, SWIZZLE_ONE=5
- `EyeVisibility`: EYE_VISIBILITY_BOTH=0, EYE_VISIBILITY_LEFT=1, EYE_VISIBILITY_RIGHT=2

## `OpenXRCompositionLayerCylinder` : `OpenXRCompositionLayer` `[instantiable]`

**Properties:**
- `radius`: `float`
- `aspect_ratio`: `float`
- `central_angle`: `float`
- `fallback_segments`: `int`

## `OpenXRCompositionLayerEquirect` : `OpenXRCompositionLayer` `[instantiable]`

**Properties:**
- `radius`: `float`
- `central_horizontal_angle`: `float`
- `upper_vertical_angle`: `float`
- `lower_vertical_angle`: `float`
- `fallback_segments`: `int`

## `OpenXRCompositionLayerQuad` : `OpenXRCompositionLayer` `[instantiable]`

**Properties:**
- `quad_size`: `Vector2`

## `OpenXRHand` : `Node3D` `[instantiable]`

**Properties:**
- `hand`: `int enum(Left,Right)`
- `motion_range`: `int enum(Unobstructed,Conform to controller)`
- `hand_skeleton`: `NodePath`
- `skeleton_rig`: `int enum(OpenXR,Humanoid)`
- `bone_update`: `int enum(Full,Rotation Only)`

**Enums:**
- `Hands`: HAND_LEFT=0, HAND_RIGHT=1, HAND_MAX=2
- `MotionRange`: MOTION_RANGE_UNOBSTRUCTED=0, MOTION_RANGE_CONFORM_TO_CONTROLLER=1, MOTION_RANGE_MAX=2
- `SkeletonRig`: SKELETON_RIG_OPENXR=0, SKELETON_RIG_HUMANOID=1, SKELETON_RIG_MAX=2
- `BoneUpdate`: BONE_UPDATE_FULL=0, BONE_UPDATE_ROTATION_ONLY=1, BONE_UPDATE_MAX=2

## `OpenXRRenderModel` : `Node3D` `[instantiable]`

**Properties:**
- `render_model`: `RID`

**Signals:** `render_model_top_level_path_changed()`

## `OpenXRRenderModelManager` : `Node3D` `[instantiable]`

**Properties:**
- `tracker`: `int enum(Any,None set,Left Hand,Right Hand)`
- `make_local_to_pose`: `String`

**Enums:**
- `RenderModelTracker`: RENDER_MODEL_TRACKER_ANY=0, RENDER_MODEL_TRACKER_NONE_SET=1, RENDER_MODEL_TRACKER_LEFT_HAND=2, RENDER_MODEL_TRACKER_RIGHT_HAND=3

**Signals:** `render_model_added(render_model: OpenXRRenderModel)`, `render_model_removed(render_model: OpenXRRenderModel)`

## `OpenXRVisibilityMask` : `VisualInstance3D` `[instantiable]`

## `Path3D` : `Node3D` `[instantiable]`

**Properties:**
- `curve`: `Curve3D`
- `debug_custom_color`: `Color` = `Color(0, 0, 0, 1)`

**Signals:** `curve_changed()`, `debug_color_changed()`

## `PathFollow3D` : `Node3D` `[instantiable]`

**Properties:**
- `progress`: `float` = `0.0`
- `progress_ratio`: `float` = `0.0`
- `h_offset`: `float` = `0.0`
- `v_offset`: `float` = `0.0`
- `rotation_mode`: `int enum(None,Y,XY,XYZ,Oriented)` = `3`
- `use_model_front`: `bool` = `false`
- `cubic_interp`: `bool` = `true`
- `loop`: `bool` = `true`
- `tilt_enabled`: `bool` = `true`

**Enums:**
- `RotationMode`: ROTATION_NONE=0, ROTATION_Y=1, ROTATION_XY=2, ROTATION_XYZ=3, ROTATION_ORIENTED=4

## `ReflectionProbe` : `VisualInstance3D` `[instantiable]`

**Properties:**
- `update_mode`: `int enum(Once (Fast),Always (Slow))` = `0`
- `intensity`: `float` = `1.0`
- `blend_distance`: `float` = `1.0`
- `max_distance`: `float` = `0.0`
- `size`: `Vector3` = `Vector3(20, 20, 20)`
- `origin_offset`: `Vector3` = `Vector3(0, 0, 0)`
- `box_projection`: `bool` = `false`
- `interior`: `bool` = `false`
- `enable_shadows`: `bool` = `false`
- `cull_mask`: `int` = `1048575`
- `reflection_mask`: `int` = `1048575`
- `mesh_lod_threshold`: `float` = `1.0`
- `ambient_mode`: `int enum(Disabled,Environment,Constant Color)` = `1`
- `ambient_color`: `Color` = `Color(0, 0, 0, 1)`
- `ambient_color_energy`: `float` = `1.0`

**Enums:**
- `UpdateMode`: UPDATE_ONCE=0, UPDATE_ALWAYS=1
- `AmbientMode`: AMBIENT_DISABLED=0, AMBIENT_ENVIRONMENT=1, AMBIENT_COLOR=2

## `RemoteTransform3D` : `Node3D` `[instantiable]`

**Properties:**
- `remote_path`: `NodePath` = `NodePath("")`
- `use_global_coordinates`: `bool` = `true`
- `update_position`: `bool` = `true`
- `update_rotation`: `bool` = `true`
- `update_scale`: `bool` = `true`

## `RetargetModifier3D` : `SkeletonModifier3D` `[instantiable]`

**Properties:**
- `profile`: `SkeletonProfile`
- `copy_bone_skin_scale`: `bool` = `true`
- `use_global_pose`: `bool` = `false`
- `enable`: `int flags(Position,Rotation,Scale)` = `7`

**Enums:**
- `TransformFlag`: TRANSFORM_FLAG_POSITION=1, TRANSFORM_FLAG_ROTATION=2, TRANSFORM_FLAG_SCALE=4, TRANSFORM_FLAG_ALL=7

## `RootMotionView` : `VisualInstance3D` `[instantiable]`

**Properties:**
- `animation_path`: `NodePath` = `NodePath("")`
- `color`: `Color` = `Color(0.5, 0.5, 1, 1)`
- `cell_size`: `float` = `1.0`
- `radius`: `float` = `10.0`
- `zero_y`: `bool` = `true`

## `Skeleton3D` : `Node3D` `[instantiable]`

**Properties:**
- `motion_scale`: `float` = `1.0`
- `show_rest_only`: `bool` = `false`
- `modifier_callback_mode_process`: `int enum(Physics,Idle,Manual)` = `1`
- `animate_physical_bones`: `bool` = `true`

**Enums:**
- `ModifierCallbackModeProcess`: MODIFIER_CALLBACK_MODE_PROCESS_PHYSICS=0, MODIFIER_CALLBACK_MODE_PROCESS_IDLE=1, MODIFIER_CALLBACK_MODE_PROCESS_MANUAL=2

**Signals:** `rest_updated()`, `pose_updated()`, `skeleton_updated()`, `bone_enabled_changed(bone_idx: int)`, `bone_list_changed()`, `show_rest_only_changed()`

## `SkeletonIK3D` : `SkeletonModifier3D` `[instantiable]`

**Properties:**
- `root_bone`: `StringName` = `&""`
- `tip_bone`: `StringName` = `&""`
- `target`: `Transform3D` = `Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)`
- `override_tip_basis`: `bool` = `true`
- `use_magnet`: `bool` = `false`
- `magnet`: `Vector3` = `Vector3(0, 0, 0)`
- `target_node`: `NodePath` = `NodePath("")`
- `min_distance`: `float` = `0.01`
- `max_iterations`: `int` = `10`

## `SkeletonModifier3D` : `Node3D` `[instantiable]`

**Properties:**
- `active`: `bool`
- `influence`: `float`

**Enums:**
- `BoneAxis`: BONE_AXIS_PLUS_X=0, BONE_AXIS_MINUS_X=1, BONE_AXIS_PLUS_Y=2, BONE_AXIS_MINUS_Y=3, BONE_AXIS_PLUS_Z=4, BONE_AXIS_MINUS_Z=5
- `BoneDirection`: BONE_DIRECTION_PLUS_X=0, BONE_DIRECTION_MINUS_X=1, BONE_DIRECTION_PLUS_Y=2, BONE_DIRECTION_MINUS_Y=3, BONE_DIRECTION_PLUS_Z=4, BONE_DIRECTION_MINUS_Z=5, BONE_DIRECTION_FROM_PARENT=6
- `SecondaryDirection`: SECONDARY_DIRECTION_NONE=0, SECONDARY_DIRECTION_PLUS_X=1, SECONDARY_DIRECTION_MINUS_X=2, SECONDARY_DIRECTION_PLUS_Y=3, SECONDARY_DIRECTION_MINUS_Y=4, SECONDARY_DIRECTION_PLUS_Z=5, SECONDARY_DIRECTION_MINUS_Z=6, SECONDARY_DIRECTION_CUSTOM=7
- `RotationAxis`: ROTATION_AXIS_X=0, ROTATION_AXIS_Y=1, ROTATION_AXIS_Z=2, ROTATION_AXIS_ALL=3, ROTATION_AXIS_CUSTOM=4

**Signals:** `modification_processed()`

## `SplineIK3D` : `ChainIK3D` `[instantiable]`

**Properties:**
- `setting_count`: `int` = `0`

## `SpotLight3D` : `Light3D` `[instantiable]`

**Properties:**
- `spot_range`: `float` = `5.0`
- `spot_attenuation`: `float` = `1.0`
- `spot_angle`: `float` = `45.0`
- `spot_angle_attenuation`: `float` = `1.0`

## `SpringBoneCollision3D` : `Node3D` `[instantiable]`

**Properties:**
- `bone_name`: `StringName`
- `bone`: `int`
- `position_offset`: `Vector3`
- `rotation_offset`: `Quaternion`

## `SpringBoneCollisionCapsule3D` : `SpringBoneCollision3D` `[instantiable]`

**Properties:**
- `radius`: `float` = `0.1`
- `height`: `float` = `0.5`
- `inside`: `bool` = `false`

## `SpringBoneCollisionPlane3D` : `SpringBoneCollision3D` `[instantiable]`

## `SpringBoneCollisionSphere3D` : `SpringBoneCollision3D` `[instantiable]`

**Properties:**
- `radius`: `float` = `0.1`
- `inside`: `bool` = `false`

## `SpringBoneSimulator3D` : `SkeletonModifier3D` `[instantiable]`

**Properties:**
- `external_force`: `Vector3` = `Vector3(0, 0, 0)`
- `mutable_bone_axes`: `bool` = `true`
- `setting_count`: `int` = `0`

**Enums:**
- `CenterFrom`: CENTER_FROM_WORLD_ORIGIN=0, CENTER_FROM_NODE=1, CENTER_FROM_BONE=2

## `Sprite3D` : `SpriteBase3D` `[instantiable]`

**Properties:**
- `texture`: `Texture2D`
- `hframes`: `int` = `1`
- `vframes`: `int` = `1`
- `frame`: `int` = `0`
- `frame_coords`: `Vector2i` = `Vector2i(0, 0)`
- `region_enabled`: `bool` = `false`
- `region_rect`: `Rect2` = `Rect2(0, 0, 0, 0)`

**Signals:** `frame_changed()`, `texture_changed()`

## `SpriteBase3D` : `GeometryInstance3D` `[abstract/singleton]`

**Properties:**
- `centered`: `bool`
- `offset`: `Vector2`
- `flip_h`: `bool`
- `flip_v`: `bool`
- `modulate`: `Color`
- `pixel_size`: `float`
- `axis`: `int enum(X-Axis,Y-Axis,Z-Axis)`
- `billboard`: `int enum(Disabled,Enabled,Y-Billboard)`
- `transparent`: `bool`
- `shaded`: `bool`
- `double_sided`: `bool`
- `no_depth_test`: `bool`
- `fixed_size`: `bool`
- `alpha_cut`: `int enum(Disabled,Discard,Opaque Pre-Pass,Alpha Hash)`
- `alpha_scissor_threshold`: `float`
- `alpha_hash_scale`: `float`
- `alpha_antialiasing_mode`: `int enum(Disabled,Alpha Edge Blend,Alpha Edge Clip)`
- `alpha_antialiasing_edge`: `float`
- `texture_filter`: `int enum(Nearest,Linear,Nearest Mipmap,Linear Mipmap,Nearest Mipmap Anisotropic,Linear Mipmap Anisotropic)`
- `render_priority`: `int`

**Enums:**
- `DrawFlags`: FLAG_TRANSPARENT=0, FLAG_SHADED=1, FLAG_DOUBLE_SIDED=2, FLAG_DISABLE_DEPTH_TEST=3, FLAG_FIXED_SIZE=4, FLAG_MAX=5
- `AlphaCutMode`: ALPHA_CUT_DISABLED=0, ALPHA_CUT_DISCARD=1, ALPHA_CUT_OPAQUE_PREPASS=2, ALPHA_CUT_HASH=3

## `Trail3D` : `LineBase3D` `[instantiable]`

**Properties:**
- `emitting`: `bool` = `true`
- `limit_mode`: `int enum(Time,Length)` = `0`
- `lifetime`: `float` = `0.2`
- `max_length`: `float`
- `width`: `float` = `0.3`
- `width_curve`: `Curve`
- `color`: `Color` = `Color(1, 1, 1, 1)`
- `color_gradient`: `Gradient`
- `mesh_alignment`: `int enum(Local,Billboard)` = `1`
- `material_mode`: `int enum(Default,Default Additive,Custom)` = `0`
- `material`: `ShaderMaterial`
- `tiling_mode`: `int enum(Stretch,Tile)` = `1`
- `tiling_multiplier`: `float` = `1.0`
- `pin_uv`: `bool` = `false`
- `min_section_length`: `float` = `0.2`

**Enums:**
- `LimitMode`: LIMIT_MODE_LIFETIME=0, LIMIT_MODE_MAX_LENGTH=1, LIMIT_MODE_MAX=2

## `TwoBoneIK3D` : `IKModifier3D` `[instantiable]`

**Properties:**
- `setting_count`: `int` = `0`

## `VisibleOnScreenEnabler3D` : `VisibleOnScreenNotifier3D` `[instantiable]`

**Properties:**
- `enable_mode`: `int enum(Inherit,Always,When Paused)` = `0`
- `enable_node_path`: `NodePath` = `NodePath("..")`

**Enums:**
- `EnableMode`: ENABLE_MODE_INHERIT=0, ENABLE_MODE_ALWAYS=1, ENABLE_MODE_WHEN_PAUSED=2

## `VisibleOnScreenNotifier3D` : `VisualInstance3D` `[instantiable]`

**Properties:**
- `aabb`: `AABB` = `AABB(-1, -1, -1, 2, 2, 2)`

**Signals:** `screen_entered()`, `screen_exited()`

## `VisualInstance3D` : `Node3D` `[instantiable]`

**Properties:**
- `layers`: `int`

## `VoxelGI` : `VisualInstance3D` `[instantiable]`

**Properties:**
- `subdiv`: `int enum(64,128,256,512)` = `1`
- `size`: `Vector3` = `Vector3(20, 20, 20)`
- `camera_attributes`: `CameraAttributesPractical,CameraAttributesPhysical`
- `data`: `VoxelGIData`

**Enums:**
- `Subdiv`: SUBDIV_64=0, SUBDIV_128=1, SUBDIV_256=2, SUBDIV_512=3, SUBDIV_MAX=4

## `XRAnchor3D` : `XRNode3D` `[instantiable]`

## `XRBodyModifier3D` : `SkeletonModifier3D` `[instantiable]`

**Properties:**
- `body_tracker`: `String`
- `body_update`: `int flags(Upper Body,Lower Body,Hands)`
- `bone_update`: `int enum(Full,Rotation Only)`

**Enums:**
- `BodyUpdate`: BODY_UPDATE_UPPER_BODY=1, BODY_UPDATE_LOWER_BODY=2, BODY_UPDATE_HANDS=4
- `BoneUpdate`: BONE_UPDATE_FULL=0, BONE_UPDATE_ROTATION_ONLY=1, BONE_UPDATE_MAX=2

## `XRCamera3D` : `Camera3D` `[instantiable]`

**Properties:**
- `tracker`: `String`

## `XRController3D` : `XRNode3D` `[instantiable]`

**Signals:** `button_pressed(action_name: String)`, `button_released(action_name: String)`, `input_float_changed(action_name: String, value: float)`, `input_vector2_changed(action_name: String, value: Vector2)`, `profile_changed(role: String)`

## `XRFaceModifier3D` : `Node3D` `[instantiable]`

**Properties:**
- `face_tracker`: `String`
- `target`: `NodePath`

## `XRHandModifier3D` : `SkeletonModifier3D` `[instantiable]`

**Properties:**
- `hand_tracker`: `String`
- `bone_update`: `int enum(Full,Rotation Only)`

**Enums:**
- `BoneUpdate`: BONE_UPDATE_FULL=0, BONE_UPDATE_ROTATION_ONLY=1, BONE_UPDATE_MAX=2

## `XRNode3D` : `Node3D` `[instantiable]`

**Properties:**
- `tracker`: `String`
- `pose`: `String`
- `show_when_tracked`: `bool`

**Signals:** `tracking_changed(tracking: bool)`

## `XROrigin3D` : `Node3D` `[instantiable]`

**Properties:**
- `world_scale`: `float`
- `current`: `bool`


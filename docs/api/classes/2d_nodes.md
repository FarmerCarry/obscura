# Runtime ClassDB Reference: 2D Nodes (CanvasItem / Node2D) (`2d_nodes`)

2D transforms, sprites, cameras, polygons, lights, particles, skeletons, and visibility nodes. (**29** `API_CORE` classes).
Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.

## Valid Node & Resource Compositions

| Parent / Node | Property or Child | Expected Type |
| :--- | :--- | :--- |
| `Sprite2D` | `texture` | `Texture2D` (e.g. `res://assets/sprite.png` imported as `.ctex`) |
| `AnimatedSprite2D` | `sprite_frames` | `SpriteFrames` (created via `asset.slice_sprite_sheet`) |
| `Camera2D` | `enabled = true` | Active 2D camera |
| `LightOccluder2D` | `occluder` | `OccluderPolygon2D` (or generated via `geom.sprite_to_occluder`) |
| `Skeleton2D` | children `Bone2D` | 2D bone hierarchy (`rig.skeleton2d_overwrite_rest`) |

## `AnimatedSprite2D` : `Node2D` `[instantiable]`

**Properties:**
- `sprite_frames`: `SpriteFrames`
- `animation`: `StringName` = `&"default"`
- `autoplay`: `StringName` = `""`
- `frame`: `int` = `0`
- `frame_progress`: `float` = `0.0`
- `speed_scale`: `float` = `1.0`
- `centered`: `bool` = `true`
- `offset`: `Vector2` = `Vector2(0, 0)`
- `flip_h`: `bool` = `false`
- `flip_v`: `bool` = `false`

**Signals:** `sprite_frames_changed()`, `animation_changed()`, `frame_changed()`, `animation_looped()`, `animation_finished()`

## `BackBufferCopy` : `Node2D` `[instantiable]`

**Properties:**
- `copy_mode`: `int enum(Disabled,Rect,Viewport)` = `1`
- `rect`: `Rect2` = `Rect2(-100, -100, 200, 200)`

**Enums:**
- `CopyMode`: COPY_MODE_DISABLED=0, COPY_MODE_RECT=1, COPY_MODE_VIEWPORT=2

## `Bone2D` : `Node2D` `[instantiable]`

**Properties:**
- `rest`: `Transform2D` = `Transform2D(0, 0, 0, 0, 0, 0)`

## `CPUParticles2D` : `Node2D` `[instantiable]`

**Properties:**
- `emitting`: `bool` = `true`
- `amount`: `int` = `8`
- `texture`: `Texture2D`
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
- `local_coords`: `bool` = `false`
- `draw_order`: `int enum(Index,Lifetime)` = `0`
- `emission_shape`: `int enum(Point,Sphere,Sphere Surface,Rectangle,Points,Directed Points,Ring)` = `0`
- `emission_sphere_radius`: `float`
- `emission_rect_extents`: `Vector2`
- `emission_points`: `PackedVector2Array`
- `emission_normals`: `PackedVector2Array`
- `emission_colors`: `PackedColorArray`
- `emission_ring_inner_radius`: `float`
- `emission_ring_radius`: `float`
- `particle_flag_align_y`: `bool` = `false`
- `direction`: `Vector2` = `Vector2(1, 0)`
- `spread`: `float` = `45.0`
- `gravity`: `Vector2` = `Vector2(0, 980)`
- `initial_velocity_min`: `float` = `0.0`
- `initial_velocity_max`: `float` = `0.0`
- `angular_velocity_min`: `float` = `0.0`
- `angular_velocity_max`: `float` = `0.0`
- `angular_velocity_curve`: `Curve`
- `orbit_velocity_min`: `float` = `0.0`
- `orbit_velocity_max`: `float` = `0.0`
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
- `DrawOrder`: DRAW_ORDER_INDEX=0, DRAW_ORDER_LIFETIME=1
- `Parameter`: PARAM_INITIAL_LINEAR_VELOCITY=0, PARAM_ANGULAR_VELOCITY=1, PARAM_ORBIT_VELOCITY=2, PARAM_LINEAR_ACCEL=3, PARAM_RADIAL_ACCEL=4, PARAM_TANGENTIAL_ACCEL=5, PARAM_DAMPING=6, PARAM_ANGLE=7, PARAM_SCALE=8, PARAM_HUE_VARIATION=9, PARAM_ANIM_SPEED=10, PARAM_ANIM_OFFSET=11, PARAM_MAX=12
- `ParticleFlags`: PARTICLE_FLAG_ALIGN_Y_TO_VELOCITY=0, PARTICLE_FLAG_ROTATE_Y=1, PARTICLE_FLAG_DISABLE_Z=2, PARTICLE_FLAG_MAX=3
- `EmissionShape`: EMISSION_SHAPE_POINT=0, EMISSION_SHAPE_SPHERE=1, EMISSION_SHAPE_SPHERE_SURFACE=2, EMISSION_SHAPE_RECTANGLE=3, EMISSION_SHAPE_POINTS=4, EMISSION_SHAPE_DIRECTED_POINTS=5, EMISSION_SHAPE_RING=6, EMISSION_SHAPE_MAX=7

**Signals:** `finished()`

## `Camera2D` : `Node2D` `[instantiable]`

**Properties:**
- `offset`: `Vector2` = `Vector2(0, 0)`
- `anchor_mode`: `int enum(Fixed Top Left,Drag Center)` = `1`
- `ignore_rotation`: `bool` = `true`
- `enabled`: `bool` = `true`
- `zoom`: `Vector2` = `Vector2(1, 1)`
- `process_callback`: `int enum(Physics,Idle)` = `1`
- `limit_enabled`: `bool` = `true`
- `limit_left`: `int` = `-10000000`
- `limit_top`: `int` = `-10000000`
- `limit_right`: `int` = `10000000`
- `limit_bottom`: `int` = `10000000`
- `limit_smoothed`: `bool` = `false`
- `position_smoothing_enabled`: `bool` = `false`
- `position_smoothing_speed`: `float` = `5.0`
- `rotation_smoothing_enabled`: `bool` = `false`
- `rotation_smoothing_speed`: `float` = `5.0`
- `drag_horizontal_enabled`: `bool` = `false`
- `drag_vertical_enabled`: `bool` = `false`
- `drag_horizontal_offset`: `float` = `0.0`
- `drag_vertical_offset`: `float` = `0.0`
- `drag_left_margin`: `float` = `0.2`
- `drag_top_margin`: `float` = `0.2`
- `drag_right_margin`: `float` = `0.2`
- `drag_bottom_margin`: `float` = `0.2`
- `editor_draw_screen`: `bool` = `true`
- `editor_draw_limits`: `bool` = `false`
- `editor_draw_drag_margin`: `bool` = `false`

**Enums:**
- `AnchorMode`: ANCHOR_MODE_FIXED_TOP_LEFT=0, ANCHOR_MODE_DRAG_CENTER=1
- `Camera2DProcessCallback`: CAMERA2D_PROCESS_PHYSICS=0, CAMERA2D_PROCESS_IDLE=1

## `CanvasGroup` : `Node2D` `[instantiable]`

**Properties:**
- `fit_margin`: `float` = `10.0`
- `clear_margin`: `float` = `10.0`
- `use_mipmaps`: `bool` = `false`

## `CanvasItem` : `Node` `[abstract/singleton]`

**Properties:**
- `visible`: `bool`
- `modulate`: `Color`
- `self_modulate`: `Color`
- `show_behind_parent`: `bool`
- `top_level`: `bool`
- `clip_children`: `int enum(Disabled,Clip Only,Clip + Draw)`
- `oversampling_with_scale`: `int enum(Inherit,Disabled,Enabled)`
- `light_mask`: `int`
- `visibility_layer`: `int`
- `z_index`: `int`
- `z_as_relative`: `bool`
- `y_sort_enabled`: `bool`
- `texture_filter`: `int enum(Inherit,Nearest,Linear,Nearest Mipmap,Linear Mipmap,Nearest Mipmap Anisotropic,Linear Mipmap Anisotropic)`
- `texture_repeat`: `int enum(Inherit,Disabled,Enabled,Mirror)`
- `material`: `CanvasItemMaterial,ShaderMaterial`
- `use_parent_material`: `bool`

**Enums:**
- `TextureFilter`: TEXTURE_FILTER_PARENT_NODE=0, TEXTURE_FILTER_NEAREST=1, TEXTURE_FILTER_LINEAR=2, TEXTURE_FILTER_NEAREST_WITH_MIPMAPS=3, TEXTURE_FILTER_LINEAR_WITH_MIPMAPS=4, TEXTURE_FILTER_NEAREST_WITH_MIPMAPS_ANISOTROPIC=5, TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC=6, TEXTURE_FILTER_MAX=7
- `TextureRepeat`: TEXTURE_REPEAT_PARENT_NODE=0, TEXTURE_REPEAT_DISABLED=1, TEXTURE_REPEAT_ENABLED=2, TEXTURE_REPEAT_MIRROR=3, TEXTURE_REPEAT_MAX=4
- `ClipChildrenMode`: CLIP_CHILDREN_DISABLED=0, CLIP_CHILDREN_ONLY=1, CLIP_CHILDREN_AND_DRAW=2, CLIP_CHILDREN_MAX=3
- `OversamplingWithScale`: OVERSAMPLING_WITH_SCALE_PARENT_NODE=0, OVERSAMPLING_WITH_SCALE_DISABLED=1, OVERSAMPLING_WITH_SCALE_ENABLED=2, OVERSAMPLING_WITH_SCALE_MAX=3

**Signals:** `draw()`, `visibility_changed()`, `hidden()`, `item_rect_changed()`

## `CanvasModulate` : `Node2D` `[instantiable]`

**Properties:**
- `color`: `Color` = `Color(1, 1, 1, 1)`

## `DirectionalLight2D` : `Light2D` `[instantiable]`

**Properties:**
- `height`: `float` = `0.0`
- `max_distance`: `float` = `10000.0`

## `GPUParticles2D` : `Node2D` `[instantiable]`

**Properties:**
- `emitting`: `bool` = `true`
- `amount`: `int` = `8`
- `amount_ratio`: `float` = `1.0`
- `sub_emitter`: `NodePath` = `NodePath("")`
- `texture`: `Texture2D`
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
- `collision_base_size`: `float` = `1.0`
- `visibility_rect`: `Rect2` = `Rect2(-100, -100, 200, 200)`
- `local_coords`: `bool` = `false`
- `draw_order`: `int enum(Index,Lifetime,Reverse Lifetime)` = `1`
- `trail_enabled`: `bool` = `false`
- `trail_lifetime`: `float` = `0.3`
- `trail_sections`: `int` = `8`
- `trail_section_subdivisions`: `int` = `4`
- `process_material`: `ParticleProcessMaterial,ShaderMaterial`

**Enums:**
- `DrawOrder`: DRAW_ORDER_INDEX=0, DRAW_ORDER_LIFETIME=1, DRAW_ORDER_REVERSE_LIFETIME=2
- `EmitFlags`: EMIT_FLAG_POSITION=1, EMIT_FLAG_ROTATION_SCALE=2, EMIT_FLAG_VELOCITY=4, EMIT_FLAG_COLOR=8, EMIT_FLAG_CUSTOM=16

**Signals:** `finished()`

## `Light2D` : `Node2D` `[abstract/singleton]`

**Properties:**
- `enabled`: `bool`
- `editor_only`: `bool`
- `color`: `Color`
- `energy`: `float`
- `blend_mode`: `int enum(Add,Subtract,Mix)`
- `range_z_min`: `int`
- `range_z_max`: `int`
- `range_layer_min`: `int`
- `range_layer_max`: `int`
- `range_item_cull_mask`: `int`
- `shadow_enabled`: `bool`
- `shadow_color`: `Color`
- `shadow_filter`: `int enum(None (Fast),PCF5 (Average),PCF13 (Slow))`
- `shadow_filter_smooth`: `float`
- `shadow_item_cull_mask`: `int`

**Enums:**
- `ShadowFilter`: SHADOW_FILTER_NONE=0, SHADOW_FILTER_PCF5=1, SHADOW_FILTER_PCF13=2
- `BlendMode`: BLEND_MODE_ADD=0, BLEND_MODE_SUB=1, BLEND_MODE_MIX=2

## `LightOccluder2D` : `Node2D` `[instantiable]`

**Properties:**
- `occluder`: `OccluderPolygon2D`
- `sdf_collision`: `bool` = `true`
- `occluder_light_mask`: `int` = `1`

## `Line2D` : `Node2D` `[instantiable]`

**Properties:**
- `points`: `PackedVector2Array` = `PackedVector2Array()`
- `closed`: `bool` = `false`
- `width`: `float` = `10.0`
- `width_curve`: `Curve`
- `default_color`: `Color` = `Color(1, 1, 1, 1)`
- `gradient`: `Gradient`
- `texture`: `Texture2D`
- `texture_mode`: `int enum(None,Tile,Stretch)` = `0`
- `joint_mode`: `int enum(Sharp,Bevel,Round)` = `0`
- `begin_cap_mode`: `int enum(None,Box,Round)` = `0`
- `end_cap_mode`: `int enum(None,Box,Round)` = `0`
- `sharp_limit`: `float` = `2.0`
- `round_precision`: `int` = `8`
- `antialiased`: `bool` = `false`

**Enums:**
- `LineJointMode`: LINE_JOINT_SHARP=0, LINE_JOINT_BEVEL=1, LINE_JOINT_ROUND=2
- `LineCapMode`: LINE_CAP_NONE=0, LINE_CAP_BOX=1, LINE_CAP_ROUND=2
- `LineTextureMode`: LINE_TEXTURE_NONE=0, LINE_TEXTURE_TILE=1, LINE_TEXTURE_STRETCH=2

## `Marker2D` : `Node2D` `[instantiable]`

**Properties:**
- `gizmo_extents`: `float` = `10.0`

## `MeshInstance2D` : `Node2D` `[instantiable]`

**Properties:**
- `mesh`: `BoxMesh,SphereMesh,CapsuleMesh,CylinderMesh,PrismMesh,TorusMesh,PlaneMesh,QuadMesh,TextMesh,RibbonTrailMesh,TubeTrailMesh,PointMesh,ArrayMesh,ImmediateMesh,PlaceholderMesh,Mesh`
- `texture`: `Texture2D`

**Signals:** `texture_changed()`

## `MultiMeshInstance2D` : `Node2D` `[instantiable]`

**Properties:**
- `multimesh`: `MultiMesh`
- `texture`: `Texture2D`

**Signals:** `texture_changed()`

## `Node2D` : `CanvasItem` `[instantiable]`

**Properties:**
- `position`: `Vector2` = `Vector2(0, 0)`
- `rotation`: `float` = `0.0`
- `scale`: `Vector2` = `Vector2(1, 1)`
- `skew`: `float` = `0.0`

## `Parallax2D` : `Node2D` `[instantiable]`

**Properties:**
- `scroll_scale`: `Vector2` = `Vector2(1, 1)`
- `scroll_offset`: `Vector2` = `Vector2(0, 0)`
- `repeat_size`: `Vector2` = `Vector2(0, 0)`
- `autoscroll`: `Vector2` = `Vector2(0, 0)`
- `repeat_times`: `int` = `1`
- `limit_begin`: `Vector2` = `Vector2(-10000000, -10000000)`
- `limit_end`: `Vector2` = `Vector2(10000000, 10000000)`
- `follow_viewport`: `bool` = `true`
- `ignore_camera_scroll`: `bool` = `false`
- `screen_offset`: `Vector2` = `Vector2(0, 0)`

## `ParallaxLayer` : `Node2D` `[instantiable]`

**Properties:**
- `motion_scale`: `Vector2` = `Vector2(1, 1)`
- `motion_offset`: `Vector2` = `Vector2(0, 0)`
- `motion_mirroring`: `Vector2` = `Vector2(0, 0)`

## `Path2D` : `Node2D` `[instantiable]`

**Properties:**
- `curve`: `Curve2D`

## `PathFollow2D` : `Node2D` `[instantiable]`

**Properties:**
- `progress`: `float` = `0.0`
- `progress_ratio`: `float` = `0.0`
- `h_offset`: `float` = `0.0`
- `v_offset`: `float` = `0.0`
- `rotates`: `bool` = `true`
- `cubic_interp`: `bool` = `true`
- `loop`: `bool` = `true`

## `PointLight2D` : `Light2D` `[instantiable]`

**Properties:**
- `texture`: `Texture2D,-AnimatedTexture,-AtlasTexture,-CameraTexture,-CanvasTexture,-MeshTexture,-Texture2DRD,-ViewportTexture`
- `offset`: `Vector2` = `Vector2(0, 0)`
- `texture_scale`: `float` = `1.0`
- `height`: `float` = `0.0`

## `Polygon2D` : `Node2D` `[instantiable]`

**Properties:**
- `color`: `Color` = `Color(1, 1, 1, 1)`
- `offset`: `Vector2` = `Vector2(0, 0)`
- `antialiased`: `bool` = `false`
- `texture`: `Texture2D`
- `texture_offset`: `Vector2` = `Vector2(0, 0)`
- `texture_scale`: `Vector2` = `Vector2(1, 1)`
- `texture_rotation`: `float` = `0.0`
- `skeleton`: `NodePath` = `NodePath("")`
- `invert_enabled`: `bool` = `false`
- `invert_border`: `float` = `100.0`
- `polygon`: `PackedVector2Array` = `PackedVector2Array()`
- `uv`: `PackedVector2Array` = `PackedVector2Array()`
- `vertex_colors`: `PackedColorArray` = `PackedColorArray()`
- `polygons`: `Array` = `[]`
- `internal_vertex_count`: `int` = `0`

## `RemoteTransform2D` : `Node2D` `[instantiable]`

**Properties:**
- `remote_path`: `NodePath` = `NodePath("")`
- `use_global_coordinates`: `bool` = `true`
- `update_position`: `bool` = `true`
- `update_rotation`: `bool` = `true`
- `update_scale`: `bool` = `true`

## `Skeleton2D` : `Node2D` `[instantiable]`

**Signals:** `bone_setup_changed()`

## `Sprite2D` : `Node2D` `[instantiable]`

**Properties:**
- `texture`: `Texture2D`
- `centered`: `bool` = `true`
- `offset`: `Vector2` = `Vector2(0, 0)`
- `flip_h`: `bool` = `false`
- `flip_v`: `bool` = `false`
- `hframes`: `int` = `1`
- `vframes`: `int` = `1`
- `frame`: `int` = `0`
- `frame_coords`: `Vector2i` = `Vector2i(0, 0)`
- `region_enabled`: `bool` = `false`
- `region_rect`: `Rect2` = `Rect2(0, 0, 0, 0)`
- `region_filter_clip_enabled`: `bool` = `false`

**Signals:** `frame_changed()`, `texture_changed()`

## `TouchScreenButton` : `Node2D` `[instantiable]`

**Properties:**
- `texture_normal`: `Texture2D`
- `texture_pressed`: `Texture2D`
- `bitmask`: `BitMap`
- `shape`: `Shape2D`
- `shape_centered`: `bool` = `true`
- `shape_visible`: `bool` = `true`
- `passby_press`: `bool` = `false`
- `action`: `StringName` = `""`
- `visibility_mode`: `int enum(Always,TouchScreen Only)` = `0`

**Enums:**
- `VisibilityMode`: VISIBILITY_ALWAYS=0, VISIBILITY_TOUCHSCREEN_ONLY=1

**Signals:** `pressed()`, `released()`

## `VisibleOnScreenEnabler2D` : `VisibleOnScreenNotifier2D` `[instantiable]`

**Properties:**
- `enable_mode`: `int enum(Inherit,Always,When Paused)` = `0`
- `enable_node_path`: `NodePath` = `NodePath("..")`

**Enums:**
- `EnableMode`: ENABLE_MODE_INHERIT=0, ENABLE_MODE_ALWAYS=1, ENABLE_MODE_WHEN_PAUSED=2

## `VisibleOnScreenNotifier2D` : `Node2D` `[instantiable]`

**Properties:**
- `rect`: `Rect2` = `Rect2(-10, -10, 20, 20)`
- `show_rect`: `bool` = `true`

**Signals:** `screen_entered()`, `screen_exited()`


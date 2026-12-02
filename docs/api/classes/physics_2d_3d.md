# Runtime ClassDB Reference: Physics 2D & 3D (Bodies, Areas, Shapes, Joints) (`physics_2d_3d`)

Static/Rigid/Character/Animatable bodies, areas, collision shapes/polygons, raycasts, joints, and PhysicsMaterial. (**61** `API_CORE` classes).
Properties shown are each class's own storage/exposed properties; follow `inherits` for base properties (e.g. `Node3D.position`, `CanvasItem.modulate`, `Control.offset_*`). Use `system.class_info` for full method signatures.

## Valid Node & Resource Compositions

| Parent / Node | Required Child / Property | Expected Type |
| :--- | :--- | :--- |
| `StaticBody3D` / `RigidBody3D` / `CharacterBody3D` / `Area3D` | Child `CollisionShape3D` (`shape`) | `BoxShape3D`, `SphereShape3D`, `CapsuleShape3D`, `CylinderShape3D`, `ConvexPolygonShape3D`, `ConcavePolygonShape3D` |
| `StaticBody2D` / `RigidBody2D` / `CharacterBody2D` / `Area2D` | Child `CollisionShape2D` (`shape`) or `CollisionPolygon2D` | `RectangleShape2D`, `CircleShape2D`, `CapsuleShape2D`, `ConvexPolygonShape2D` |
| `RigidBody3D` / `StaticBody3D` | `physics_material_override` | `PhysicsMaterial` (`friction`, `bounce`) |
| `RayCast3D` / `RayCast2D` | `target_position`, `enabled = true`, `collision_mask` | Direct raycast node (or use `sim.query_physics`) |

## `AnimatableBody2D` : `StaticBody2D` `[instantiable]`

**Properties:**
- `sync_to_physics`: `bool` = `true`

## `AnimatableBody3D` : `StaticBody3D` `[instantiable]`

**Properties:**
- `sync_to_physics`: `bool` = `true`

## `Area2D` : `CollisionObject2D` `[instantiable]`

**Properties:**
- `monitoring`: `bool` = `true`
- `monitorable`: `bool` = `true`
- `priority`: `int` = `0`
- `gravity_space_override`: `int enum(Disabled,Combine,Combine-Replace,Replace,Replace-Combine)` = `0`
- `gravity_point`: `bool` = `false`
- `gravity_point_unit_distance`: `float` = `0.0`
- `gravity_point_center`: `Vector2` = `Vector2(0, 1)`
- `gravity_direction`: `Vector2` = `Vector2(0, 1)`
- `gravity`: `float` = `980.0`
- `linear_damp_space_override`: `int enum(Disabled,Combine,Combine-Replace,Replace,Replace-Combine)` = `0`
- `linear_damp`: `float` = `0.1`
- `angular_damp_space_override`: `int enum(Disabled,Combine,Combine-Replace,Replace,Replace-Combine)` = `0`
- `angular_damp`: `float` = `1.0`
- `audio_bus_override`: `bool` = `false`
- `audio_bus_name`: `StringName` = `&"Master"`

**Enums:**
- `SpaceOverride`: SPACE_OVERRIDE_DISABLED=0, SPACE_OVERRIDE_COMBINE=1, SPACE_OVERRIDE_COMBINE_REPLACE=2, SPACE_OVERRIDE_REPLACE=3, SPACE_OVERRIDE_REPLACE_COMBINE=4

**Signals:** `body_shape_entered(body_rid: RID, body: Node2D, body_shape_index: int, local_shape_index: int)`, `body_shape_exited(body_rid: RID, body: Node2D, body_shape_index: int, local_shape_index: int)`, `body_entered(body: Node2D)`, `body_exited(body: Node2D)`, `area_shape_entered(area_rid: RID, area: Area2D, area_shape_index: int, local_shape_index: int)`, `area_shape_exited(area_rid: RID, area: Area2D, area_shape_index: int, local_shape_index: int)`, `area_entered(area: Area2D)`, `area_exited(area: Area2D)`

## `Area3D` : `CollisionObject3D` `[instantiable]`

**Properties:**
- `monitoring`: `bool` = `true`
- `monitorable`: `bool` = `true`
- `priority`: `int` = `0`
- `gravity_space_override`: `int enum(Disabled,Combine,Combine-Replace,Replace,Replace-Combine)` = `0`
- `gravity_point`: `bool` = `false`
- `gravity_point_unit_distance`: `float` = `0.0`
- `gravity_point_center`: `Vector3` = `Vector3(0, -1, 0)`
- `gravity_direction`: `Vector3` = `Vector3(0, -1, 0)`
- `gravity`: `float` = `9.8`
- `linear_damp_space_override`: `int enum(Disabled,Combine,Combine-Replace,Replace,Replace-Combine)` = `0`
- `linear_damp`: `float` = `0.1`
- `angular_damp_space_override`: `int enum(Disabled,Combine,Combine-Replace,Replace,Replace-Combine)` = `0`
- `angular_damp`: `float` = `0.1`
- `wind_force_magnitude`: `float` = `0.0`
- `wind_attenuation_factor`: `float` = `0.0`
- `wind_source_path`: `NodePath` = `NodePath("")`
- `audio_bus_override`: `bool` = `false`
- `audio_bus_name`: `StringName` = `&"Master"`
- `reverb_bus_enabled`: `bool` = `false`
- `reverb_bus_name`: `StringName` = `&"Master"`
- `reverb_bus_amount`: `float` = `0.0`
- `reverb_bus_uniformity`: `float` = `0.0`

**Enums:**
- `SpaceOverride`: SPACE_OVERRIDE_DISABLED=0, SPACE_OVERRIDE_COMBINE=1, SPACE_OVERRIDE_COMBINE_REPLACE=2, SPACE_OVERRIDE_REPLACE=3, SPACE_OVERRIDE_REPLACE_COMBINE=4

**Signals:** `body_shape_entered(body_rid: RID, body: Node3D, body_shape_index: int, local_shape_index: int)`, `body_shape_exited(body_rid: RID, body: Node3D, body_shape_index: int, local_shape_index: int)`, `body_entered(body: Node3D)`, `body_exited(body: Node3D)`, `area_shape_entered(area_rid: RID, area: Area3D, area_shape_index: int, local_shape_index: int)`, `area_shape_exited(area_rid: RID, area: Area3D, area_shape_index: int, local_shape_index: int)`, `area_entered(area: Area3D)`, `area_exited(area: Area3D)`

## `BoxShape3D` : `Shape3D` `[instantiable]`

**Properties:**
- `size`: `Vector3` = `Vector3(1, 1, 1)`

## `CapsuleShape2D` : `Shape2D` `[instantiable]`

**Properties:**
- `radius`: `float` = `10.0`
- `height`: `float` = `30.0`

## `CapsuleShape3D` : `Shape3D` `[instantiable]`

**Properties:**
- `radius`: `float` = `0.5`
- `height`: `float` = `2.0`

## `CharacterBody2D` : `PhysicsBody2D` `[instantiable]`

**Properties:**
- `motion_mode`: `int enum(Grounded,Floating)` = `0`
- `up_direction`: `Vector2` = `Vector2(0, -1)`
- `velocity`: `Vector2` = `Vector2(0, 0)`
- `slide_on_ceiling`: `bool` = `true`
- `max_slides`: `int` = `4`
- `wall_min_slide_angle`: `float` = `0.2617994`
- `floor_stop_on_slope`: `bool` = `true`
- `floor_constant_speed`: `bool` = `false`
- `floor_block_on_wall`: `bool` = `true`
- `floor_max_angle`: `float` = `0.7853982`
- `floor_snap_length`: `float` = `1.0`
- `platform_on_leave`: `int enum(Add Velocity,Add Upward Velocity,Do Nothing)` = `0`
- `platform_floor_layers`: `int` = `4294967295`
- `platform_wall_layers`: `int` = `0`
- `safe_margin`: `float` = `0.08`

**Enums:**
- `MotionMode`: MOTION_MODE_GROUNDED=0, MOTION_MODE_FLOATING=1
- `PlatformOnLeave`: PLATFORM_ON_LEAVE_ADD_VELOCITY=0, PLATFORM_ON_LEAVE_ADD_UPWARD_VELOCITY=1, PLATFORM_ON_LEAVE_DO_NOTHING=2

## `CharacterBody3D` : `PhysicsBody3D` `[instantiable]`

**Properties:**
- `motion_mode`: `int enum(Grounded,Floating)` = `0`
- `up_direction`: `Vector3` = `Vector3(0, 1, 0)`
- `slide_on_ceiling`: `bool` = `true`
- `velocity`: `Vector3` = `Vector3(0, 0, 0)`
- `max_slides`: `int` = `6`
- `wall_min_slide_angle`: `float` = `0.2617994`
- `floor_stop_on_slope`: `bool` = `true`
- `floor_constant_speed`: `bool` = `false`
- `floor_block_on_wall`: `bool` = `true`
- `floor_max_angle`: `float` = `0.7853982`
- `floor_snap_length`: `float` = `0.1`
- `platform_on_leave`: `int enum(Add Velocity,Add Upward Velocity,Do Nothing)` = `0`
- `platform_floor_layers`: `int` = `4294967295`
- `platform_wall_layers`: `int` = `0`
- `safe_margin`: `float` = `0.001`

**Enums:**
- `MotionMode`: MOTION_MODE_GROUNDED=0, MOTION_MODE_FLOATING=1
- `PlatformOnLeave`: PLATFORM_ON_LEAVE_ADD_VELOCITY=0, PLATFORM_ON_LEAVE_ADD_UPWARD_VELOCITY=1, PLATFORM_ON_LEAVE_DO_NOTHING=2

## `CircleShape2D` : `Shape2D` `[instantiable]`

**Properties:**
- `radius`: `float` = `10.0`

## `CollisionObject2D` : `Node2D` `[abstract/singleton]`

**Properties:**
- `disable_mode`: `int enum(Remove,Make Static,Keep Active)`
- `collision_layer`: `int`
- `collision_mask`: `int`
- `collision_priority`: `float`
- `input_pickable`: `bool`

**Enums:**
- `DisableMode`: DISABLE_MODE_REMOVE=0, DISABLE_MODE_MAKE_STATIC=1, DISABLE_MODE_KEEP_ACTIVE=2

**Signals:** `input_event(viewport: Node, event: InputEvent, shape_idx: int)`, `mouse_entered()`, `mouse_exited()`, `mouse_shape_entered(shape_idx: int)`, `mouse_shape_exited(shape_idx: int)`

## `CollisionObject3D` : `Node3D` `[abstract/singleton]`

**Properties:**
- `disable_mode`: `int enum(Remove,Make Static,Keep Active)`
- `collision_layer`: `int`
- `collision_mask`: `int`
- `collision_priority`: `float`
- `input_ray_pickable`: `bool`
- `input_capture_on_drag`: `bool`

**Enums:**
- `DisableMode`: DISABLE_MODE_REMOVE=0, DISABLE_MODE_MAKE_STATIC=1, DISABLE_MODE_KEEP_ACTIVE=2

**Signals:** `input_event(camera: Node, event: InputEvent, event_position: Vector3, normal: Vector3, shape_idx: int)`, `mouse_entered()`, `mouse_exited()`

## `CollisionPolygon2D` : `Node2D` `[instantiable]`

**Properties:**
- `build_mode`: `int enum(Solids,Segments)` = `0`
- `polygon`: `PackedVector2Array` = `PackedVector2Array()`
- `disabled`: `bool` = `false`
- `one_way_collision`: `bool` = `false`
- `one_way_collision_margin`: `float` = `1.0`
- `one_way_collision_direction`: `Vector2` = `Vector2(0, 1)`

**Enums:**
- `BuildMode`: BUILD_SOLIDS=0, BUILD_SEGMENTS=1

## `CollisionPolygon3D` : `Node3D` `[instantiable]`

**Properties:**
- `depth`: `float` = `1.0`
- `disabled`: `bool` = `false`
- `polygon`: `PackedVector2Array` = `PackedVector2Array()`
- `margin`: `float` = `0.04`
- `debug_color`: `Color` = `Color(0, 0, 0, 0)`
- `debug_fill`: `bool` = `true`

## `CollisionShape2D` : `Node2D` `[instantiable]`

**Properties:**
- `shape`: `RectangleShape2D,CircleShape2D,CapsuleShape2D,SegmentShape2D,SeparationRayShape2D,WorldBoundaryShape2D,ConvexPolygonShape2D,ConcavePolygonShape2D,Shape2D`
- `disabled`: `bool` = `false`
- `one_way_collision`: `bool` = `false`
- `one_way_collision_margin`: `float` = `1.0`
- `one_way_collision_direction`: `Vector2` = `Vector2(0, 1)`
- `debug_color`: `Color` = `Color(0, 0, 0, 0)`

## `CollisionShape3D` : `Node3D` `[instantiable]`

**Properties:**
- `shape`: `BoxShape3D,SphereShape3D,CapsuleShape3D,CylinderShape3D,SeparationRayShape3D,HeightMapShape3D,WorldBoundaryShape3D,ConvexPolygonShape3D,ConcavePolygonShape3D,Shape3D`
- `disabled`: `bool` = `false`
- `debug_color`: `Color` = `Color(0, 0, 0, 0)`
- `debug_fill`: `bool` = `true`

## `ConcavePolygonShape2D` : `Shape2D` `[instantiable]`

**Properties:**
- `segments`: `PackedVector2Array` = `PackedVector2Array()`

## `ConcavePolygonShape3D` : `Shape3D` `[instantiable]`

**Properties:**
- `backface_collision`: `bool` = `false`

## `ConeTwistJoint3D` : `Joint3D` `[instantiable]`

**Properties:**
- `swing_span`: `float` = `0.7853982`
- `twist_span`: `float` = `3.1415927`
- `bias`: `float` = `0.3`
- `softness`: `float` = `0.8`
- `relaxation`: `float` = `1.0`

**Enums:**
- `Param`: PARAM_SWING_SPAN=0, PARAM_TWIST_SPAN=1, PARAM_BIAS=2, PARAM_SOFTNESS=3, PARAM_RELAXATION=4, PARAM_MAX=5

## `ConvexPolygonShape2D` : `Shape2D` `[instantiable]`

**Properties:**
- `points`: `PackedVector2Array` = `PackedVector2Array()`

## `ConvexPolygonShape3D` : `Shape3D` `[instantiable]`

**Properties:**
- `points`: `Array` = `PackedVector3Array()`

## `CylinderShape3D` : `Shape3D` `[instantiable]`

**Properties:**
- `height`: `float` = `2.0`
- `radius`: `float` = `0.5`

## `DampedSpringJoint2D` : `Joint2D` `[instantiable]`

**Properties:**
- `length`: `float` = `50.0`
- `rest_length`: `float` = `0.0`
- `stiffness`: `float` = `20.0`
- `damping`: `float` = `1.0`

## `Generic6DOFJoint3D` : `Joint3D` `[instantiable]`

**Properties:**
- `linear_limit_x/enabled`: `bool` = `true`
- `linear_limit_x/upper_distance`: `float` = `0.0`
- `linear_limit_x/lower_distance`: `float` = `0.0`
- `linear_limit_x/softness`: `float` = `0.7`
- `linear_limit_x/restitution`: `float` = `0.5`
- `linear_limit_x/damping`: `float` = `1.0`
- `linear_limit_y/enabled`: `bool` = `true`
- `linear_limit_y/upper_distance`: `float` = `0.0`
- `linear_limit_y/lower_distance`: `float` = `0.0`
- `linear_limit_y/softness`: `float` = `0.7`
- `linear_limit_y/restitution`: `float` = `0.5`
- `linear_limit_y/damping`: `float` = `1.0`
- `linear_limit_z/enabled`: `bool` = `true`
- `linear_limit_z/upper_distance`: `float` = `0.0`
- `linear_limit_z/lower_distance`: `float` = `0.0`
- `linear_limit_z/softness`: `float` = `0.7`
- `linear_limit_z/restitution`: `float` = `0.5`
- `linear_limit_z/damping`: `float` = `1.0`
- `linear_motor_x/enabled`: `bool` = `false`
- `linear_motor_x/target_velocity`: `float` = `0.0`
- `linear_motor_x/force_limit`: `float` = `0.0`
- `linear_motor_y/enabled`: `bool` = `false`
- `linear_motor_y/target_velocity`: `float` = `0.0`
- `linear_motor_y/force_limit`: `float` = `0.0`
- `linear_motor_z/enabled`: `bool` = `false`
- `linear_motor_z/target_velocity`: `float` = `0.0`
- `linear_motor_z/force_limit`: `float` = `0.0`
- `linear_spring_x/enabled`: `bool` = `false`
- `linear_spring_x/stiffness`: `float` = `0.01`
- `linear_spring_x/damping`: `float` = `0.01`
- `linear_spring_x/equilibrium_point`: `float` = `0.0`
- `linear_spring_y/enabled`: `bool` = `false`
- `linear_spring_y/stiffness`: `float` = `0.01`
- `linear_spring_y/damping`: `float` = `0.01`
- `linear_spring_y/equilibrium_point`: `float` = `0.0`
- `linear_spring_z/enabled`: `bool` = `false`
- `linear_spring_z/stiffness`: `float` = `0.01`
- `linear_spring_z/damping`: `float` = `0.01`
- `linear_spring_z/equilibrium_point`: `float` = `0.0`
- `linear_drive_x/force_limit`: `float` = `3.4028235e+38`
- `linear_drive_y/force_limit`: `float` = `3.4028235e+38`
- `linear_drive_z/force_limit`: `float` = `3.4028235e+38`
- `angular_limit_x/enabled`: `bool` = `true`
- `angular_limit_x/upper_angle`: `float` = `0.0`
- `angular_limit_x/lower_angle`: `float` = `0.0`
- `angular_limit_x/softness`: `float` = `0.5`
- `angular_limit_x/restitution`: `float` = `0.0`
- `angular_limit_x/damping`: `float` = `1.0`
- `angular_limit_x/force_limit`: `float` = `0.0`
- `angular_limit_x/erp`: `float` = `0.5`
- `angular_limit_y/enabled`: `bool` = `true`
- `angular_limit_y/upper_angle`: `float` = `0.0`
- `angular_limit_y/lower_angle`: `float` = `0.0`
- `angular_limit_y/softness`: `float` = `0.5`
- `angular_limit_y/restitution`: `float` = `0.0`
- `angular_limit_y/damping`: `float` = `1.0`
- `angular_limit_y/force_limit`: `float` = `0.0`
- `angular_limit_y/erp`: `float` = `0.5`
- `angular_limit_z/enabled`: `bool` = `true`
- `angular_limit_z/upper_angle`: `float` = `0.0`
- `angular_limit_z/lower_angle`: `float` = `0.0`
- `angular_limit_z/softness`: `float` = `0.5`
- `angular_limit_z/restitution`: `float` = `0.0`
- `angular_limit_z/damping`: `float` = `1.0`
- `angular_limit_z/force_limit`: `float` = `0.0`
- `angular_limit_z/erp`: `float` = `0.5`
- `angular_motor_x/enabled`: `bool` = `false`
- `angular_motor_x/target_velocity`: `float` = `0.0`
- `angular_motor_x/force_limit`: `float` = `300.0`
- `angular_motor_y/enabled`: `bool` = `false`
- `angular_motor_y/target_velocity`: `float` = `0.0`
- `angular_motor_y/force_limit`: `float` = `300.0`
- `angular_motor_z/enabled`: `bool` = `false`
- `angular_motor_z/target_velocity`: `float` = `0.0`
- `angular_motor_z/force_limit`: `float` = `300.0`
- `angular_spring_x/enabled`: `bool` = `false`
- `angular_spring_x/stiffness`: `float` = `0.0`
- `angular_spring_x/damping`: `float` = `0.0`
- `angular_spring_x/equilibrium_point`: `float` = `0.0`
- `angular_spring_y/enabled`: `bool` = `false`
- `angular_spring_y/stiffness`: `float` = `0.0`
- `angular_spring_y/damping`: `float` = `0.0`
- `angular_spring_y/equilibrium_point`: `float` = `0.0`
- `angular_spring_z/enabled`: `bool` = `false`
- `angular_spring_z/stiffness`: `float` = `0.0`
- `angular_spring_z/damping`: `float` = `0.0`
- `angular_spring_z/equilibrium_point`: `float` = `0.0`
- `angular_drive_x/torque_limit`: `float` = `3.4028235e+38`
- `angular_drive_y/torque_limit`: `float` = `3.4028235e+38`
- `angular_drive_z/torque_limit`: `float` = `3.4028235e+38`

**Enums:**
- `Param`: PARAM_LINEAR_LOWER_LIMIT=0, PARAM_LINEAR_UPPER_LIMIT=1, PARAM_LINEAR_LIMIT_SOFTNESS=2, PARAM_LINEAR_RESTITUTION=3, PARAM_LINEAR_DAMPING=4, PARAM_LINEAR_MOTOR_TARGET_VELOCITY=5, PARAM_LINEAR_MOTOR_FORCE_LIMIT=6, PARAM_LINEAR_SPRING_STIFFNESS=7, PARAM_LINEAR_SPRING_DAMPING=8, PARAM_LINEAR_SPRING_EQUILIBRIUM_POINT=9, PARAM_ANGULAR_LOWER_LIMIT=10, PARAM_ANGULAR_UPPER_LIMIT=11, PARAM_ANGULAR_LIMIT_SOFTNESS=12, PARAM_ANGULAR_DAMPING=13, PARAM_ANGULAR_RESTITUTION=14, PARAM_ANGULAR_FORCE_LIMIT=15, PARAM_ANGULAR_ERP=16, PARAM_ANGULAR_MOTOR_TARGET_VELOCITY=17, PARAM_ANGULAR_MOTOR_FORCE_LIMIT=18, PARAM_ANGULAR_SPRING_STIFFNESS=19, PARAM_ANGULAR_SPRING_DAMPING=20, PARAM_ANGULAR_SPRING_EQUILIBRIUM_POINT=21, PARAM_LINEAR_DRIVE_FORCE_LIMIT=22, PARAM_ANGULAR_DRIVE_TORQUE_LIMIT=23, PARAM_MAX=24
- `Flag`: FLAG_ENABLE_LINEAR_LIMIT=0, FLAG_ENABLE_ANGULAR_LIMIT=1, FLAG_ENABLE_LINEAR_SPRING=3, FLAG_ENABLE_ANGULAR_SPRING=2, FLAG_ENABLE_ANGULAR_MOTOR=4, FLAG_ENABLE_MOTOR=4, FLAG_ENABLE_LINEAR_MOTOR=5, FLAG_MAX=6

## `GrooveJoint2D` : `Joint2D` `[instantiable]`

**Properties:**
- `length`: `float` = `50.0`
- `initial_offset`: `float` = `25.0`

## `HeightMapShape3D` : `Shape3D` `[instantiable]`

**Properties:**
- `map_width`: `int` = `2`
- `map_depth`: `int` = `2`
- `map_data`: `PackedFloat32Array` = `PackedFloat32Array(0, 0, 0, 0)`

## `HingeJoint3D` : `Joint3D` `[instantiable]`

**Properties:**
- `params/bias`: `float` = `0.3`
- `angular_limit/enable`: `bool` = `false`
- `angular_limit/upper`: `float` = `1.5707964`
- `angular_limit/lower`: `float` = `-1.5707964`
- `angular_limit/bias`: `float` = `0.3`
- `angular_limit/softness`: `float` = `0.9`
- `angular_limit/relaxation`: `float` = `1.0`
- `motor/enable`: `bool` = `false`
- `motor/target_velocity`: `float` = `1.0`
- `motor/max_impulse`: `float` = `1.0`

**Enums:**
- `Param`: PARAM_BIAS=0, PARAM_LIMIT_UPPER=1, PARAM_LIMIT_LOWER=2, PARAM_LIMIT_BIAS=3, PARAM_LIMIT_SOFTNESS=4, PARAM_LIMIT_RELAXATION=5, PARAM_MOTOR_TARGET_VELOCITY=6, PARAM_MOTOR_MAX_IMPULSE=7, PARAM_MAX=8
- `Flag`: FLAG_USE_LIMIT=0, FLAG_ENABLE_MOTOR=1, FLAG_MAX=2

## `Joint2D` : `Node2D` `[abstract/singleton]`

**Properties:**
- `node_a`: `NodePath`
- `node_b`: `NodePath`
- `bias`: `float`
- `disable_collision`: `bool`

## `Joint3D` : `Node3D` `[abstract/singleton]`

**Properties:**
- `node_a`: `NodePath`
- `node_b`: `NodePath`
- `solver_priority`: `int`
- `exclude_nodes_from_collision`: `bool`

## `KinematicCollision2D` : `RefCounted` `[instantiable]`

## `KinematicCollision3D` : `RefCounted` `[instantiable]`

## `PhysicalBone2D` : `RigidBody2D` `[instantiable]`

**Properties:**
- `bone2d_nodepath`: `NodePath` = `NodePath("")`
- `bone2d_index`: `int` = `-1`
- `auto_configure_joint`: `bool` = `true`
- `simulate_physics`: `bool` = `false`
- `follow_bone_when_simulating`: `bool` = `false`

## `PhysicalBone3D` : `PhysicsBody3D` `[instantiable]`

**Properties:**
- `joint_type`: `int enum(None,PinJoint,ConeJoint,HingeJoint,SliderJoint,6DOFJoint)` = `0`
- `joint_offset`: `Transform3D` = `Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)`
- `joint_rotation`: `Vector3` = `Vector3(0, 0, 0)`
- `body_offset`: `Transform3D` = `Transform3D(1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)`
- `mass`: `float` = `1.0`
- `friction`: `float` = `1.0`
- `bounce`: `float` = `0.0`
- `gravity_scale`: `float` = `1.0`
- `custom_integrator`: `bool` = `false`
- `linear_damp_mode`: `int enum(Combine,Replace)` = `0`
- `linear_damp`: `float` = `0.0`
- `angular_damp_mode`: `int enum(Combine,Replace)` = `0`
- `angular_damp`: `float` = `0.0`
- `linear_velocity`: `Vector3` = `Vector3(0, 0, 0)`
- `angular_velocity`: `Vector3` = `Vector3(0, 0, 0)`
- `can_sleep`: `bool` = `true`

**Enums:**
- `DampMode`: DAMP_MODE_COMBINE=0, DAMP_MODE_REPLACE=1
- `JointType`: JOINT_TYPE_NONE=0, JOINT_TYPE_PIN=1, JOINT_TYPE_CONE=2, JOINT_TYPE_HINGE=3, JOINT_TYPE_SLIDER=4, JOINT_TYPE_6DOF=5

## `PhysicalBoneSimulator3D` : `SkeletonModifier3D` `[instantiable]`

## `PhysicsBody2D` : `CollisionObject2D` `[abstract/singleton]`

## `PhysicsBody3D` : `CollisionObject3D` `[abstract/singleton]`

**Properties:**
- `axis_lock_linear_x`: `bool`
- `axis_lock_linear_y`: `bool`
- `axis_lock_linear_z`: `bool`
- `axis_lock_angular_x`: `bool`
- `axis_lock_angular_y`: `bool`
- `axis_lock_angular_z`: `bool`

## `PhysicsMaterial` : `Resource` `[instantiable]`

**Properties:**
- `friction`: `float` = `1.0`
- `rough`: `bool` = `false`
- `bounce`: `float` = `0.0`
- `absorbent`: `bool` = `false`

## `PinJoint2D` : `Joint2D` `[instantiable]`

**Properties:**
- `softness`: `float` = `0.0`
- `angular_limit_enabled`: `bool` = `false`
- `angular_limit_lower`: `float` = `0.0`
- `angular_limit_upper`: `float` = `0.0`
- `motor_enabled`: `bool` = `false`
- `motor_target_velocity`: `float` = `0.0`

## `PinJoint3D` : `Joint3D` `[instantiable]`

**Properties:**
- `params/bias`: `float` = `0.3`
- `params/damping`: `float` = `1.0`
- `params/impulse_clamp`: `float` = `0.0`

**Enums:**
- `Param`: PARAM_BIAS=0, PARAM_DAMPING=1, PARAM_IMPULSE_CLAMP=2

## `RayCast2D` : `Node2D` `[instantiable]`

**Properties:**
- `enabled`: `bool` = `true`
- `exclude_parent`: `bool` = `true`
- `target_position`: `Vector2` = `Vector2(0, 50)`
- `collision_mask`: `int` = `1`
- `hit_from_inside`: `bool` = `false`
- `collide_with_areas`: `bool` = `false`
- `collide_with_bodies`: `bool` = `true`

## `RayCast3D` : `Node3D` `[instantiable]`

**Properties:**
- `enabled`: `bool` = `true`
- `exclude_parent`: `bool` = `true`
- `target_position`: `Vector3` = `Vector3(0, -1, 0)`
- `collision_mask`: `int` = `1`
- `hit_from_inside`: `bool` = `false`
- `hit_back_faces`: `bool` = `true`
- `collide_with_areas`: `bool` = `false`
- `collide_with_bodies`: `bool` = `true`
- `debug_shape_custom_color`: `Color` = `Color(0, 0, 0, 1)`
- `debug_shape_thickness`: `int` = `2`

## `RectangleShape2D` : `Shape2D` `[instantiable]`

**Properties:**
- `size`: `Vector2` = `Vector2(20, 20)`

## `RigidBody2D` : `PhysicsBody2D` `[instantiable]`

**Properties:**
- `mass`: `float` = `1.0`
- `physics_material_override`: `PhysicsMaterial`
- `gravity_scale`: `float` = `1.0`
- `center_of_mass_mode`: `int enum(Auto,Custom)` = `0`
- `center_of_mass`: `Vector2` = `Vector2(0, 0)`
- `inertia`: `float` = `0.0`
- `sleeping`: `bool` = `false`
- `can_sleep`: `bool` = `true`
- `lock_rotation`: `bool` = `false`
- `freeze`: `bool` = `false`
- `freeze_mode`: `int enum(Static,Kinematic)` = `0`
- `custom_integrator`: `bool` = `false`
- `continuous_cd`: `int enum(Disabled,Cast Ray,Cast Shape)` = `0`
- `contact_monitor`: `bool` = `false`
- `max_contacts_reported`: `int` = `0`
- `linear_velocity`: `Vector2` = `Vector2(0, 0)`
- `linear_damp_mode`: `int enum(Combine,Replace)` = `0`
- `linear_damp`: `float` = `0.0`
- `angular_velocity`: `float` = `0.0`
- `angular_damp_mode`: `int enum(Combine,Replace)` = `0`
- `angular_damp`: `float` = `0.0`
- `constant_force`: `Vector2` = `Vector2(0, 0)`
- `constant_torque`: `float` = `0.0`

**Enums:**
- `FreezeMode`: FREEZE_MODE_STATIC=0, FREEZE_MODE_KINEMATIC=1
- `CenterOfMassMode`: CENTER_OF_MASS_MODE_AUTO=0, CENTER_OF_MASS_MODE_CUSTOM=1
- `DampMode`: DAMP_MODE_COMBINE=0, DAMP_MODE_REPLACE=1
- `CCDMode`: CCD_MODE_DISABLED=0, CCD_MODE_CAST_RAY=1, CCD_MODE_CAST_SHAPE=2

**Signals:** `body_shape_entered(body_rid: RID, body: Node, body_shape_index: int, local_shape_index: int)`, `body_shape_exited(body_rid: RID, body: Node, body_shape_index: int, local_shape_index: int)`, `body_entered(body: Node)`, `body_exited(body: Node)`, `sleeping_state_changed()`

## `RigidBody3D` : `PhysicsBody3D` `[instantiable]`

**Properties:**
- `mass`: `float` = `1.0`
- `physics_material_override`: `PhysicsMaterial`
- `gravity_scale`: `float` = `1.0`
- `center_of_mass_mode`: `int enum(Auto,Custom)` = `0`
- `center_of_mass`: `Vector3` = `Vector3(0, 0, 0)`
- `inertia`: `Vector3` = `Vector3(0, 0, 0)`
- `sleeping`: `bool` = `false`
- `can_sleep`: `bool` = `true`
- `lock_rotation`: `bool` = `false`
- `freeze`: `bool` = `false`
- `freeze_mode`: `int enum(Static,Kinematic)` = `0`
- `custom_integrator`: `bool` = `false`
- `continuous_cd`: `bool` = `false`
- `contact_monitor`: `bool` = `false`
- `max_contacts_reported`: `int` = `0`
- `linear_velocity`: `Vector3` = `Vector3(0, 0, 0)`
- `linear_damp_mode`: `int enum(Combine,Replace)` = `0`
- `linear_damp`: `float` = `0.0`
- `angular_velocity`: `Vector3` = `Vector3(0, 0, 0)`
- `angular_damp_mode`: `int enum(Combine,Replace)` = `0`
- `angular_damp`: `float` = `0.0`
- `constant_force`: `Vector3` = `Vector3(0, 0, 0)`
- `constant_torque`: `Vector3` = `Vector3(0, 0, 0)`

**Enums:**
- `FreezeMode`: FREEZE_MODE_STATIC=0, FREEZE_MODE_KINEMATIC=1
- `CenterOfMassMode`: CENTER_OF_MASS_MODE_AUTO=0, CENTER_OF_MASS_MODE_CUSTOM=1
- `DampMode`: DAMP_MODE_COMBINE=0, DAMP_MODE_REPLACE=1

**Signals:** `body_shape_entered(body_rid: RID, body: Node, body_shape_index: int, local_shape_index: int)`, `body_shape_exited(body_rid: RID, body: Node, body_shape_index: int, local_shape_index: int)`, `body_entered(body: Node)`, `body_exited(body: Node)`, `sleeping_state_changed()`

## `SegmentShape2D` : `Shape2D` `[instantiable]`

**Properties:**
- `a`: `Vector2` = `Vector2(0, 0)`
- `b`: `Vector2` = `Vector2(0, 10)`

## `SeparationRayShape2D` : `Shape2D` `[instantiable]`

**Properties:**
- `length`: `float` = `20.0`
- `slide_on_slope`: `bool` = `false`

## `SeparationRayShape3D` : `Shape3D` `[instantiable]`

**Properties:**
- `length`: `float` = `1.0`
- `slide_on_slope`: `bool` = `false`

## `Shape2D` : `Resource` `[abstract/singleton]`

**Properties:**
- `custom_solver_bias`: `float`

## `Shape3D` : `Resource` `[abstract/singleton]`

**Properties:**
- `custom_solver_bias`: `float`
- `margin`: `float`

## `ShapeCast2D` : `Node2D` `[instantiable]`

**Properties:**
- `enabled`: `bool` = `true`
- `shape`: `Shape2D`
- `exclude_parent`: `bool` = `true`
- `target_position`: `Vector2` = `Vector2(0, 50)`
- `margin`: `float` = `0.0`
- `max_results`: `int` = `32`
- `collision_mask`: `int` = `1`
- `collision_result`: `Array` = `[]`
- `collide_with_areas`: `bool` = `false`
- `collide_with_bodies`: `bool` = `true`

## `ShapeCast3D` : `Node3D` `[instantiable]`

**Properties:**
- `enabled`: `bool` = `true`
- `shape`: `Shape3D`
- `exclude_parent`: `bool` = `true`
- `target_position`: `Vector3` = `Vector3(0, -1, 0)`
- `margin`: `float` = `0.0`
- `max_results`: `int` = `32`
- `collision_mask`: `int` = `1`
- `collision_result`: `Array` = `[]`
- `collide_with_areas`: `bool` = `false`
- `collide_with_bodies`: `bool` = `true`
- `debug_shape_custom_color`: `Color` = `Color(0, 0, 0, 1)`

## `SliderJoint3D` : `Joint3D` `[instantiable]`

**Properties:**
- `linear_limit/upper_distance`: `float` = `1.0`
- `linear_limit/lower_distance`: `float` = `-1.0`
- `linear_limit/softness`: `float` = `1.0`
- `linear_limit/restitution`: `float` = `0.7`
- `linear_limit/damping`: `float` = `1.0`
- `linear_motion/softness`: `float` = `1.0`
- `linear_motion/restitution`: `float` = `0.7`
- `linear_motion/damping`: `float` = `0.0`
- `linear_ortho/softness`: `float` = `1.0`
- `linear_ortho/restitution`: `float` = `0.7`
- `linear_ortho/damping`: `float` = `1.0`
- `angular_limit/upper_angle`: `float` = `0.0`
- `angular_limit/lower_angle`: `float` = `0.0`
- `angular_limit/softness`: `float` = `1.0`
- `angular_limit/restitution`: `float` = `0.7`
- `angular_limit/damping`: `float` = `0.0`
- `angular_motion/softness`: `float` = `1.0`
- `angular_motion/restitution`: `float` = `0.7`
- `angular_motion/damping`: `float` = `1.0`
- `angular_ortho/softness`: `float` = `1.0`
- `angular_ortho/restitution`: `float` = `0.7`
- `angular_ortho/damping`: `float` = `1.0`

**Enums:**
- `Param`: PARAM_LINEAR_LIMIT_UPPER=0, PARAM_LINEAR_LIMIT_LOWER=1, PARAM_LINEAR_LIMIT_SOFTNESS=2, PARAM_LINEAR_LIMIT_RESTITUTION=3, PARAM_LINEAR_LIMIT_DAMPING=4, PARAM_LINEAR_MOTION_SOFTNESS=5, PARAM_LINEAR_MOTION_RESTITUTION=6, PARAM_LINEAR_MOTION_DAMPING=7, PARAM_LINEAR_ORTHOGONAL_SOFTNESS=8, PARAM_LINEAR_ORTHOGONAL_RESTITUTION=9, PARAM_LINEAR_ORTHOGONAL_DAMPING=10, PARAM_ANGULAR_LIMIT_UPPER=11, PARAM_ANGULAR_LIMIT_LOWER=12, PARAM_ANGULAR_LIMIT_SOFTNESS=13, PARAM_ANGULAR_LIMIT_RESTITUTION=14, PARAM_ANGULAR_LIMIT_DAMPING=15, PARAM_ANGULAR_MOTION_SOFTNESS=16, PARAM_ANGULAR_MOTION_RESTITUTION=17, PARAM_ANGULAR_MOTION_DAMPING=18, PARAM_ANGULAR_ORTHOGONAL_SOFTNESS=19, PARAM_ANGULAR_ORTHOGONAL_RESTITUTION=20, PARAM_ANGULAR_ORTHOGONAL_DAMPING=21, PARAM_MAX=22

## `SoftBody3D` : `MeshInstance3D` `[instantiable]`

**Properties:**
- `collision_layer`: `int` = `1`
- `collision_mask`: `int` = `1`
- `parent_collision_ignore`: `NodePath` = `NodePath("")`
- `simulation_precision`: `int` = `5`
- `total_mass`: `float` = `1.0`
- `linear_stiffness`: `float` = `0.5`
- `shrinking_factor`: `float` = `0.0`
- `pressure_coefficient`: `float` = `0.0`
- `damping_coefficient`: `float` = `0.01`
- `drag_coefficient`: `float` = `0.0`
- `ray_pickable`: `bool` = `true`
- `disable_mode`: `int enum(Remove,KeepActive)` = `0`

**Enums:**
- `DisableMode`: DISABLE_MODE_REMOVE=0, DISABLE_MODE_KEEP_ACTIVE=1

## `SphereShape3D` : `Shape3D` `[instantiable]`

**Properties:**
- `radius`: `float` = `0.5`

## `SpringArm3D` : `Node3D` `[instantiable]`

**Properties:**
- `collision_mask`: `int` = `1`
- `shape`: `Shape3D`
- `spring_length`: `float` = `1.0`
- `margin`: `float` = `0.01`

## `StaticBody2D` : `PhysicsBody2D` `[instantiable]`

**Properties:**
- `physics_material_override`: `PhysicsMaterial`
- `constant_linear_velocity`: `Vector2` = `Vector2(0, 0)`
- `constant_angular_velocity`: `float` = `0.0`

## `StaticBody3D` : `PhysicsBody3D` `[instantiable]`

**Properties:**
- `physics_material_override`: `PhysicsMaterial`
- `constant_linear_velocity`: `Vector3` = `Vector3(0, 0, 0)`
- `constant_angular_velocity`: `Vector3` = `Vector3(0, 0, 0)`

## `VehicleBody3D` : `RigidBody3D` `[instantiable]`

**Properties:**
- `engine_force`: `float` = `0.0`
- `brake`: `float` = `0.0`
- `steering`: `float` = `0.0`

## `VehicleWheel3D` : `Node3D` `[instantiable]`

**Properties:**
- `engine_force`: `float` = `0.0`
- `brake`: `float` = `0.0`
- `steering`: `float` = `0.0`
- `use_as_traction`: `bool` = `false`
- `use_as_steering`: `bool` = `false`
- `wheel_roll_influence`: `float` = `0.1`
- `wheel_radius`: `float` = `0.5`
- `wheel_rest_length`: `float` = `0.15`
- `wheel_friction_slip`: `float` = `10.5`
- `suspension_travel`: `float` = `0.2`
- `suspension_stiffness`: `float` = `5.88`
- `suspension_max_force`: `float` = `6000.0`
- `damping_compression`: `float` = `0.83`
- `damping_relaxation`: `float` = `0.88`

## `WorldBoundaryShape2D` : `Shape2D` `[instantiable]`

**Properties:**
- `normal`: `Vector2` = `Vector2(0, -1)`
- `distance`: `float` = `0.0`

## `WorldBoundaryShape3D` : `Shape3D` `[instantiable]`

**Properties:**
- `plane`: `Plane` = `Plane(0, 1, 0, 0)`


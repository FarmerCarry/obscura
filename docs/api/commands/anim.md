# Daemon Commands: `anim.*`

Namespace `anim` exposes **9** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `anim.create_library` `[mutates_project]`

Create or attach an AnimationLibrary on an AnimationPlayer in a .tscn or as a standalone .tres.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | res:// path to .tscn scene containing an AnimationPlayer. |
| `node_path` | `string` | no | Node path to the AnimationPlayer (default '.'). |
| `library_name` | `string` | no | Library name on AnimationPlayer (default '' for default library). |
| `resource_path` | `string` | no | Optional standalone res:// path to save/load the AnimationLibrary .tres. |
| `replace` | `boolean` | no | Replace an existing library of the same name (default false). |

```json
{"cmd":"anim.create_library","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `anim.create` `[mutates_project]`

Create or update an Animation in an AnimationPlayer library or standalone .tres with length, loop_mode, and step.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | res:// path to .tscn scene containing an AnimationPlayer. |
| `node_path` | `string` | no | Node path to the AnimationPlayer (default '.'). |
| `library_name` | `string` | no | Library name (default ''). |
| `animation_name` | `string` | no | Animation name (or 'lib/anim'). |
| `resource_path` | `string` | no | Standalone res:// path to an Animation .tres (alternative to scene_path). |
| `length` | `number` | no | Animation length in seconds (default 1.0). |
| `loop_mode` | `string (none|linear|pingpong)` | no | Loop mode: none, linear, or pingpong. |
| `step` | `number` | no | Timeline step in seconds (default 1/30). |
| `replace` | `boolean` | no | Overwrite existing animation if present (default true). |

```json
{"cmd":"anim.create","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `anim.add_track` `[mutates_project]`

Add a typed track (value, 3D TRS, blend_shape, method, bezier, audio, animation) to an Animation.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | res:// path to .tscn scene. |
| `node_path` | `string` | no | Node path to the AnimationPlayer (default '.'). |
| `library_name` | `string` | no | Library name (default ''). |
| `animation_name` | `string` | no | Animation name. |
| `resource_path` | `string` | no | Standalone Animation .tres path. |
| `type` | `string (value|position_3d|rotation_3d|scale_3d|blend_shape|method|bezier|audio|animation)` | no | Track type. |
| `path` | `string` | yes | Target NodePath (e.g. 'Sprite2D:position' or 'MeshInstance3D'). |
| `update_mode` | `string (continuous|discrete|capture)` | no | Value track update mode. |
| `interpolation` | `string (nearest|linear|cubic|linear_angle|cubic_angle|makima|makima_angle)` | no | Interpolation mode. |
| `loop_wrap` | `boolean` | no | Enable loop wrap interpolation (default true). |
| `enabled` | `boolean` | no | Enable track (default true). |
| `at_pos` | `integer` | no | Optional track insertion index (-1 appends). |
| `use_blend` | `boolean` | no | Enable audio track blending (audio tracks only). |

```json
{"cmd":"anim.add_track","args":{"path":"res://scenes/main.tscn"}}
```

## `anim.set_keyframes` `[mutates_project]`

Insert declarative keyframes on an Animation track with automatic typed Variant conversion from JSON.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | res:// path to .tscn scene. |
| `node_path` | `string` | no | Node path to the AnimationPlayer (default '.'). |
| `library_name` | `string` | no | Library name (default ''). |
| `animation_name` | `string` | no | Animation name. |
| `resource_path` | `string` | no | Standalone Animation .tres path. |
| `track_index` | `integer` | no | Zero-based track index. |
| `track_path` | `string` | no | Track NodePath (alternative to track_index). |
| `track_type` | `string (value|position_3d|rotation_3d|scale_3d|blend_shape|method|bezier|audio|animation)` | no | Optional track type disambiguator when using track_path. |
| `value_type` | `string` | no | Optional explicit Variant type hint (Vector2, Vector3, Quaternion, Color, float, int, bool, etc.). |
| `clear_existing` | `boolean` | no | Clear existing keyframes on this track before inserting (default false). |
| `keyframes` | `array<object>` | yes | Array of declarative keyframes. |

```json
{"cmd":"anim.set_keyframes","args":{"keyframes":[{"time":0.0,"value":0.0}]}}
```

## `anim.bake_linear` `[mutates_project]`

Bake TRS, blend-shape, and value tracks into sampled linear keyframes at a fixed FPS.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | res:// path to .tscn scene. |
| `node_path` | `string` | no | Node path to the AnimationPlayer (default '.'). |
| `library_name` | `string` | no | Library name (default ''). |
| `animation_name` | `string` | no | Animation name. |
| `resource_path` | `string` | no | Standalone Animation .tres path. |
| `fps` | `number` | no | Sampling rate in frames per second (default 30.0). |
| `bake_trs` | `boolean` | no | Bake position/rotation/scale 3D tracks (default true). |
| `bake_blend_shape` | `boolean` | no | Bake blend shape tracks (default true). |
| `bake_value` | `boolean` | no | Bake value tracks (default true). |

```json
{"cmd":"anim.bake_linear","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `anim.optimize` `[mutates_project]`

Optimize an Animation by pruning redundant keyframes within velocity/angular error tolerances.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | res:// path to .tscn scene. |
| `node_path` | `string` | no | Node path to the AnimationPlayer (default '.'). |
| `library_name` | `string` | no | Library name (default ''). |
| `animation_name` | `string` | no | Animation name. |
| `resource_path` | `string` | no | Standalone Animation .tres path. |
| `allowed_velocity_err` | `number` | no | Allowed linear velocity error (default 0.01). |
| `allowed_angular_err` | `number` | no | Allowed angular error (default 0.01). |
| `precision` | `integer` | no | Precision factor (default 3). |

```json
{"cmd":"anim.optimize","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `anim.cleanup` `[mutates_project]`

Clean up broken tracks, incompatible key types, empty tracks, and out-of-range keys.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | res:// path to .tscn scene. |
| `node_path` | `string` | no | Node path to the AnimationPlayer (default '.'). |
| `library_name` | `string` | no | Library name (default ''). |
| `animation_name` | `string` | no | Animation name (omit if cleanup_all is true). |
| `resource_path` | `string` | no | Standalone Animation .tres path. |
| `cleanup_all` | `boolean` | no | Clean all animations on the AnimationPlayer (default false). |
| `remove_invalid_tracks` | `boolean` | no | Remove missing-target and empty tracks (default true). |
| `remove_invalid_keys` | `boolean` | no | Remove keys whose Variant type does not match target property (default true). |
| `trim_head` | `boolean` | no | Trim keys before t=0 (default false). |
| `trim_end` | `boolean` | no | Trim keys after animation length (default false). |

```json
{"cmd":"anim.cleanup","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```

## `anim.create_reset` `[mutates_project]`

Synthesize or update the RESET animation on an AnimationPlayer from animated tracks and scene rest values.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | res:// path to .tscn scene containing an AnimationPlayer. |
| `node_path` | `string` | no | Node path to the AnimationPlayer (default '.'). |
| `library_name` | `string` | no | Optional source animation library name. |
| `animation_name` | `string` | no | Optional source animation name (omit to synthesize RESET across all animations). |
| `use_current_node_values` | `boolean` | no | Sample current scene node values for RESET keys before falling back to key 0 (default true). |

```json
{"cmd":"anim.create_reset","args":{"scene_path":"res://scenes/main.tscn"}}
```

## `anim.inspect`

Inspect an Animation (or all libraries on an AnimationPlayer) returning all tracks and keyframes as legible JSON.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | res:// path to .tscn scene. |
| `node_path` | `string` | no | Node path to the AnimationPlayer (default '.'). |
| `library_name` | `string` | no | Library name (default ''). |
| `animation_name` | `string` | no | Animation name (omit with scene_path to inspect all libraries/animations). |
| `resource_path` | `string` | no | Standalone Animation or AnimationLibrary .tres path. |

```json
{"cmd":"anim.inspect","args":{"scene_path":"res://scenes/main.tscn","node_path":"NodeName"}}
```


# Daemon Commands: `sim.*`

Namespace `sim` exposes **8** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `sim.start`

Load and instantiate a scene inside an isolated offscreen SubViewport with own World3D and run _ready().

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | yes | Scene resource path (res://... or absolute path). |
| `viewport_size` | `array<integer>` | no | Offscreen SubViewport size [width, height] (default [640, 360]). |
| `seed` | `integer` | no | Optional deterministic RNG seed passed to Math::seed(). |
| `transparent_bg` | `boolean` | no | Enable transparent SubViewport background (default false). |

```json
{"cmd":"sim.start","args":{"scene_path":"res://scenes/main.tscn"}}
```

## `sim.step`

Advance the live simulation by deterministic unlocked physics/process ticks with optional scheduled inputs.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `ticks` | `integer` | no | Number of fixed ticks to execute (default 1). |
| `fixed_dt` | `number` | no | Fixed timestep in seconds per tick (default 1/60). |
| `inputs` | `array<object>` | no | Scheduled input events [{tick, type, action?, keycode?, pressed?, position?, relative?, button?, strength?}]. |

```json
{"cmd":"sim.step","args":{"ticks":60,"fixed_dt":0.0166667}}
```

## `sim.step_and_capture` `[requires_gpu]`

Optionally start/restart a scene, step unlocked physics ticks, and capture offscreen GPU rgb/depth/normal/node_id_mask PNGs.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `scene_path` | `string` | no | Optional scene path to start if not started (or when restart=true). |
| `restart` | `boolean` | no | Force restarting scene_path even if already running (default false). |
| `viewport_size` | `array<integer>` | no | Offscreen SubViewport size [width, height] (default [640, 360]). |
| `seed` | `integer` | no | Optional deterministic RNG seed. |
| `transparent_bg` | `boolean` | no | Enable transparent SubViewport background (default false). |
| `ticks` | `integer` | no | Number of fixed ticks to run before capturing (default 0). |
| `fixed_dt` | `number` | no | Fixed timestep per tick (default 1/60). |
| `inputs` | `array<object>` | no | Scheduled inputs to inject during ticks. |
| `captures` | `array<string>` | no | Buffers to capture (default ['rgb']). |
| `output_dir` | `string` | no | Output directory (absolute or res:// path). |
| `prefix` | `string` | no | Filename prefix for captured PNGs (default 'frame'). |
| `camera_path` | `string` | no | Optional Camera3D node path inside the simulated scene to activate for capture. |
| `camera_transform` | `any` | no | Optional temporary Transform3D or {position, look_at?, rotation_degrees?} override for active Camera3D. |
| `depth_near` | `number` | no | Optional near plane override for linearized depth pass. |
| `depth_far` | `number` | no | Optional far plane override for linearized depth pass. |

```json
{"cmd":"sim.step_and_capture","args":{"scene_path":"res://scenes/main.tscn","restart":true}}
```

## `sim.stop`

Stop the running simulation and free its offscreen SubViewport and scene nodes cleanly.

_No arguments (`args: {}`)._

```json
{"cmd":"sim.stop","args":{}}
```

## `sim.query_tree`

Inspect the live simulated scene tree hierarchy with transforms, visibility, scripts, and properties.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `root_path` | `string` | no | Optional subtree root path (default '.'). |
| `max_depth` | `integer` | no | Maximum traversal depth (default 16). |
| `properties` | `array<string>` | no | Optional property names to include per node. |

```json
{"cmd":"sim.query_tree","args":{"root_path":"value","max_depth":0}}
```

## `sim.query_node`

Read live transforms, velocity, script variables, and selected properties of a simulated node.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `node_path` | `string` | yes | Relative path to node inside simulated scene (default '.'). |
| `properties` | `array<string>` | no | Additional properties to read. |

```json
{"cmd":"sim.query_node","args":{"node_path":"NodeName"}}
```

## `sim.query_physics`

Execute a live 2D or 3D raycast or point query against the simulated viewport's physics space.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `space` | `string` | no | Physics space: '3d' or '2d' (default '3d'). |
| `query_type` | `string` | no | Query type: 'ray' or 'point' (default 'ray'). |
| `from` | `array<number>` | no | Ray start point [x,y,z] or [x,y]. |
| `to` | `array<number>` | no | Ray end point [x,y,z] or [x,y]. |
| `position` | `array<number>` | no | Point query position [x,y,z] or [x,y]. |
| `collision_mask` | `integer` | no | Collision bitmask (default 0xFFFFFFFF). |
| `collide_with_bodies` | `boolean` | no | Collide with physics bodies (default true). |
| `collide_with_areas` | `boolean` | no | Collide with areas (default false). |
| `hit_from_inside` | `boolean` | no | Allow raycast hits starting inside shapes (default false). |
| `max_results` | `integer` | no | Max results for point queries (default 32). |

```json
{"cmd":"sim.query_physics","args":{"space":"value","query_type":"value"}}
```

## `sim.eval`

Evaluate a GDScript Expression or call a method on a live simulated node.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `node_path` | `string` | no | Target node path (default '.'). |
| `expression` | `string` | no | Godot Expression string evaluated with target node as base. |
| `method` | `string` | no | Method name to invoke directly on target node. |
| `args` | `array` | no | Arguments array when invoking method. |

```json
{"cmd":"sim.eval","args":{"node_path":"NodeName","expression":"value"}}
```


# Daemon Commands: `system.*`

Namespace `system` exposes **5** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `system.ping`

Health check returning daemon version, active rendering driver, PID, and project root.

_No arguments (`args: {}`)._

**Returns:** `pong`: `boolean`, `version`: `string`, `rendering_driver`: `string`, `project_root`: `string`, `pid`: `integer`

```json
{"cmd":"system.ping","args":{}}
```

## `system.schema`

Export complete single-source JSON Schema for all registered daemon commands, arguments, results, and diagnostic codes.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `domain` | `string` | no | Optional domain filter (e.g. 'scene', 'asset', 'sim') |

```json
{"cmd":"system.schema","args":{"domain":"value"}}
```

## `system.class_info`

Inspect a Godot ClassDB class (parent, properties with JSON schemas, signals, methods, enums).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `class_name` | `string` | yes | Godot ClassDB class name (e.g. 'Node3D', 'CharacterBody3D') |
| `include_inherited` | `boolean` | no | Include inherited members (default true) |

```json
{"cmd":"system.class_info","args":{"class_name":"Node3D"}}
```

## `system.list_classes`

List registered Godot ClassDB classes with optional parent, instantiable, or prefix filters.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `parent_class` | `string` | no | Only return classes inheriting from this class |
| `instantiable_only` | `boolean` | no | Only return instantiable classes |
| `prefix` | `string` | no | Optional case-sensitive class name prefix filter |

```json
{"cmd":"system.list_classes","args":{"parent_class":"value","instantiable_only":true}}
```

## `system.shutdown`

Built-in daemon command: gracefully stop a warm stdio or socket daemon and remove .godot/agent_daemon.json.

_No arguments (`args: {}`)._

**Returns:** `shutting_down`: `boolean`

```json
{"cmd":"system.shutdown","args":{}}
```


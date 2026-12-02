# Daemon Commands: `resource.*`

Namespace `resource` exposes **3** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `resource.create` `[mutates_project]`

Create a typed Godot Resource (.tres/.res) with strict ClassDB property validation.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Target resource path (e.g. 'res://materials/red.tres') |
| `class` | `string` | no | Resource ClassDB class (e.g. 'StandardMaterial3D', 'BoxMesh') |
| `type` | `string` | no | Alias for class |
| `properties` | `object` | no |  |

```json
{"cmd":"resource.create","args":{"path":"res://scenes/main.tscn"}}
```

## `resource.patch` `[mutates_project]`

Patch properties on an existing Resource (.tres/.res) with strict ClassDB validation and save.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Resource res:// path |
| `properties` | `object` | yes |  |

```json
{"cmd":"resource.patch","args":{"path":"res://scenes/main.tscn","properties":{}}}
```

## `resource.inspect`

Inspect an existing Resource's class, UID, and storage properties as JSON.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Resource res:// or uid:// path |

```json
{"cmd":"resource.inspect","args":{"path":"res://scenes/main.tscn"}}
```


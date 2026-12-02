# Daemon Commands: `scene.*`

Namespace `scene` exposes **5** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `scene.create` `[mutates_project]`

Create a new PackedScene (.tscn) with a typed root node and optional initial properties.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Target scene path (e.g. 'res://scenes/main.tscn') |
| `root_class` | `string` | no | Root node ClassDB class (default 'Node3D') |
| `root_type` | `string` | no | Alias for root_class |
| `root_name` | `string` | no | Root node name (defaults to file basename) |
| `properties` | `object` | no |  |
| `script` | `string` | no | Optional script res:// path to attach to root |
| `overwrite` | `boolean` | no | Overwrite existing scene if present (default true) |

```json
{"cmd":"scene.create","args":{"path":"res://scenes/main.tscn"}}
```

## `scene.open`

Open a .tscn scene into the active AuthoringSession cache.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Scene res:// path |

```json
{"cmd":"scene.open","args":{"path":"res://scenes/main.tscn"}}
```

## `scene.inspect`

Inspect a scene's node hierarchy, classes, scripts, groups, connections, and non-default properties.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Scene res:// path |
| `node_path` | `string` | no | Optional root subtree node path (default '.') |
| `include_properties` | `boolean` | no | Include non-default storage properties (default true) |
| `max_depth` | `integer` | no | Optional recursion depth limit (-1 for unlimited) |

```json
{"cmd":"scene.inspect","args":{"path":"res://scenes/main.tscn"}}
```

## `scene.patch` `[mutates_project]`

Atomically apply scene graph mutations (add_node, instantiate_scene, remove_node, reparent_node, set_properties, connect_signal, disconnect_signal, add_to_group) with strict ClassDB property validation.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Target scene res:// path |
| `ops` | `array<object>` | yes | Ordered list of patch ops ({op:'add_node'\|'instantiate_scene'\|'remove_node'\|'reparent_node'\|'set_properties'\|'connect_signal'\|'disconnect_signal'\|'add_to_group', ...}) |
| `save` | `boolean` | no | Save patched scene to disk immediately (default true) |

```json
{"cmd":"scene.patch","args":{"path":"res://scenes/main.tscn","ops":[{"op":"add_node","parent":".","name":"Child","type":"Node3D"}]}}
```

## `scene.save` `[mutates_project]`

Save an open scene from AuthoringSession to disk (.tscn).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Scene res:// path |
| `save_as` | `string` | no | Optional destination path |

```json
{"cmd":"scene.save","args":{"path":"res://scenes/main.tscn"}}
```


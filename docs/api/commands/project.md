# Daemon Commands: `project.*`

Namespace `project` exposes **9** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `project.init` `[mutates_project]`

Initialize a Godot project.godot file in the target or active project directory.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | no | Directory path to initialize (defaults to active project root) |
| `name` | `string` | no | Project display name (application/config/name) |
| `main_scene` | `string` | no | Optional main scene path (res://...) |
| `rendering_method` | `string` | no | Optional rendering method ('forward_plus', 'mobile', 'gl_compatibility') |
| `viewport_width` | `integer` | no | Optional window/size/viewport_width |
| `viewport_height` | `integer` | no | Optional window/size/viewport_height |

```json
{"cmd":"project.init","args":{"path":"res://scenes/main.tscn","name":"Example"}}
```

## `project.get_settings`

Read one or more ProjectSettings keys (or all keys matching a prefix).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `key` | `string` | no | Single ProjectSettings key |
| `keys` | `array<string>` | no | List of ProjectSettings keys |
| `prefix` | `string` | no | Optional key prefix filter (e.g. 'application/', 'input/') |

```json
{"cmd":"project.get_settings","args":{"key":"application/config/name","keys":[]}}
```

## `project.set_settings` `[mutates_project]`

Update one or more ProjectSettings keys and persist to project.godot.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `settings` | `object` | no |  |
| `key` | `string` | no | Single setting key (alternative to settings map) |
| `value` | `any` | no | Value for single setting key |

```json
{"cmd":"project.set_settings","args":{"settings":{},"key":"application/config/name"}}
```

## `project.set_input_map` `[mutates_project]`

Define or replace an InputMap action and its input events in ProjectSettings and project.godot.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `action` | `string` | yes | Input action name (e.g. 'move_left', 'jump') |
| `deadzone` | `number` | no | Deadzone threshold (default 0.5) |
| `events` | `array<object>` | yes | Array of event specs ({type:'key', keycode:'W'\|int}, {type:'mouse_button', button_index:1}, {type:'joypad_button', button_index:0}, {type:'joypad_motion', axis:0, axis_value:1.0}) |

```json
{"cmd":"project.set_input_map","args":{"action":"move_right","events":[{"type":"key","keycode":"D"}]}}
```

## `project.add_autoload` `[mutates_project]`

Register a script or scene autoload singleton in project.godot.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `name` | `string` | yes | Autoload singleton name |
| `path` | `string` | yes | res:// path to script or scene |
| `singleton` | `boolean` | no | Enable singleton prefix '*' (default true) |

```json
{"cmd":"project.add_autoload","args":{"name":"Example","path":"res://scenes/main.tscn"}}
```

## `project.export_preset_upsert` `[mutates_project]`

Create or update an export preset in export_presets.cfg with automatic local template discovery.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `name` | `string` | yes | Preset name (e.g. 'Windows Desktop') |
| `platform` | `string` | no | Platform name (default 'Windows Desktop') |
| `export_path` | `string` | no | Default output executable/pack path |
| `runnable` | `boolean` | no | Mark preset as runnable (default true) |
| `embed_pck` | `boolean` | no | Embed PCK in executable (binary_format/embed_pck, default true) |
| `options` | `object` | no |  |
| `include_filter` | `string` | no | Comma-separated include filters |
| `exclude_filter` | `string` | no | Comma-separated exclude filters |

```json
{"cmd":"project.export_preset_upsert","args":{"name":"Example"}}
```

## `project.export` `[mutates_project]`

Export a standalone runnable binary using headless EditorExport and return {kind:'export_bin', path}.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `preset` | `string` | yes | Export preset name |
| `output_path` | `string` | no | Output executable path (defaults to preset export_path) |
| `path` | `string` | no | Alias for output_path |
| `debug` | `boolean` | no | Export debug build (default true; false for release) |

```json
{"cmd":"project.export","args":{"preset":"Windows Desktop"}}
```

## `project.export_pack` `[mutates_project]`

Export a standalone .pck resource pack using headless EditorExport.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `preset` | `string` | yes | Export preset name |
| `output_path` | `string` | no | Output .pck file path |
| `path` | `string` | no | Alias for output_path |
| `debug` | `boolean` | no | Debug pack (default true) |

```json
{"cmd":"project.export_pack","args":{"preset":"Windows Desktop"}}
```

## `project.export_zip` `[mutates_project]`

Export a standalone .zip resource pack using headless EditorExport.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `preset` | `string` | yes | Export preset name |
| `output_path` | `string` | no | Output .zip file path |
| `path` | `string` | no | Alias for output_path |
| `debug` | `boolean` | no | Debug zip (default true) |

```json
{"cmd":"project.export_zip","args":{"preset":"Windows Desktop"}}
```


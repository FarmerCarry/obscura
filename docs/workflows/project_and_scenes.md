# Workflow: Project Init, Scenes, Resources & Scripts (`docs/workflows/project_and_scenes.md`)

API references: `docs/api/commands/project.md`, `docs/api/commands/scene.md`, `docs/api/commands/resource.md`, `docs/api/commands/script.md`.

## 1. Initialize Project, Settings, Input Map & Autoloads

Run as one atomic `DaemonRequest`:

```json
{
  "id": "init-project",
  "atomic": true,
  "ops": [
    {
      "cmd": "project.init",
      "args": {
        "name": "DemoGame",
        "main_scene": "res://scenes/main.tscn",
        "rendering_method": "forward_plus",
        "viewport_width": 1280,
        "viewport_height": 720
      }
    },
    {
      "cmd": "project.set_settings",
      "args": {
        "settings": {
          "application/run/main_scene": "res://scenes/main.tscn",
          "physics/3d/default_gravity": 9.8
        }
      }
    },
    {
      "cmd": "project.set_input_map",
      "args": {
        "action": "move_right",
        "deadzone": 0.2,
        "events": [
          {"type": "key", "keycode": "D"},
          {"type": "key", "keycode": "Right"}
        ]
      }
    },
    {
      "cmd": "script.create",
      "args": {
        "path": "res://scripts/game_state.gd",
        "content": "extends Node\nvar score: int = 0\n",
        "validate": true
      }
    },
    {
      "cmd": "project.add_autoload",
      "args": {
        "name": "GameState",
        "path": "res://scripts/game_state.gd",
        "singleton": true
      }
    }
  ]
}
```
- Read settings via `project.get_settings` with `key`, `keys`, or `prefix` (e.g. `{"cmd":"project.get_settings","args":{"prefix":"application/"}}`).
- `project.set_settings` accepts either `settings: {k: v, ...}` or single `key` + `value`.

## 2. Create & Patch Resources (`.tres`)

```json
{"cmd": "resource.create", "args": {"path": "res://assets/crate_mesh.tres", "class": "BoxMesh", "properties": {"size": [1.2, 1.2, 1.2]}}}
```
```json
{"cmd": "resource.create", "args": {"path": "res://assets/crate_mat.tres", "class": "StandardMaterial3D", "properties": {"albedo_color": [0.92, 0.42, 0.14, 1.0], "roughness": 0.4}}}
```
```json
{"cmd": "resource.patch", "args": {"path": "res://assets/crate_mat.tres", "properties": {"metallic": 0.2}}}
```
```json
{"cmd": "resource.inspect", "args": {"path": "res://assets/crate_mat.tres"}}
```

## 3. Create, Patch & Inspect Scenes (`.tscn`)

```json
{"cmd": "scene.create", "args": {"path": "res://scenes/main.tscn", "root_class": "Node3D", "root_name": "Main", "overwrite": true}}
```

`scene.patch` applies an ordered `ops` array with strict `ClassDB` validation and saves immediately (`save: true` default). All 8 supported patch op shapes:

| `op` | Exact Fields | Notes |
| :--- | :--- | :--- |
| `add_node` | `parent` (default `"."`), `type` (or `class`), `name?`, `script?`, `properties?`, `groups?` | Sets owner to scene root automatically. |
| `instantiate_scene` | `parent` (default `"."`), `scene` (or `scene_path`, accepts `res://` or `uid://`), `name?`, `properties?` | Instances child `PackedScene`. |
| `remove_node` | `node` (or `path`) | Cannot remove root `"."`. |
| `reparent_node` | `node` (or `path`), `new_parent` (or `parent`) | Updates owner recursively. |
| `set_properties` | `node` (or `path`, default `"."`), `properties` (`object`) | Applies `script` first so `@export` vars validate in the same op. |
| `connect_signal` | `from` (or `source`, default `"."`), `to` (or `target`, default `"."`), `signal`, `method`, `flags?` | Persists with `CONNECT_PERSIST`. |
| `disconnect_signal` | `from` (or `source`), `to` (or `target`), `signal`, `method` | Removes persistent connection. |
| `add_to_group` | `node` (or `path`), `group` (or `groups`: array) | Marks persistent group membership. |

Canonical `scene.patch` example:

```json
{
  "cmd": "scene.patch",
  "args": {
    "path": "res://scenes/main.tscn",
    "ops": [
      {"op": "add_node", "parent": ".", "name": "Sun", "type": "DirectionalLight3D", "properties": {"rotation_degrees": [-45.0, 30.0, 0.0], "shadow_enabled": true}},
      {"op": "add_node", "parent": ".", "name": "Camera3D", "type": "Camera3D", "properties": {"position": [0.0, 3.0, 6.0], "current": true}},
      {"op": "add_node", "parent": ".", "name": "Crate", "type": "RigidBody3D", "properties": {"position": [0.0, 2.0, 0.0]}},
      {"op": "add_node", "parent": "Crate", "name": "Mesh", "type": "MeshInstance3D", "properties": {"mesh": "res://assets/crate_mesh.tres", "surface_material_override/0": "res://assets/crate_mat.tres"}},
      {"op": "add_node", "parent": "Crate", "name": "Col", "type": "CollisionShape3D", "properties": {"shape": {"class": "BoxShape3D", "properties": {"size": [1.2, 1.2, 1.2]}}}},
      {"op": "add_to_group", "node": "Crate", "group": "dynamic_props"}
    ],
    "save": true
  }
}
```
Inspect hierarchy & non-default properties:
```json
{"cmd": "scene.inspect", "args": {"path": "res://scenes/main.tscn", "include_properties": true, "max_depth": 4}}
```

## 4. Create, Patch & Compile-Validate Scripts and Shaders

`script.create`, `script.patch`, and `script.validate` invoke Godot's real `GDScriptParser`/`Analyzer`/`Compiler` and `ShaderLanguage`.
> **Batching note:** Create a new `.gd` file via `script.create` in its own request **before** a subsequent `scene.patch` attaches that script path (`"script": "res://scripts/..."`), otherwise `ResourceLoader` may return `RESOURCE_NOT_FOUND` within the same atomic batch.

```json
{
  "cmd": "script.create",
  "args": {
    "path": "res://scripts/player.gd",
    "content": "extends CharacterBody3D\n\nfunc _physics_process(_delta: float) -> void:\n\tvelocity.x = 3.0 if Input.is_action_pressed(\"move_right\") else 0.0\n\tmove_and_slide()\n",
    "validate": true
  }
}
```
Targeted search-and-replace edit (`old_text` / `new_text`):
```json
{
  "cmd": "script.patch",
  "args": {
    "path": "res://scripts/player.gd",
    "edits": [{"old_text": "velocity.x = 3.0", "new_text": "velocity.x = 5.0"}],
    "validate": true
  }
}
```
Validate inline or on-disk GDScript / `.gdshader`:
```json
{"cmd": "script.validate", "args": {"path": "res://scripts/player.gd"}}
```
```json
{"cmd": "script.validate", "args": {"language": "gdshader", "content": "shader_type spatial;\nvoid fragment() { ALBEDO = vec3(0.2, 0.7, 0.9); }\n"}}
```
On failure, check `diagnostics[0]` (`GDSCRIPT_COMPILE_ERROR` or `SHADER_COMPILE_ERROR` with exact `target: "<path>:<line>"` and `message`).

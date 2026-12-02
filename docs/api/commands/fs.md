# Daemon Commands: `fs.*`

Namespace `fs` exposes **8** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `fs.move` `[mutates_project]`

Reference-safe move of a file or directory (moves .import/.uid sidecars, preserves UIDs, rewrites .tscn/.tres dependencies and project.godot settings).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `from` | `string` | yes | Source res:// path (file or directory). |
| `to` | `string` | yes | Destination res:// path. |
| `overwrite` | `boolean` | no | Overwrite existing destination file if present (default false). |

```json
{"cmd":"fs.move","args":{"from":"res://scenes/main.tscn","to":"res://scenes/moved.tscn"}}
```

## `fs.rename` `[mutates_project]`

Reference-safe rename of a file or directory (preserves UIDs, updates .tscn/.tres dependencies and project.godot settings).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Source res:// path to rename. |
| `new_name` | `string` | no | New filename or folder name within the same parent directory. |
| `to` | `string` | no | Optional full destination res:// path (alternative to new_name). |
| `overwrite` | `boolean` | no | Overwrite existing destination if present (default false). |

```json
{"cmd":"fs.rename","args":{"path":"res://scenes/main.tscn"}}
```

## `fs.remove` `[mutates_project]`

Dependency-checked removal of a file or directory (refuses if referenced unless force=true; cleans .import, .uid, and .godot/imported/* artifacts).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | no | res:// path of file or directory to delete. |
| `paths` | `array<string>` | no | Optional array of res:// paths to delete together. |
| `force` | `boolean` | no | Force deletion even if referenced by other files or project.godot (default false). |

```json
{"cmd":"fs.remove","args":{"path":"res://scenes/main.tscn","paths":[]}}
```

## `fs.duplicate` `[mutates_project]`

Duplicate a file or directory with fresh UIDs and internal dependency remapping.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `from` | `string` | yes | Source res:// path to duplicate. |
| `to` | `string` | no | Optional destination res:// path (auto-generated if omitted). |
| `overwrite` | `boolean` | no | Overwrite existing destination if present (default false). |
| `deterministic_uid` | `boolean` | no | Assign deterministic SHA-256 UID to duplicated asset(s) (default true). |

```json
{"cmd":"fs.duplicate","args":{"from":"res://scenes/main.tscn"}}
```

## `fs.deps`

List outgoing dependencies of a file (with UID resolution and broken-link detection).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | res:// path of the resource or scene. |
| `recursive` | `boolean` | no | Traverse transitive dependencies (default false). |

```json
{"cmd":"fs.deps","args":{"path":"res://scenes/main.tscn"}}
```

## `fs.owners`

List all files and project.godot settings that reference a given asset (reverse dependency graph).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | res:// path of the target asset. |

```json
{"cmd":"fs.owners","args":{"path":"res://scenes/main.tscn"}}
```

## `fs.fix_deps` `[mutates_project]`

Repair broken resource paths in one file or the entire project via UID lookup and basename/path similarity matching.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | no | Optional res:// file to repair (repairs entire project if omitted). |
| `dry_run` | `boolean` | no | Preview repairs without writing files (default false). |

```json
{"cmd":"fs.fix_deps","args":{"path":"res://scenes/main.tscn","dry_run":true}}
```

## `fs.orphans`

List unreferenced (orphan) assets not referenced by any other file or project.godot.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `dir` | `string` | no | Directory scope to report orphans under (default 'res://'). |
| `exclude_root_scenes` | `boolean` | no | Exclude project.godot referenced roots such as main_scene/autoloads/icon (default true). |

```json
{"cmd":"fs.orphans","args":{"dir":"value","exclude_root_scenes":true}}
```


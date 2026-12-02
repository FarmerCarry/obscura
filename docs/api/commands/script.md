# Daemon Commands: `script.*`

Namespace `script` exposes **3** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `script.create` `[mutates_project]`

Create a .gd or .gdshader source file and optionally compile-validate it.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Target script/shader res:// path |
| `content` | `string` | no | Full source code text |
| `source` | `string` | no | Alias for content |
| `validate` | `boolean` | no | Run compiler validation after writing (default false) |

```json
{"cmd":"script.create","args":{"path":"res://scenes/main.tscn"}}
```

## `script.patch` `[mutates_project]`

Patch an existing .gd or .gdshader source file via full replacement, text edits, or append.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Script/shader res:// path |
| `content` | `string` | no | Full replacement source code |
| `edits` | `array<object>` | no | List of {old_text, new_text} replacements |
| `append` | `string` | no | Text to append to the file |
| `validate` | `boolean` | no | Run compiler validation after patching (default false) |

```json
{"cmd":"script.patch","args":{"path":"res://scenes/main.tscn"}}
```

## `script.validate`

Compile-validate a .gd script (GDScriptParser/Analyzer/Compiler) or .gdshader (ShaderLanguage) returning structured diagnostics with file:line.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | no | Script or shader res:// path |
| `content` | `string` | no | Optional inline source code to validate instead of reading from disk |
| `language` | `string` | no | Optional language override ('gdscript' or 'gdshader') |

```json
{"cmd":"script.validate","args":{"path":"res://scenes/main.tscn","content":"value"}}
```


# Daemon Commands: `asset.*`

Namespace `asset` exposes **12** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `asset.scan` `[mutates_project]`

Scan res:// headlessly, import new/changed assets, and persist .godot/uid_cache.bin.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `deterministic_uid` | `boolean` | no | Use deterministic SHA-256 63-bit UIDs derived from canonical res:// paths (default true). |
| `full` | `boolean` | no | Force full filesystem scan (default true). |

```json
{"cmd":"asset.scan","args":{"deterministic_uid":true,"full":true}}
```

## `asset.import` `[mutates_project]`

Import (or copy external src_path into res:// and import) an asset through Godot's ResourceImporter pipeline.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | Target res:// path of the asset. |
| `src_path` | `string` | no | Optional external filesystem path to copy into 'path' before importing. |
| `importer` | `string` | no | Optional explicit ResourceImporter name (e.g. 'texture', 'wav', 'scene', 'font_data_dynamic'). |
| `options` | `object` | no |  |
| `deterministic_uid` | `boolean` | no | Generate deterministic SHA-256 63-bit UID if none exists (default true). |
| `regenerate_uid` | `boolean` | no | Force regenerating UID even if .import already has one (default false). |

```json
{"cmd":"asset.import","args":{"path":"res://scenes/main.tscn"}}
```

## `asset.reimport` `[mutates_project]`

Reimport one or more res:// asset paths with optional option overrides (transactional rollback-safe).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `paths` | `array<string>` | no | Array of res:// paths to reimport. |
| `path` | `string` | no | Single res:// path fallback if 'paths' is omitted. |
| `importer` | `string` | no | Optional importer override. |
| `options` | `object` | no |  |
| `deterministic_uid` | `boolean` | no | Use deterministic SHA-256 UIDs (default true). |

```json
{"cmd":"asset.reimport","args":{"paths":[],"path":"res://scenes/main.tscn"}}
```

## `asset.get_import_options`

Inspect active importer, presets, defaults, and current .import options for an asset.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | res:// path of the asset. |
| `importer` | `string` | no | Optional importer name to inspect instead of the active one. |
| `preset` | `integer` | no | Optional preset index (default 0). |

```json
{"cmd":"asset.get_import_options","args":{"path":"res://scenes/main.tscn"}}
```

## `asset.import_options_get`

Inspect active importer, presets, defaults, and current .import options for an asset.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | res:// path of the asset. |
| `importer` | `string` | no | Optional importer name to inspect instead of the active one. |
| `preset` | `integer` | no | Optional preset index (default 0). |

```json
{"cmd":"asset.import_options_get","args":{"path":"res://scenes/main.tscn"}}
```

## `asset.set_import_options` `[mutates_project]`

Update .import options (and optional importer) for an asset and optionally reimport immediately.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | res:// path of the asset. |
| `options` | `object` | yes |  |
| `importer` | `string` | no | Optional importer name override. |
| `reimport` | `boolean` | no | Reimport immediately after writing .import (default true). |
| `deterministic_uid` | `boolean` | no | Use deterministic SHA-256 UIDs (default true). |

```json
{"cmd":"asset.set_import_options","args":{"path":"res://scenes/main.tscn","options":{}}}
```

## `asset.import_options_set` `[mutates_project]`

Update .import options (and optional importer) for an asset and optionally reimport immediately.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | res:// path of the asset. |
| `options` | `object` | yes |  |
| `importer` | `string` | no | Optional importer name override. |
| `reimport` | `boolean` | no | Reimport immediately after writing .import (default true). |
| `deterministic_uid` | `boolean` | no | Use deterministic SHA-256 UIDs (default true). |

```json
{"cmd":"asset.import_options_set","args":{"path":"res://scenes/main.tscn","options":{}}}
```

## `asset.list`

List assets in the project filesystem with type, UID, and import status.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `dir` | `string` | no | Directory to list (default 'res://'). |
| `recursive` | `boolean` | no | Recurse into subdirectories (default true). |
| `type` | `string` | no | Optional Godot resource type filter (e.g. 'CompressedTexture2D', 'PackedScene'). |
| `extension` | `string` | no | Optional file extension filter (e.g. 'png', 'glb'). |
| `include_unimported` | `boolean` | no | Include files without .import sidecars (default true). |

```json
{"cmd":"asset.list","args":{"dir":"value","recursive":true}}
```

## `asset.uid_resolve`

Bidirectional uid:// <-> res:// resolution (optionally ensuring deterministic UID assignment).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `target` | `string` | no | Either a 'uid://...' or 'res://...' string. |
| `uid` | `string` | no | Explicit 'uid://...' string to resolve to a res:// path. |
| `path` | `string` | no | Explicit 'res://...' path to resolve to a uid:// string. |
| `ensure_uid` | `boolean` | no | If resolving a path with no UID yet, assign and persist one (default false). |
| `deterministic_uid` | `boolean` | no | Use deterministic SHA-256 UID when ensuring a UID (default true). |

```json
{"cmd":"asset.uid_resolve","args":{"target":"value","uid":"uid://example"}}
```

## `asset.uid`

Bidirectional uid:// <-> res:// resolution (optionally ensuring deterministic UID assignment).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `target` | `string` | no | Either a 'uid://...' or 'res://...' string. |
| `uid` | `string` | no | Explicit 'uid://...' string to resolve to a res:// path. |
| `path` | `string` | no | Explicit 'res://...' path to resolve to a uid:// string. |
| `ensure_uid` | `boolean` | no | If resolving a path with no UID yet, assign and persist one (default false). |
| `deterministic_uid` | `boolean` | no | Use deterministic SHA-256 UID when ensuring a UID (default true). |

```json
{"cmd":"asset.uid","args":{"target":"value","uid":"uid://example"}}
```

## `asset.deps`

List outgoing dependencies of a resource or scene.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `path` | `string` | yes | res:// path of the resource. |
| `recursive` | `boolean` | no | Collect transitive dependencies (default false). |

```json
{"cmd":"asset.deps","args":{"path":"res://scenes/main.tscn"}}
```

## `asset.slice_sprite_sheet` `[mutates_project]`

Slice a sprite sheet texture by uniform grid or alpha connected-region autoslice into SpriteFrames and/or AtlasTexture sub-regions.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `texture_path` | `string` | yes | res:// path to the source sprite sheet image/texture. |
| `mode` | `string (grid|alpha|autoslice)` | no | Slicing mode: 'grid', 'alpha', or 'autoslice'. |
| `columns` | `integer` | no | Number of horizontal columns (grid mode). |
| `rows` | `integer` | no | Number of vertical rows (grid mode). |
| `frame_width` | `integer` | no | Explicit frame width in pixels (grid mode). |
| `frame_height` | `integer` | no | Explicit frame height in pixels (grid mode). |
| `offset_x` | `integer` | no | Grid X offset in pixels (default 0). |
| `offset_y` | `integer` | no | Grid Y offset in pixels (default 0). |
| `separation_x` | `integer` | no | Grid horizontal separation in pixels (default 0). |
| `separation_y` | `integer` | no | Grid vertical separation in pixels (default 0). |
| `skip_empty` | `boolean` | no | Skip fully transparent grid cells (default false). |
| `frames` | `array<integer>` | no | Optional ordered subset of grid frame indices to keep. |
| `alpha_threshold` | `number` | no | Alpha threshold for opaque pixels in alpha/autoslice mode (default 0.01). |
| `min_size` | `integer` | no | Minimum width/height in pixels for alpha regions (default 1). |
| `padding` | `integer` | no | Optional pixel padding around detected alpha regions (default 0). |
| `output_path` | `string` | no | Optional res:// path (.tres/.res) to save a SpriteFrames resource. |
| `animation_name` | `string` | no | Animation name inside SpriteFrames (default 'default'). |
| `fps` | `number` | no | Animation playback FPS (default 5.0). |
| `loop` | `boolean` | no | Whether the animation loops (default true). |
| `save_atlas_dir` | `string` | no | Optional res:// directory to save individual AtlasTexture .tres files. |
| `prefix` | `string` | no | Filename prefix for saved AtlasTexture files. |

```json
{"cmd":"asset.slice_sprite_sheet","args":{"texture_path":"res://assets/sprite.png"}}
```


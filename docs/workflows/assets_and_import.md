# Workflow: Raw Asset Import, UIDs & Reference-Safe FileSystem (`docs/workflows/assets_and_import.md`)

API references: `docs/api/commands/asset.md`, `docs/api/commands/fs.md`.

## 1. Supported Raw Formats & Import Pipeline

Place raw assets inside the project tree (`res://assets/...`), then invoke `asset.scan` and/or `asset.import`:

| Extension | Importer | Output Artifact |
| :--- | :--- | :--- |
| `.png`, `.jpg`, `.webp`, `.svg` | `ResourceImporterTexture` / `ResourceImporterSVG` | `.godot/imported/<name>-<hash>.ctex` + `.import` |
| `.glb`, `.gltf`, `.fbx`, `.obj` | `ResourceImporterScene` (glTF/UFBX) / `ResourceImporterOBJ` | `.scn` / `.mesh` in `.godot/imported/` + `.import` |
| `.wav`, `.ogg`, `.mp3` | `ResourceImporterWAV` / `OggVorbis` / `MP3` | `.sample` / `.oggvorbisstr` / `.mp3str` + `.import` |
| `.ttf`, `.otf` | `ResourceImporterDynamicFont` | `.fontdata` + `.import` |
| `.csv` | `ResourceImporterCSVTranslation` | `.translation` per locale + `.import` |

### Scan & Deterministic `uid://` Import

Passing `deterministic_uid: true` derives stable SHA-256 `uid://` identifiers from the `res://` path:

```json
{
  "id": "import-assets",
  "atomic": true,
  "ops": [
    {"cmd": "asset.scan", "args": {"deterministic_uid": true, "full": true}},
    {"cmd": "asset.import", "args": {"path": "res://assets/sprite.png", "deterministic_uid": true}},
    {"cmd": "asset.import", "args": {"path": "res://assets/hero.glb", "deterministic_uid": true}},
    {"cmd": "asset.import", "args": {"path": "res://assets/sfx.wav", "deterministic_uid": true}},
    {"cmd": "asset.import", "args": {"path": "res://assets/font.ttf", "deterministic_uid": true}},
    {"cmd": "asset.import", "args": {"path": "res://assets/strings.csv", "deterministic_uid": true}}
  ]
}
```
Each `asset.import` returns `{path, uid, importer, ...}`.

## 2. Import Options, Reimport, UID Resolution & Sprite Sheet Slicing

Read and update `.import` parameters (e.g. lossless compression `compress/mode = 0`, mipmaps, 3D scene root options):

```json
{"cmd": "asset.get_import_options", "args": {"path": "res://assets/sprite.png"}}
```
```json
{"cmd": "asset.set_import_options", "args": {"path": "res://assets/sprite.png", "options": {"compress/mode": 0}, "reimport": true}}
```
Resolve `uid://` <-> `res://` round-trip or list imported assets:
```json
{"cmd": "asset.uid_resolve", "args": {"path": "res://assets/sprite.png", "ensure_uid": true, "deterministic_uid": true}}
```
```json
{"cmd": "asset.list", "args": {"dir": "res://assets", "recursive": true}}
```
Slice a sprite sheet texture into a `SpriteFrames` `.tres` resource:
```json
{
  "cmd": "asset.slice_sprite_sheet",
  "args": {
    "texture_path": "res://assets/sheet.png",
    "mode": "grid",
    "columns": 4,
    "rows": 2,
    "output_path": "res://assets/sheet_frames.tres"
  }
}
```

## 3. Reference-Safe FileSystem Mutations (`fs.*`)

**Never** use raw shell `mv`/`rm` on tracked Godot assets — broken `res://` and `uid://` links corrupt scenes. Always use `fs.*`:

- **Inspect dependency graph:**
```json
{"cmd": "fs.deps", "args": {"path": "res://scenes/main.tscn"}}
```
```json
{"cmd": "fs.owners", "args": {"path": "res://assets/sprite.png"}}
```
- **Reference-safe rename / move / duplicate** (preserves `uid://` and rewrites `.tscn`/`.tres`/`project.godot` references):
```json
{"cmd": "fs.rename", "args": {"path": "res://assets/sprite.png", "new_name": "hero_sprite.png"}}
```
```json
{"cmd": "fs.move", "args": {"from": "res://assets/hero_sprite.png", "to": "res://assets/sprites/hero.png"}}
```
```json
{"cmd": "fs.duplicate", "args": {"from": "res://assets/sfx.wav", "to": "res://assets/sfx_alt.wav"}}
```
- **Protected delete:** `fs.remove` with `force: false` (default) fails with `DEPENDENCY_CONFLICT` if any scene/resource references the target. Inspect referrers with `fs.owners` or pass `force: true` explicitly:
```json
{"cmd": "fs.remove", "args": {"path": "res://assets/sfx_alt.wav", "force": false}}
```
- **Repair broken links & find unused files:**
```json
{"cmd": "fs.fix_deps", "args": {"dry_run": true}}
```
```json
{"cmd": "fs.orphans", "args": {"dir": "res://assets"}}
```

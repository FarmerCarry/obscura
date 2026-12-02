# Workflow: Export & Standalone Executable Packaging (`docs/workflows/export_and_packaging.md`)

API reference: `docs/api/commands/project.md`.

## 1. Export Template Auto-Discovery

`project.export` automatically discovers pre-built upstream export templates in this search order:
1. `<exe_dir>/templates/<template_file>` and `<exe_dir>/../templates/<template_file>` (e.g. repo-root `templates/windows_debug_x86_64.exe` and `templates/windows_release_x86_64.exe`).
2. `<cwd>/templates/<template_file>`, `<project_root>/templates/<template_file>`, `<project_root>/../templates/<template_file>`.
3. Standard Godot user `export_templates/<version>/<template_file>`.

Ensure `application/run/main_scene` is set in `project.godot` (`project.set_settings`) before exporting so the standalone executable knows which scene to boot.

## 2. Scan Assets, Upsert Export Preset & Export Standalone Windows `.exe`

Always run `asset.scan` before `project.export` so `EditorFileSystem` indexes all authored scenes, scripts, and resources (omitting `asset.scan` causes `EXPORT_FAILED`: `"Must select at least one file to export."`):

```json
{
  "id": "export-win",
  "atomic": true,
  "ops": [
    {
      "cmd": "asset.scan",
      "args": {
        "deterministic_uid": true
      }
    },
    {
      "cmd": "project.export_preset_upsert",
      "args": {
        "name": "Windows Desktop",
        "platform": "Windows Desktop",
        "export_path": "./build/my_game.exe",
        "runnable": true,
        "embed_pck": true
      }
    },
    {
      "cmd": "project.export",
      "args": {
        "preset": "Windows Desktop",
        "output_path": "./build/my_game.exe",
        "debug": true
      }
    }
  ]
}
```
- Set `debug: false` for a release build (uses `windows_release_x86_64.exe`).
- `embed_pck: true` produces a single self-contained `.exe` (otherwise `.pck` is emitted beside the `.exe`).
- On success, `DaemonResponse.artifacts` contains `{"kind": "export_bin", "path": "..."}`.
- Non-fatal `stderr` lines from headless `EditorSettings`/timer initialization during export are harmless when `DaemonResponse.ok` is `true` and `artifacts` lists `export_bin`.
- **Tip:** Write temporary playtest captures (`sim.step_and_capture` `output_dir`) outside the project directory (or exclude them via `exclude_filter`) so `asset.scan` does not pack temporary PNGs into the `.pck`.

### Export `.pck` or `.zip` Only

```json
{"cmd": "project.export_pack", "args": {"preset": "Windows Desktop", "output_path": "./build/my_game.pck", "debug": true}}
```
```json
{"cmd": "project.export_zip", "args": {"preset": "Windows Desktop", "output_path": "./build/my_game.zip", "debug": true}}
```

## 3. Standalone `.exe` Headless Smoke Test

Always verify an exported Windows executable boots and exits cleanly with exit code `0`:

```bash
./build/my_game.exe --headless --rendering-driver dummy --quit-after 5
```
> **Windows PowerShell note:** Exported templates use the Windows GUI subsystem, so direct PowerShell invocation detaches asynchronously and leaves `$LASTEXITCODE` unset. Run synchronously to check exit code `0`:
> ```powershell
> $p = Start-Process -FilePath "./build/my_game.exe" -ArgumentList "--headless","--rendering-driver","dummy","--quit-after","5" -Wait -PassThru
> $p.ExitCode  # must be 0
> ```
> (Or invoke via Python `subprocess.run([...], check=True)`.)
Expected result:
- Process exits within ~200–500 ms with return code `0`.
- No script parse errors or missing-resource errors on `stderr`.
- If `project.export` fails with `EXPORT_FAILED`, verify:
  1. `asset.scan` (`{"deterministic_uid": true}`) ran before `project.export` so project files are indexed.
  2. `project.export_preset_upsert` created `res://export_presets.cfg` with `platform: "Windows Desktop"`.
  3. `templates/windows_debug_x86_64.exe` (or `windows_release_x86_64.exe` when `debug: false`) exists and is readable.
  4. All scenes/assets referenced by `main_scene` exist and pass `script.validate` / `fs.fix_deps`.

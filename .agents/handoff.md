# Final Project Handoff — Agent-Native Zero-GUI Godot Engine (`godot-agent`)

**Status:** Phases 1–5 Complete & Verified — All 4 Final Acceptance Gates **PASS** (`0` GUI symbols, `<1s` warm boot, `100.0%` ClassDB parity, `12/12` Parity Suite + `149/149` Matrix Coverage, Visual + Export E2E PASS, True Blind Agent-Docs Proof PASS, `0` ObjectDB leaks)  
**Repository:** `C:\Users\nomad\.gemini\antigravity\scratch\godot-agent`  
**Branch:** `agent-native` (`core.longpaths=true`)  
**Upstream Commit:** `40be60ed71f431c4907e4e3f82607fd2d62f4387` (`Godot 4.8-rc`, custom build)  
**Authoring Binary:** `bin/godot-agent.exe` (`104,907,264` B, `IMAGE_SUBSYSTEM_WINDOWS_CUI` console, with `--generate-agent-docs`) + `bin/D3D12Core.dll` (`4,821,064` B)  
**Agent Documentation:** `AGENTS.md` (`60` lines `<= 150`), `docs/INDEX.md` (`68` lines `<= 150`), `40` total doc files (`0` GUI click-path hits, `206/206` live schema-validated examples)  
**Canonical Parity Matrix:** `.agents/parity_matrix.json` (1,976,618 bytes; **100.0% / 149 of 149** `extract_to_authoring_service` items mapped & passing)  
**Runtime ClassDB Parity:** `.agents/upstream_runtime_classdb.json` (1,000 classes) vs `.agents/authoring_runtime_classdb.json` (1,047 classes, **100.0% parity**)  
**Temporary Staging Donors:** `.agents/staging/` removed cleanly after all services compiled & passed verification.

---

## 1. Locked Architectural Decisions

1. **Upstream Base & Runtime Invariance**
   - Pinned at upstream commit `40be60ed71f431c4907e4e3f82607fd2d62f4387` (`Godot 4.8-rc`).
   - 100% of Godot runtime classes (`Control`, `Node2D`, `Node3D`, `MeshInstance3D`, `TileMapLayer`, `PhysicsServer3D`, `RenderingServer`, etc.) remain intact in runtime and authoring binaries so authored projects export and run with zero behavioral drift against upstream templates.
   - Standalone export templates (`templates/windows_debug_x86_64.exe`, `templates/windows_release_x86_64.exe`) are pre-built from unmodified upstream `template_debug` and `template_release`.

2. **`target=authoring` + `AUTHORING_ENABLED` Macro Split**
   - Introduce a fourth SCons build target: `target=authoring` (alongside `editor`, `template_debug`, `template_release`).
   - Build environment flags:
     - `env.editor_build = (env["target"] == "editor")`
     - `env.authoring_build = (env["target"] == "authoring")`
     - `env.has_authoring = env.editor_build or env.authoring_build`
     - `env.debug_features = env["target"] in ["editor", "authoring", "template_debug"]`
   - Preprocessor macro contract:
     - `target=authoring`: defines `AUTHORING_ENABLED` **only** (**NOT** `TOOLS_ENABLED`). Compiles `authoring/SCsub`; skips `editor/SCsub` completely (zero GUI editor code, zero icons/themes/docks/gizmos/project-manager).
     - `target=editor`: defines **both** `TOOLS_ENABLED` and `AUTHORING_ENABLED` (keeps upstream GUI build green during transition if needed).
     - `target=template_debug` / `target=template_release`: defines neither `TOOLS_ENABLED` nor `AUTHORING_ENABLED`.
   - All **21 inverted guards** (`#ifndef TOOLS_ENABLED` / `#if !defined(TOOLS_ENABLED)`) outside `editor/` MUST migrate to `!defined(AUTHORING_ENABLED)` so authoring mode retains full path overrides, `GEN_EDIT_STATE_MAIN`, global script cache regeneration, GDExtension reloading, and omits runtime-only embedded PCK sections.

3. **`windows_subsystem=console` for `target=authoring`**
   - `target=authoring` compiles natively with `windows_subsystem=console` (single console executable, no `.console.exe` GUI wrapper shim).
   - Export templates (`template_debug`, `template_release`) remain `windows_subsystem=gui`.

4. **`DisplayServerHeadless` Offscreen Vulkan / D3D12 Design**
   - Upstream `DisplayServerHeadless` (`servers/display/display_server_headless.{h,cpp}`) currently advertises only `["dummy"]` and forces `RasterizerDummy::make_current()`.
   - In Phase 2 (`gpu-headless`), extend `DisplayServerHeadless` so `--display-driver headless --rendering-driver vulkan|d3d12` initializes a surfaceless `RenderingContextDriverVulkan` or `RenderingContextDriverD3D12` (zero OS HWND/swapchain/window creation) paired with `RendererCompositorRD::make_current()` and a live `RenderingDevice`.
   - When `--rendering-driver dummy` (or no GPU available and fallback requested), retain `RasterizerDummy::make_current()`.
   - Enables headless GPU `SubViewport` rendering, offscreen PNG/OGV capture (`render.capture_*`), `LightmapGI` (`lightmapper_rd`), `VoxelGI`, `Betsy` GPU texture compression, and `GPUParticlesCollisionSDF3D` baking with zero GUI windows.

5. **`stdout` Handle Isolation**
   - In daemon / JSON-RPC mode, duplicate the original OS `stdout` descriptor (`_dup(1)` / `GetStdHandle(STD_OUTPUT_HANDLE)`) at earliest entry (`main/main.cpp` / `platform/windows/godot_windows.cpp`) exclusively for the framed protocol writer (`AuthoringTransport`).
   - Redirect OS `fd 1` (`_dup2(2, 1)`) and `StdLogger` (`core/io/logger.{h,cpp}`) so all engine `print_line`, `ERR_PRINT`, Vulkan/D3D12 validation layers, and thirdparty `printf()` calls write to `stderr` (and structured log ring buffer) and can **never** corrupt framed JSON-RPC / NDJSON traffic on the protocol pipe.

6. **Single-Source `DaemonRequest` / `DaemonResponse` Schema (LOCKED)**
   - Define one canonical contract (`authoring/protocol/protocol_schema.{h,cpp}` + exported JSON Schema) that drives:
     1. In-process C++ daemon dispatcher (`AuthoringDaemon`),
     2. One-shot CLI wrapper commands (`--exec` / `--exec-file`),
     3. MCP tool definitions & parameter validation.
   - Wire framing: newline-delimited JSON (NDJSON) or Content-Length framed JSON-RPC 2.0 over the isolated `AuthoringStdoutIsolation` pipe (plus optional local socket/named pipe).
   - **`DaemonRequest` Envelope:**
     ```ts
     {
       id: string,
       atomic?: boolean, // default true — roll back or abort batch on first op failure
       ops: Array<{
         cmd: string,
         args: Record<string, unknown>
       }>
     }
     ```
     - Also accepts JSON-RPC 2.0 shorthand: `{ jsonrpc: "2.0", id, method: "daemon.execute" | "<cmd>", params }` (normalized internally into `DaemonRequest` so single-command calls and batched `ops` execute through the exact same transactional pipeline).
   - **`DaemonResponse` Envelope:**
     ```ts
     {
       id: string,
       ok: boolean,
       results: unknown[],
       diagnostics: Array<{
         op_index: number,
         code: string,
         target: string,
         message: string,
         expected_schema?: Record<string, unknown>
       }>,
       artifacts?: Array<{
         kind: "rgb" | "depth" | "node_id_mask" | "export_bin",
         path: string
       }>
     }
     ```

---

## 2. Verified Host Toolchain & Build Commands

### Verified Paths (Windows x86_64, 24-core host)

| Variable | Verified Path | Verified Version |
| :--- | :--- | :--- |
| `REPO` | `C:\Users\nomad\.gemini\antigravity\scratch\godot-agent` | Commit `40be60ed71f431c4907e4e3f82607fd2d62f4387` (`agent-native`) |
| `PYTHON` | `C:\Users\nomad\AppData\Local\Python\pythoncore-3.14-64\python.exe` | Python `3.14.3` (runs SCons with 0 errors; note uv Python 3.11.15 is externally-managed) |
| `SCONS` | `C:\Users\nomad\AppData\Local\Python\pythoncore-3.14-64\Scripts\scons.exe` | SCons `v4.11.1` |
| `NINJA` | `C:\Users\nomad\AppData\Local\Python\pythoncore-3.14-64\Scripts\ninja.exe` | Ninja `1.13.2` |
| `MINGW_PREFIX` | `C:\Users\nomad\AppData\Local\Godot\toolchains\llvm-mingw` | `llvm-mingw 20261117` UCRT x86_64, `clang++ 23.1.6` (`bin\clang++.exe`) |
| `BUILD_DEPS` | `C:\Users\nomad\AppData\Local\Godot\build_deps` | Mesa NIR `25.3.1-3` (`mesa-x86_64-llvm`), Agility SDK `1.618.5` (`agility_sdk`), WinPixEventRuntime `1.0.240308001` (`pix`) |
| `CACHE_PATH` | `C:\Users\nomad\AppData\Local\Godot\scons_cache` | Shared SCons object cache |

### Exact SCons Build Commands

**1. Upstream Export Template — Debug (verified: `02:41.04` wall time):**
```powershell
& "C:\Users\nomad\AppData\Local\Python\pythoncore-3.14-64\Scripts\scons.exe" `
  platform=windows target=template_debug arch=x86_64 `
  use_mingw=yes use_llvm=yes `
  mingw_prefix="C:/Users/nomad/AppData/Local/Godot/toolchains/llvm-mingw" `
  windows_subsystem=gui d3d12=yes vulkan=yes opengl3=yes `
  accesskit=no angle=no scu_build=yes num_jobs=23 `
  cache_path="C:/Users/nomad/AppData/Local/Godot/scons_cache"
```

**2. Upstream Export Template — Release (verified: `02:31.06` wall time):**
```powershell
& "C:\Users\nomad\AppData\Local\Python\pythoncore-3.14-64\Scripts\scons.exe" `
  platform=windows target=template_release arch=x86_64 `
  use_mingw=yes use_llvm=yes `
  mingw_prefix="C:/Users/nomad/AppData/Local/Godot/toolchains/llvm-mingw" `
  windows_subsystem=gui d3d12=yes vulkan=yes opengl3=yes `
  accesskit=no angle=no scu_build=yes num_jobs=23 `
  cache_path="C:/Users/nomad/AppData/Local/Godot/scons_cache"
```

**3. Upcoming Agent-Native Authoring Binary (Phase 2+ target):**
```powershell
& "C:\Users\nomad\AppData\Local\Python\pythoncore-3.14-64\Scripts\scons.exe" `
  platform=windows target=authoring arch=x86_64 `
  use_mingw=yes use_llvm=yes `
  mingw_prefix="C:/Users/nomad/AppData/Local/Godot/toolchains/llvm-mingw" `
  windows_subsystem=console d3d12=yes vulkan=yes opengl3=yes `
  accesskit=no angle=no scu_build=yes num_jobs=23 `
  cache_path="C:/Users/nomad/AppData/Local/Godot/scons_cache"
```

---

## 3. Verified Phase 1 Baseline & Parity Matrix Statistics

### Baseline Binaries & Runtime ClassDB Verification

- `templates/windows_debug_x86_64.exe` (`82,903,552` B) — `--version` -> `4.8.rc.custom_build.40be60ed7` (`rc=0`)
- `templates/windows_release_x86_64.exe` (`77,310,976` B) — `--version` -> `4.8.rc.custom_build.40be60ed7` (`rc=0`)
- `templates/D3D12Core.dll` (`4,821,064` B) & `templates/d3d12SDKLayers.dll` (`4,932,640` B)
- `bin/upstream_baseline_template_debug.console.exe` (`156,160` B) + `.exe`
- `tools/dump_runtime_classdb.gd` -> `.agents/upstream_runtime_classdb.json` (`8,573,206` B, valid JSON):
  - **Classes:** `1,000` (`984` exposed, `872` instantiable)
  - **Properties:** `5,721`
  - **Methods:** `16,629`
  - **Signals:** `448`
  - **Constants:** `5,215`
  - **Enums:** `758`
  - Spot-checked core classes:
    - `Control` (parent `CanvasItem`, 77 props, 209 methods, 12 signals)
    - `Node2D` (parent `CanvasItem`, 13 props, 33 methods, 0 signals)
    - `Node3D` (parent `Node`, 19 props, 71 methods, 1 signal)
    - `MeshInstance3D` (parent `GeometryInstance3D`, 5 props, 21 methods)
    - `TileMapLayer` (parent `Node2D`, 16 props, 58 methods, 1 signal)
    - `PhysicsServer3D` (parent `Object`, 177 methods, 1 signal, 151 consts)
    - `RenderingServer` (parent `Object`, 542 methods, 2 signals, 517 consts)

### Parity Matrix Completeness (100.0% Verified Against Live Git Tree)

| Scope | Audited / Git Tree | `drop_human_ui` | `keep_as_is` | `extract_to_authoring_service` |
| :--- | :---: | :---: | :---: | :---: |
| `editor/` | **1,829 / 1,829 (100.0%)** | 1,621 | 116 | 92 |
| `modules/*/editor/` | **385 / 385 (100.0%)** | 348 | 12 | 25 |
| `platform/*/export/` | **52 / 52 (100.0%)** | 16 | 12 | 24 |
| `TOOLS_ENABLED` outside `editor/` | **335 / 335 (100.0%)** (1,219 sites; 21 inverted; 92 `#else`) | 90 | 206 | 39 |
| Build gates (`SConstruct`, `SCsub`, `config.py`, `detect.py`) | **46 files / 75 sites** | — | — | — |
| `editor/` includes outside `editor/`, `modules/*/editor/`, `platform/*/export/` | **76 files / 486 `#include` lines** | — | — | — |
| `EditorNode::add_init_callback()` sites | **10 sites** (7 rescue, 2 drop, 1 mono) | — | — | — |

### Required Authoring Capabilities Coverage (17 / 17 Covered)

| Capability | Canonical Service(s) | Daemon Commands |
| :--- | :--- | :--- |
| Asset Import & UIDs | `AssetService` | `asset.scan`, `asset.reimport`, `asset.import`, `asset.import_options_get`, `asset.import_options_set`, `asset.list`, `asset.uid`, `asset.deps` |
| Reference-safe Move/Rename/Delete | `FileSystemService` | `fs.move`, `fs.rename`, `fs.remove`, `fs.duplicate`, `fs.deps`, `fs.owners`, `fs.fix_deps`, `fs.orphans` |
| Sprite2D silhouettes & sheet slicing | `GeometryService`, `AssetService` | `geom.sprite_to_mesh`, `geom.sprite_to_polygon`, `geom.sprite_to_collision`, `geom.sprite_to_occluder`, `geom.texture_autoslice`, `asset.slice_sprite_sheet` |
| MeshInstance3D trimesh/convex/VHACD/xatlas UV2 | `GeometryService`, `BakeService` | `geom.mesh_collision`, `geom.mesh_trimesh`, `geom.mesh_convex`, `geom.mesh_vhacd`, `geom.mesh_unwrap_uv2`, `geom.mesh_outline`, `geom.mesh_navmesh`, `geom.mesh_debug_tangents`, `geom.multimesh_populate`, `bake.mesh_library` |
| CSG baking | `GeometryService` | `geom.csg_bake_mesh`, `geom.csg_bake_collision` |
| TileSet auto-slicing & atlas merging | `TileMapService` | `tileset.auto_slice_atlas`, `tileset.prune_empty_tiles`, `tileset.merge_atlases` |
| TileMapLayer terrain solver | `TileMapService` | `tilemap.paint_terrain`, `tilemap.paint_line`, `tilemap.paint_rect`, `tilemap.bucket_fill`, `tilemap.set_cells` |
| GridMap cells | `GridMapService` | `gridmap.set_cells`, `gridmap.fill_region`, `gridmap.clear_region`, `gridmap.copy_paste_region` |
| NavigationPolygon (2D) | `BakeService` | `bake.navigation_2d`, `navpoly.set_outlines`, `navpoly.clear` |
| Animation tracks | `AnimationService` | `anim.bake_linear`, `anim.optimize`, `anim.cleanup`, `anim.create_reset` |
| Skeleton3D ragdoll/retargeting (+ 2D) | `RigService` | `rig.create_physical_skeleton`, `rig.export_skeleton_profile`, `rig.pose_to_rest`, `rig.reset_pose`, `rig.auto_map_bones`, `rig.retarget`, `rig.skeleton2d_overwrite_rest`, `rig.skeleton2d_reset_pose` |
| NavigationMesh (3D) baking | `BakeService` | `bake.navigation_3d`, `bake.navigation_3d_clear` |
| OccluderInstance3D baking | `BakeService` | `bake.occluder` |
| VoxelGI baking | `BakeService` | `bake.voxel_gi` |
| LightmapGI baking | `BakeService` | `bake.lightmap` |
| Export/Packaging | `ExportService` | `project.export`, `project.export_pack`, `project.export_zip`, `export.pack`, `export.project`, `export.install_templates`, `export.ensure_debug_keystore` |
| Debugger/Profiler telemetry | `DebuggerService` | `debug.start_server`, `debug.stop_server`, `debug.listen`, `debug.sessions`, `debug.break`, `debug.continue`, `debug.step`, `debug.next`, `debug.out`, `debug.breakpoints`, `debug.stack`, `debug.eval`, `debug.errors`, `debug.remote_tree`, `debug.inspect_remote`, `debug.vmem`, `debug.perf_monitors`, `debug.profile_*`, `debug.visual_profile_*`, `debug.objectdb_snapshot`, `debug.network_profile`, `debug.suspend`, `debug.next_frame`, `debug.time_scale`, `debug.screenshot`, `debug.reload_scripts` |

---

## 4. Critical Blockers & Surprises Discovered (Must Address in Phase 2)

1. **`CF-01` [Blocker] Unguarded `editor/` includes in `modules/lightmapper_rd/lightmapper_rd.cpp`:** Includes `editor/file_system/editor_paths.h` and `editor/settings/editor_settings.h` without `#ifdef TOOLS_ENABLED` (only 4 call sites: L958/963/964 OIDN `.pfm` cache path, L1109 `oidn_denoise_path`). Decouple via `AuthoringPaths`/`AuthoringSettings` (or `#ifdef TOOLS_ENABLED` / `#elif defined(AUTHORING_ENABLED)`).
2. **`CF-02` [Blocker] 7 non-UI registrations trapped in `EditorNode::add_init_callback()`:**
   - `modules/gltf/register_types.cpp:160` (`EditorSceneFormatImporterGLTF`, `EditorSceneFormatImporterBlend`, `EditorImportBlendRunner`)
   - `modules/fbx/register_types.cpp:85` (`EditorSceneFormatImporterUFBX`, `EditorSceneFormatImporterFBX2GLTF`)
   - `modules/mp3/register_types.cpp:66` (`ResourceImporterMP3`)
   - `modules/vorbis/register_types.cpp:67` (`ResourceImporterOggVorbis`)
   - `modules/gdscript/register_types.cpp:159` (`GDScriptExportPlugin` for `.gd` -> `.gdc` binary export)
   - `modules/websocket/register_types.cpp:79` (`EditorDebuggerServerWebSocket`)
   - `modules/openxr/register_types.cpp:370` (`OpenXRExportPlugin` trapped inside `OpenXREditorPlugin`)
   All 7 MUST register via `AuthoringHost::add_init_callback()` under `AUTHORING_ENABLED`.
3. **`CF-03` [Blocker] `modules/ktx/SCsub:44` `MINIZ_HEADER_FILE_ONLY` linker hazard:** Must change `if env.editor_build:` -> `if env.editor_build or env.authoring_build:` whenever `basis_universal` encoder is enabled, otherwise duplicate `miniz` symbols break linking.
4. **`CF-04` [Blocker] `platform/*/export/*.cpp` is ONLY compiled in `editor/SCsub:21-28`:** `authoring/SCsub` must replicate `register_exporters.gen.cpp` generation and compile decoupled platform export plugins.
5. **`CF-05` [Blocker] 21 inverted `#ifndef TOOLS_ENABLED` guards must migrate to `!defined(AUTHORING_ENABLED)`:** Especially `scene/resources/packed_scene.cpp:2590` (`GEN_EDIT_STATE_MAIN`), `platform/windows/godot_windows.cpp:40` (PE `"pck"` section), `platform/linuxbsd/godot_linuxbsd.cpp:60` (ELF `"pck"` section), `main/main.cpp:995,2100,3968,4366,4817`, `core/config/project_settings.cpp:1458,1503`, `core/extension/gdextension_manager.cpp:162`, and `platform/windows/display_server_windows.cpp:8190`.
6. **`CF-07` [High] Static ICU data & Windows crash/memory symbols:** Update `modules/text_server_adv/SCsub:478,514` (`ICU_STATIC_DATA`) and `platform/windows/detect.py:543` (`psapi`/`dbghelp`) to include `authoring_build`.
7. **`EC-01`..`EC-04` [Blocker] Core `editor/` hubs to sever before donor staging:** `EditorNode` (`add_init_callback`, `EditorProgress`, `add_io_error`), `EditorData` (`script_class_*` -> `ScriptClassRegistry`), `EditorHelp` (static `DocTools` cache + `init_gdext_pointers()` -> `DocRegistry`), and `EditorFileSystem` (13 `EditorNode` refs, 21 `EditorProgress` refs, 4 `EditorResourcePreview` refs, 3 `ScriptEditor` refs, 3 `DisplayServer` vsync calls).

---

## 5. Phase 2 Exact File Scope & Donor Staging List

### Worker A: `target-sever` (Build Target Split, Macro Migration & Zero-GUI Authoring Skeleton)

**Build System Gates to Update (from `.agents/parity_matrix.json#build_gates`):**
- `SConstruct` (11 sites: add `target=authoring`, `env.authoring_build`, `env.has_authoring`, `AUTHORING_ENABLED`, `debug_features`, `OVERRIDE_PATH_ENABLED`, `freetype`+`svg`, `if env.authoring_build: SConscript("authoring/SCsub")`)
- `modules/astcenc/SCsub` (L47), `modules/basis_universal/SCsub` (L17), `modules/basis_universal/config.py` (L2), `modules/betsy/config.py` (L2), `modules/cvtt/config.py` (L2), `modules/etcpak/SCsub` (L34), `modules/ktx/SCsub` (L44 — `MINIZ_HEADER_FILE_ONLY`!), `modules/xatlas_unwrap/config.py` (L2)
- `modules/lightmapper_rd/config.py` (L2) + decouple 4 lines in `modules/lightmapper_rd/lightmapper_rd.cpp`
- `modules/text_server_adv/SCsub` (L478, L514), `modules/theora/SCsub` (L29, L53, L71, L109), `modules/vorbis/SCsub` (L41 split from L67), `platform/windows/detect.py` (L543 `psapi`/`dbghelp`), `platform/linuxbsd/detect.py` (L299, L309)
- Selective `authoring_build` splits in: `modules/gltf/SCsub`, `modules/fbx/SCsub`, `modules/gdscript/SCsub`, `modules/objectdb_profiler/SCsub`, `modules/openxr/SCsub`, `modules/websocket/SCsub`

**Inverted `#ifndef TOOLS_ENABLED` -> `#ifndef AUTHORING_ENABLED` Migrations (all 21 sites, priority non-mono 13 sites):**
- `scene/resources/packed_scene.cpp:2590`
- `platform/windows/godot_windows.cpp:40`
- `platform/windows/display_server_windows.cpp:8190`
- `platform/linuxbsd/godot_linuxbsd.cpp:60`
- `platform/android/os_android.cpp:40`
- `main/main.cpp:995, 2100, 3968, 4366, 4817`
- `core/config/project_settings.cpp:1458, 1503`
- `core/extension/gdextension_manager.cpp:162`
- (`modules/mono/*` 8 sites: migrate cleanly too for consistency)

**New `authoring/` Skeleton & Donor Staging (`keep_as_is` files to decouple/stage in Phase 2–3):**
- Create `authoring/SCsub`, `authoring/register_authoring_types.{h,cpp}`, `authoring/core/authoring_host.{h,cpp}` (replaces `EditorNode::add_init_callback` + `AuthoringProgress`), `authoring/core/script_class_registry.{h,cpp}` (from `editor/editor_data.*`), `authoring/core/doc_registry.{h,cpp}` (from `editor/doc/editor_help.*` + `editor/doc/doc_tools.*`).
- Stage/decouple `keep_as_is` donors (see `.agents/parity_matrix.json#phase2_donor_staging.target_sever`):
  1. `editor/file_system/{editor_paths,file_info,editor_file_system}.{h,cpp}`
  2. `editor/settings/editor_settings.{h,cpp}` (strip `EditorNode`, `EditorThemeManager`, `DisplayServer` scale/DPI queries)
  3. `editor/editor_string_names.h`, `editor/editor_builders.py`, `editor/template_builders.py`
  4. `editor/project_upgrade/renames_map_3_to_4.{h,cpp}` (required by `modules/gdscript/gdscript_analyzer.cpp`)
  5. `editor/import/**` (47 `keep_as_is` importers) + `modules/{gltf,fbx,mp3,vorbis}/register_types.cpp` init rescues
  6. `editor/export/**` (33 `keep_as_is` files) + `editor/shader/shader_baker/**` (7 files) + `platform/*/export/**` registration in `authoring/SCsub`
  7. `editor/debugger/{editor_debugger_server,editor_file_server}.{h,cpp}` + `modules/websocket/editor/editor_debugger_server_websocket.{h,cpp}`
- **Phase 2 Exit Gate for `target-sever`:** `target=authoring` compiles & links cleanly with `windows_subsystem=console`, zero `editor/` `.cpp` objects linked, `godot.windows.authoring.x86_64.llvm.exe --version` succeeds, and a ClassDB diff script confirms `100%` of the `1,000` runtime classes in `.agents/upstream_runtime_classdb.json` are preserved.

### Worker B: `gpu-headless` (Offscreen Vulkan/D3D12 `DisplayServerHeadless` + `stdout` Isolation)

**Exact File Scope:**
- `servers/display/display_server_headless.h` & `servers/display/display_server_headless.cpp`:
  - Expose `"vulkan"` (when `VULKAN_ENABLED`) and `"d3d12"` (when `D3D12_ENABLED`) alongside `"dummy"` in `get_rendering_drivers_func()`.
  - In `create_func()`, when `p_rendering_driver` is `"vulkan"` or `"d3d12"`, instantiate surfaceless `RenderingContextDriverVulkan` or `RenderingContextDriverD3D12`, initialize `RenderingDevice`, and call `RendererCompositorRD::make_current()`; cleanly tear down in `~DisplayServerHeadless()`.
  - Keep `"dummy"` path calling `RasterizerDummy::make_current()` unchanged.
- `drivers/vulkan/rendering_context_driver_vulkan.{h,cpp}` & `drivers/d3d12/rendering_context_driver_d3d12.{h,cpp}` (plus `servers/rendering/rendering_context_driver.{h,cpp}` if needed):
  - Verify/enable `initialize()` + device creation with zero `SurfaceID` / swapchain / HWND dependencies (no `VK_KHR_surface` / `VK_KHR_win32_surface` required when running surfaceless headless, or graceful optional surface extension).
- `main/main.cpp`:
  - Ensure `--headless` / `target=authoring` defaults to `DisplayServerHeadless` while honoring `--rendering-driver vulkan|d3d12|dummy` (do not unconditionally force `rendering_driver = "dummy"` when a GPU driver is explicitly selected or authoring GPU mode is active).
  - Add early `stdout` isolation hook (`--authoring-daemon` / `AUTHORING_ENABLED` protocol mode): dup original `stdout` handle before engine init, redirect `fd 1` -> `stderr`, and route `StdLogger` (`core/io/logger.{h,cpp}`) to `stderr` so protocol `stdout` is 100% clean.
- `core/io/logger.{h,cpp}`, `platform/windows/os_windows.cpp`, `platform/windows/godot_windows.cpp`:
  - Ensure `StdLogger::logv()` writes non-error logs to `stderr` when stdout isolation is active and no Windows console allocation/popup occurs.
- **Phase 2 Exit Gate for `gpu-headless`:**
  - Offscreen Vulkan AND D3D12 smoke test renders a 3D `SubViewport` (lit `MeshInstance3D` + `Camera3D` + `DirectionalLight3D`) to a non-blank PNG with `--display-driver headless --rendering-driver vulkan` (and `d3d12`) with zero OS windows created.
  - `stdout` isolation test confirms engine `print()` / `ERR_PRINT()` / driver logs emit exclusively on `stderr` while protocol pipe outputs byte-clean JSON frames.


---

## 6. Phase 2 Verified Results & Measurements

All 4 Phase 2 Exit Gates passed cleanly with exit code `0`, zero warnings/errors, and zero leaked `ObjectDB` instances.

### Build & Binary Verification
- **Build Command:** `scons platform=windows target=authoring arch=x86_64 use_mingw=yes use_llvm=yes mingw_prefix="C:/Users/nomad/AppData/Local/Godot/toolchains/llvm-mingw" windows_subsystem=console d3d12=yes vulkan=yes opengl3=yes accesskit=no angle=no scu_build=yes num_jobs=23 cache_path="C:/Users/nomad/AppData/Local/Godot/scons_cache"`
- **Incremental Rebuild Time:** `10.64s` (0 warnings, 0 errors)
- **Binary Artifact:** `bin/godot-agent.exe` (`102,380,032` B) + `bin/D3D12Core.dll` (`4,821,064` B)
- **PE Subsystem:** `magic=0x20b`, `subsystem=3` (`IMAGE_SUBSYSTEM_WINDOWS_CUI`, native Windows console executable — no `.console.exe` shim)
- **Dead GUI Stripped:** `1,766` human-GUI files removed from `editor/`; `141` `extract_to_authoring_service` donor files preserved in `.agents/staging/` (gitignored) for Phase 3; `116` headless `keep_as_is` files compiled via `authoring/SCsub`; `100%` of `scene/gui/` preserved untouched.
- **Authoring Core Skeleton Landed:** `authoring/SCsub`, `authoring/register_authoring_types.{h,cpp}`, `authoring/core/{authoring_host,script_class_registry,doc_registry,android_export_helpers,stdout_isolation}.{h,cpp}`.

### Phase 2 Gate Measurements

| Gate | Command / Audit | Exact Measured Result | Status |
| :--- | :--- | :--- | :---: |
| **Check 2.1 — Zero-GUI Symbol Audit** | `llvm-nm -C bin/godot-agent.exe` + `llvm-nm -C --defined-only` across all `67` linked `.windows.authoring.x86_64.llvm.a` archives (`330,358` defined C++ symbols) | `EditorNode::` **0**, `InspectorDock::` **0**, `FileSystemDock::` **0**, `CanvasItemEditor::` **0**, `Node3DEditor::` **0**, `EditorThemeManager::` **0** | **PASS** |
| **Check 2.2 — Cold Boot `<1s`** | `bin/godot-agent.exe --headless --rendering-driver dummy --version` | `79.5 ms` cold / `25.0 ms` warm (`rc=0`, `4.8.rc.custom_build.40be60ed7`) | **PASS** |
| **Check 2.2 — Cold Boot `<1s`** | `bin/godot-agent.exe --headless --rendering-driver dummy --quit` | `156.1 ms` cold / `152.9 ms` warm (`rc=0`, `stderr=""`, `0` ObjectDB leaks) | **PASS** |
| **Check 2.2 — Cold Boot `<1s`** | `bin/godot-agent.exe --headless --rendering-driver vulkan --quit` | `470.3 ms` (`rc=0`, `stderr=""`, surfaceless `AMD Radeon RX 9070 XT`, `0` OS windows) | **PASS** |
| **Check 2.2 — Cold Boot `<1s`** | `bin/godot-agent.exe --headless --rendering-driver d3d12 --quit` | `346.0 ms` (`rc=0`, `stderr=""`, surfaceless `AMD Radeon RX 9070 XT`, `0` OS windows) | **PASS** |
| **Check 2.3 — 100.0% Runtime `ClassDB` Parity** | `tools/dump_runtime_classdb.gd` -> `tests/gates/verify_classdb_parity.py` (`.agents/upstream_runtime_classdb.json` vs `.agents/authoring_runtime_classdb.json`) | Baseline `1,000` classes, Candidate `1,047` (`+47` authoring): **0** missing classes, **0** parent mismatches, **0** instantiable regressions, **0** missing properties, **0** missing methods, **0** missing signals, **0** missing constants, **0** missing enums (`rc=0`) | **PASS** |
| **Check 2.4 — Offscreen GPU (Vulkan)** | `--display-driver headless --rendering-driver vulkan --script tests/gates/smoke_offscreen_gpu.gd -- --out qa/phase2_vulkan_smoke.png` | `rc=0`, `498.8 ms`, `stderr=""`, `AMD Radeon RX 9070 XT` (`forward_plus`), `256x256`, `variance=0.018978`, `mean_luma=0.2937`, `106` quantized colors, `11,338` B PNG (visually verified lit 3D box+sphere+shadows + `HEADLESS GPU OK` Control Label) | **PASS** |
| **Check 2.4 — Offscreen GPU (D3D12)** | `--display-driver headless --rendering-driver d3d12 --script tests/gates/smoke_offscreen_gpu.gd -- --out qa/phase2_d3d12_smoke.png` | `rc=0`, `377.8 ms`, `stderr=""`, `AMD Radeon RX 9070 XT` (`forward_plus`), `256x256`, `variance=0.018978`, `mean_luma=0.2937`, `106` quantized colors, `11,344` B PNG (pixel-consistent with Vulkan) | **PASS** |
| **Check 2.4 — `stdout` Isolation** | `--headless --rendering-driver dummy --authoring-stdio --quit` & `--daemon-stdio --quit` | `rc=0`, **`stdout_bytes=0`** (0 stray bytes), `stderr_bytes=99` (engine banner routed cleanly to `stderr`) | **PASS** |

---

## 7. Phase 3 + Phase 4 File Ownership & Shared C++ Header Contract (Wave 3)

All Phase 3–4 C++ code lives cleanly inside `authoring/` (compiled automatically once `authoring/SCsub` globs `protocol/*.cpp`, `services/*.cpp`, `daemon/*.cpp`, `cli/*.cpp`) plus external tooling (`mcp/` and `tests/`). Donor reference files remain available under `.agents/staging/` (gitignored).

### Shared C++ Header Contract (`authoring/core/authoring_service.h` & `authoring/protocol/protocol_schema.h`)

Wave 3 workers build against this single locked C++ contract so services, daemon, CLI, and MCP stay 100% decoupled and collision-free:

```cpp
// authoring/core/authoring_service.h
#pragma once
#include "core/variant/dictionary.h"
#include "core/variant/array.h"
#include "core/string/ustring.h"

struct AuthoringDiagnostic {
	int op_index = -1;
	String code;             // e.g. "INVALID_ARGS", "NODE_NOT_FOUND", "IMPORT_FAILED"
	String target;           // node path, resource path, or command name
	String message;
	Dictionary expected_schema; // optional JSON Schema fragment on validation error
	Dictionary to_dict() const;
};

struct AuthoringArtifact {
	String kind; // "rgb" | "depth" | "node_id_mask" | "export_bin"
	String path; // absolute or res:// path on disk
	Dictionary to_dict() const;
};

struct AuthoringOpResult {
	bool ok = true;
	Variant result; // JSON-serializable Variant (Dictionary / Array / scalar)
	Vector<AuthoringDiagnostic> diagnostics;
	Vector<AuthoringArtifact> artifacts;

	static AuthoringOpResult success(const Variant &p_result = Dictionary());
	static AuthoringOpResult failure(const String &p_code, const String &p_target, const String &p_message, const Dictionary &p_expected_schema = Dictionary());
};

struct AuthoringContext {
	String project_root;          // globalized project root directory
	int current_op_index = 0;
	bool dry_run = false;
	bool atomic_batch = true;
	class AuthoringSession *session = nullptr; // open scenes, dirty state, undo snapshots, headless GPU viewport pool
};

struct AuthoringCommandSpec {
	String cmd;                   // canonical "<domain>.<action>", e.g. "scene.node_add"
	String summary;
	Dictionary args_schema;       // JSON Schema object for args validation + MCP tool generation
	Dictionary result_schema;     // JSON Schema object for result
	bool mutates_project = false;
	bool requires_gpu = false;
};

class AuthoringService {
public:
	virtual ~AuthoringService() = default;
	virtual String get_domain() const = 0; // e.g. "scene", "asset", "fs", "geom", "bake", "render", "export", "debug"
	virtual Vector<AuthoringCommandSpec> get_command_specs() const = 0;
	virtual AuthoringOpResult execute(const String &p_cmd, const Dictionary &p_args, AuthoringContext &p_ctx) = 0;
};
```

```cpp
// authoring/protocol/protocol_schema.h
#pragma once
#include "authoring/core/authoring_service.h"

struct DaemonOp {
	String cmd;
	Dictionary args;
};

struct DaemonRequest {
	String id;
	bool atomic = true;          // default true
	bool is_jsonrpc = false;     // true when decoded from {"jsonrpc":"2.0",...}
	Vector<DaemonOp> ops;
};

struct DaemonResponse {
	String id;
	bool ok = true;
	Array results;
	Vector<AuthoringDiagnostic> diagnostics;
	Vector<AuthoringArtifact> artifacts;
	Dictionary to_dict() const;
	String to_json() const;
};

class ProtocolSchema {
public:
	// Accepts both native DaemonRequest {id, atomic?, ops:[{cmd,args}]}
	// and JSON-RPC 2.0 {jsonrpc:"2.0", id, method:"daemon.execute"|"<cmd>", params}.
	static Error parse_request(const String &p_json_line, DaemonRequest &r_req, AuthoringDiagnostic &r_err);
	static bool validate_args(const AuthoringCommandSpec &p_spec, const Dictionary &p_args, AuthoringDiagnostic &r_err);
	static Dictionary export_full_schema(const Vector<AuthoringCommandSpec> &p_specs);
};
```

### Strict Wave 3 File Ownership Matrix

| Wave 3 Worker | Owned Paths (Exclusive Write Scope) | Capabilities & Commands Owned |
| :--- | :--- | :--- |
| **`daemon-protocol`** | `authoring/core/authoring_service.{h,cpp}`, `authoring/core/authoring_session.{h,cpp}`, `authoring/protocol/*`, `authoring/daemon/*`, `authoring/cli/*`, `authoring/SCsub` (adding new subdirs), `authoring/register_authoring_types.{h,cpp}`, `main/main.cpp` (daemon/exec dispatch entry) | `AuthoringDaemon` (NDJSON + Content-Length JSON-RPC 2.0 over `AuthoringStdoutIsolation`, atomic batch transactions + rollback), `ProtocolSchema` validator + `schema.export`, one-shot `--exec` / `--exec-file` CLI runner, `session.*`, `project.*`, `introspect.*` (`ClassDB` + `DocRegistry` + `ScriptClassRegistry`), `script.validate` / `script.symbols` |
| **`services-scene-asset`** | `authoring/services/scene_service.{h,cpp}`, `authoring/services/resource_service.{h,cpp}`, `authoring/services/asset_service.{h,cpp}`, `authoring/services/filesystem_service.{h,cpp}`, `authoring/services/tilemap_service.{h,cpp}`, `authoring/services/gridmap_service.{h,cpp}` | `scene.*` (create/open/save/diff/tree/node_add/remove/reparent/set_prop/connect_signal/instantiate/pack), `resource.*` (create/inspect/set/save), `asset.*` (`EditorFileSystem` scan/reimport/import_options/uid/deps/slice_sprite_sheet), `fs.*` (ref-safe move/rename/remove/duplicate/deps/owners/fix_deps/orphans), `tileset.*` / `tilemap.*` (auto-slice, prune, merge, terrain solver, paint/bucket), `gridmap.*` |
| **`services-geom-bake`** | `authoring/services/geometry_service.{h,cpp}`, `authoring/services/bake_service.{h,cpp}`, `authoring/services/animation_service.{h,cpp}`, `authoring/services/rig_service.{h,cpp}` | `geom.*` (`Sprite2D` silhouette/polygon/collision/occluder/autoslice, `MeshInstance3D` trimesh/convex/VHACD/xatlas UV2/outline/navmesh/tangents, `MultiMesh` populate, CSG bake), `bake.*` (`NavigationPolygon` 2D, `NavigationMesh` 3D, `OccluderInstance3D`, `VoxelGI`, `LightmapGI`, `MeshLibrary`, `GPUParticlesCollisionSDF3D`), `anim.*` (tracks/bake_linear/optimize/cleanup/create_reset), `rig.*` (`Skeleton3D` physical skeleton/ragdoll/profile/pose_to_rest/retarget, `Skeleton2D` rest/reset) |
| **`services-render-export-debug`** | `authoring/services/render_service.{h,cpp}`, `authoring/services/export_service.{h,cpp}`, `authoring/services/debugger_service.{h,cpp}` | `render.*` (offscreen GPU `SubViewport` capture: RGB PNG, depth buffer, node-ID segmentation mask, multi-angle turntable/contact sheet, frame sequence), `export.*` (`EditorExport` + `templates/` PCK/ZIP/Windows `.exe` packaging, template verify, shader baking), `debug.*` (`EditorDebuggerServer` + `EditorFileServer` headless session, breakpoints/stack/eval/errors/remote_tree/perf_monitors/profiler/objectdb_snapshot/reload_scripts) |
| **`mcp-and-qa`** (Phase 4 / Verification) | `mcp/*`, `tests/e2e/*`, `tests/gates/*`, `docs/*` | Thin MCP server auto-generated from `schema.export` (single-source protocol), end-to-end headless authoring/bake/render/export/run integration suite, parity verification against upstream `templates/windows_debug_x86_64.exe` |

### Rules for Wave 3 Workers
1. **Zero GUI symbols invariant:** Never include removed `editor/` GUI headers or define `TOOLS_ENABLED`. Every Wave 3 build must keep Check 2.1 (`0` GUI symbols) and Check 2.3 (`100.0%` runtime `ClassDB` parity) green.
2. **Protocol `stdout` discipline:** Never write directly to `std::cout` / `printf` for protocol output — exclusively use `AuthoringStdoutIsolation::write_protocol_bytes()` / `flush_protocol()`.
3. **Headless GPU draws:** Use `RenderingServer::get_singleton()->draw(false)` / `RenderingServer.force_draw(false)` + `force_sync()` for offscreen `SubViewport` capture so no swapchain error is ever emitted on `DisplayServerHeadless`.
4. **No overlapping edits:** Each service worker registers its `AuthoringService` via a single `register_<domain>_service()` call wired by `daemon-protocol` (or static registration into `AuthoringServiceRegistry::add_service(...)`) so service workers never touch `authoring/SCsub` or `main/main.cpp`.

---

## 8. Phase 3 + Phase 4 Verified Implementation & Measurements

All 14 native C++ `AuthoringService` implementations (**117** schema-documented commands + built-in `system.shutdown`), the transactional daemon (`--daemon-stdio`, `--daemon-socket`, `--exec`, `--exec-file`), thin Python CLI (`tools/godot-agent-cli.py`), dynamic MCP stdio server (`tools/godot-agent-mcp.py`, **118** generated tools including `godot_batch`), and the comprehensive integration parity suite (`tests/agent_parity/run_parity_suite.py`) are wired, compiled with `0` warnings/errors, and verified passing `12 / 12` with `0` ObjectDB leaks.

### Registered Authoring Services & Command Inventory (14 Services, 117 Commands + `system.shutdown`)

| Service | Files | Cmds | Key Capabilities |
| :--- | :--- | :---: | :--- |
| `SystemService` | `authoring/protocol/protocol_schema.{h,cpp}` | 4 (+1) | `system.ping`, `system.schema`, `system.class_info`, `system.list_classes` (+ daemon built-in `system.shutdown`) |
| `ProjectService` | `authoring/services/project_service.{h,cpp}` | 9 | `project.init`, `project.get_settings`, `project.set_settings`, `project.set_input_map`, `project.add_autoload`, `project.export_preset_upsert`, `project.export`, `project.export_pack`, `project.export_zip` |
| `SceneService` | `authoring/services/scene_service.{h,cpp}` | 11 | `scene.{create,open,inspect,patch,save}`, `resource.{create,patch,inspect}`, `script.{create,patch,validate}` (`GDScriptParser`/`Analyzer`/`Compiler` + `ShaderLanguage`) |
| `AssetService` | `authoring/services/asset_service.{h,cpp}` | 12 | `asset.{scan,import,reimport,get_import_options,set_import_options,list,uid_resolve,deps,slice_sprite_sheet}` (+ aliases), deterministic SHA-256 `uid://` |
| `FileSystemService` | `authoring/services/filesystem_service.{h,cpp}` | 8 | `fs.{move,rename,remove,duplicate,deps,owners,fix_deps,orphans}` with UID preservation, dependency conflict checks, `.tscn`/`.tres`/`project.godot` rewriting |
| `GeometryService` | `authoring/services/geometry_service.{h,cpp}` | 13 | `geom.sprite_to_{polygon,mesh,collision,occluder}`, `geom.mesh_create_{trimesh_collision,convex_collision,vhacd_collisions,outline}`, `geom.mesh_{unwrap_uv2,generate_lods}`, `geom.multimesh_populate`, `geom.csg_bake_{mesh,collision}` |
| `RigService` | `authoring/services/rig_service.{h,cpp}` | 7 | `rig.{create_physical_skeleton,generate_bone_map,retarget_skeleton,pose_to_rest,reset_pose,skeleton2d_overwrite_rest,export_skeleton_profile}` |
| `BakeService` | `authoring/services/bake_service.{h,cpp}` | 7 | `bake.{navigation_mesh_3d,navigation_polygon_2d,occluder_3d,voxel_gi,lightmap_gi,particles_sdf_3d,mesh_library}` |
| `TileMapService` | `authoring/services/tilemap_service.{h,cpp}` | 12 | `tileset.{create,auto_slice_atlas,prune_empty_tiles,merge_atlases,configure_terrains,set_tile_physics,set_tile_navigation}`, `tilemap.{set_cells,fill_rect,clear,paint_terrain,get_cells}` |
| `GridMapService` | `authoring/services/gridmap_service.{h,cpp}` | 4 | `gridmap.{set_cells,fill_box,clear,get_cells}` |
| `NavPolyService` | `authoring/services/navpoly_service.{h,cpp}` | 3 | `navpoly.{set_outlines,get_polygons,clear}` |
| `AnimationService` | `authoring/services/animation_service.{h,cpp}` | 9 | `anim.{create_library,create,add_track,set_keyframes,bake_linear,optimize,cleanup,create_reset,inspect}` |
| `SimCaptureService` | `authoring/services/sim_capture_service.{h,cpp}` | 8 | `sim.{start,step,step_and_capture,stop,query_tree,query_node,query_physics,eval}` (unlocked deterministic ticks, input injection, offscreen GPU `rgb`/`depth`/`normal`/bit-exact 3D+2D `node_id_mask`) |
| `DebuggerService` | `authoring/services/debugger_service.{h,cpp}` | 10 | `debug.{start_server,stop_server,run_project,poll,send_command,get_diagnostics,get_stack_trace,get_metrics,objectdb_snapshot,clear}` (in-process `RUNTIME_SCRIPT_ERROR` w/ live `stack_trace` + `locals`, `Performance` monitors, remote debugger server) |

### Phase 3 + Phase 4 Regression & Parity Measurements

| Gate / Test | Command / Target | Exact Measured Result | Status |
| :--- | :--- | :--- | :---: |
| **Build (`target=authoring`)** | SCons (`llvm-mingw`, `scu_build=yes`, `windows_subsystem=console`) | `8.87s` incremental (`0` warnings, `0` errors), `bin/godot-agent.exe` (`104,830,464` B) + `bin/D3D12Core.dll` (`4,821,064` B) | **PASS** |
| **Zero-GUI Symbol Audit** | `llvm-nm -C --defined-only` across all `67` `.windows.authoring.x86_64.llvm.a` archives (`332,907` defined symbols) | `EditorNode::` **0**, `InspectorDock::` **0**, `FileSystemDock::` **0**, `CanvasItemEditor::` **0**, `Node3DEditor::` **0**, `EditorThemeManager::` **0** | **PASS** |
| **Warm Daemon Boot `<1s`** | `system.ping` over `--headless --rendering-driver vulkan --daemon-stdio` | **`492.0 ms`** min / `496.9 ms` avg (`rc=0`, `ok=true`, `stdout_lines=1`, `0` stray bytes, `0` leaks) | **PASS** |
| **Warm Daemon Boot (dummy)** | `system.ping` over `--headless --rendering-driver dummy --daemon-stdio` | **`152.6 ms`** min / `153.0 ms` avg (`rc=0`, `ok=true`, `stdout_lines=1`, `0` stray bytes, `0` leaks) | **PASS** |
| **Runtime `ClassDB` Parity** | `tests/gates/verify_classdb_parity.py` (`1,000` upstream vs `1,047` authoring) | **0** missing classes, properties, methods, signals, constants, enums (`100.0%` parity) | **PASS** |
| **`test_protocol_and_system`** | `tests/agent_parity/run_parity_suite.py` | `390.8 ms` — `117` commands, native + NDJSON & Content-Length JSON-RPC 2.0 | **PASS** |
| **`test_warm_sockets_and_cli_mcp`** | `tests/agent_parity/run_parity_suite.py` | `668.8 ms` — TCP warm socket + `.godot/agent_daemon.json` + CLI + MCP (`118` tools, `tools/list` + `tools/call`) + one-shot CLI | **PASS** |
| **`test_atomic_transaction_rollback`** | `tests/agent_parity/run_parity_suite.py` | `16.8 ms` — `op_index=3`, `code=INVALID_PROPERTY_TYPE`, `expected_schema` returned, 100% byte-for-byte rollback (deleted created `.tscn`, restored `base.tscn` & `project.godot` SHA-256 exact) | **PASS** |
| **`test_assets_and_reference_safe_fs`** | `tests/agent_parity/run_parity_suite.py` | `249.8 ms` — `.png` (`.ctex`), `.wav`, `.glb`, `.csv`, `.ttf` imported, deterministic `uid://`, ref-safe `fs.rename`/`move`/`remove` (`DEPENDENCY_CONFLICT`) | **PASS** |
| **`test_geometry_and_rigging`** | `tests/agent_parity/run_parity_suite.py` | `192.3 ms` — Sprite2D(4), Mesh3D (trimesh/convex/VHACD/xatlas UV2/LOD/outline/MultiMesh), CSG(2), Rig(6) | **PASS** |
| **`test_baking_services`** | `tests/agent_parity/run_parity_suite.py` | `767.7 ms` — `navigation_mesh_3d`, `navigation_polygon_2d`, `occluder_3d`, `voxel_gi`, `lightmap_gi` (Vulkan RD), `particles_sdf_3d`, `mesh_library` | **PASS** |
| **`test_declarative_solvers`** | `tests/agent_parity/run_parity_suite.py` | `159.6 ms` — TileSet(7), TileMapLayer terrain solver (12 cells), GridMap(5 cells), NavPoly, Animation(9) | **PASS** |
| **`test_sim_and_offscreen_gpu_capture`** | `tests/agent_parity/run_parity_suite.py` | `877.1 ms` — 120 unlocked physics ticks + scheduled inputs + 4 GPU buffers in `145 ms`; `player_x=3.00`, `crate_y=0.59`, `rgb_colors=6037`, **bit-exact** `node_id_mask` legend `5/5` visible 3D+2D nodes (`0` blended/AA pixels across `196,608` pixels) | **PASS** |
| **`test_debugger_and_script_telemetry`** | `tests/agent_parity/run_parity_suite.py` | `16.9 ms` — `RUNTIME_SCRIPT_ERROR` at `res://scripts/crash_seed.gd:9` in `trigger_bug()` with `stack_trace` + `locals={hp:42, tag:'hero'}` + `GDSCRIPT_COMPILE_ERROR` + `SHADER_COMPILE_ERROR` + `Performance` metrics | **PASS** |
| **`test_project_export_and_run_exe`** | `tests/agent_parity/run_parity_suite.py` | `936.1 ms` — exported `84,058,008` B standalone Windows `.exe` + `.pck` + `.zip`; executed `.exe --headless --quit-after 5` -> `rc=0` (`208 ms`) | **PASS** |
| **`test_parity_matrix_coverage`** | `tests/agent_parity/run_parity_suite.py` | `9.5 ms` — **`149 / 149` (`100.0%`)** `extract_to_authoring_service` entries mapped to passing tests | **PASS** |
| **`test_daemon_clean_teardown`** | `tests/agent_parity/run_parity_suite.py` + no-`sim.stop` probe | `rc=0`, `0` ObjectDB leaks (both normal shutdown and abrupt disconnect with active `SubViewport`) | **PASS** |

---

## 9. Phase 5 Verified Results — Build-Time Agent Docs & All 4 Final Acceptance Gates

Phase 5 added build-time API doc generation (`--generate-agent-docs`), authored progressive-disclosure agent documentation (`AGENTS.md` + `docs/`), and verified all 4 Final Acceptance Gates end-to-end on the rebuilt `bin/godot-agent.exe` (`104,907,264` B).

### Build-Time Agent Doc Generator & Progressive-Disclosure Docs
- **Implementation:** `authoring/docgen/agent_doc_generator.{h,cpp}`, wired via `authoring/SCsub` and `main/main.cpp` (`bin/godot-agent.exe --headless --rendering-driver dummy --generate-agent-docs docs/api` -> `rc=0`, `stderr_bytes=0`, `0` ObjectDB leaks).
- **Hard Line Caps & Purity Audit:**
  - `AGENTS.md`: **`60` lines** (`<= 150` hard cap)
  - `docs/INDEX.md`: **`68` lines** (`<= 150` hard cap)
  - Generated `docs/api/`: `31` files (`index.json`, `templates.md`, `errors.md`, `17` `commands/*.md` covering `118` commands, `11` `classes/*.md` covering `985` `API_CORE` runtime classes)
  - Authored docs: `9` files (`AGENTS.md`, `docs/INDEX.md`, `docs/protocol/{envelope,cli_and_mcp}.md`, `docs/workflows/{project_and_scenes,assets_and_import,geometry_tiles_and_baking,sim_capture_and_debug,export_and_packaging}.md`)
  - **Zero GUI click-path instructions:** `0` hits across all `40` doc files; `206 / 206` JSON examples validated against live `system.schema`; `0` broken doc links.

### Final Acceptance Gates Summary (4 / 4 PASS)

| Gate | Harness / Runner | Exact Verified Metrics | Status |
| :--- | :--- | :--- | :---: |
| **Gate 1 — Zero-GUI, `<1s` Warm Boot & 100% Runtime `ClassDB` Parity** | `python tests/gates/run_all_gates.py` + `tests/gates/verify_classdb_parity.py` (`qa/gate3/all_gates_report.json`) | `llvm-nm -C --defined-only` across `67` `.a` archives (`332,966` symbols) + `bin/godot-agent.exe`: **`0`** `EditorNode::`/`InspectorDock::`/`FileSystemDock::`/`CanvasItemEditor::`/`Node3DEditor::`/`EditorThemeManager::` symbols. Warm stdio `system.ping`: **Vulkan `362.7 ms` min / `385.6 ms` avg**, **Dummy `91.6 ms` min / `92.6 ms` avg** (`ok: true`, `0` stray stdout bytes, `0` leaks). Runtime `ClassDB`: `1,000` upstream vs `1,047` authoring -> **`0`** missing classes/properties/methods/signals/constants/enums (**100.0%**). | **PASS** |
| **Gate 2 — 100% Authoring Parity Audit** | `python tests/agent_parity/run_parity_suite.py` (invoked via `run_all_gates.py`) | **`12 / 12 PASSED, 0 FAILED`** (`4,617.1 ms`), **`149 / 149` (`100.0%`)** `extract_to_authoring_service` items in `.agents/parity_matrix.json` covered, `rc=0`, `0` ObjectDB leaks. | **PASS** |
| **Gate 3 — Visual & Export E2E** | `python tests/gates/run_gate3_visual_export.py` (100% daemon-built, zero manual `.tscn`/`.tres`/`.import` edits) | Raw `.glb` (`beacon.glb`), `.png` (`terrain_atlas.png`, `floor_checker.png`), `.wav` (`chime.wav`) imported via `asset.scan`/`asset.import` with deterministic `uid://` (`.scn`/`.ctex`/`.sample`). Combined 2D (`TileSet` + `auto_slice_atlas` + `configure_terrains` + `paint_terrain` `40` cells) + 3D (`.glb` + `geom.mesh_create_vhacd_collisions` `6` hulls + `bake.navigation_mesh_3d` `19` polygons) + `Control` HUD + `AudioStreamPlayer`. 120 unlocked ticks (`640x480` Vulkan GPU in `111.5 ms`, `0` diagnostics): `Player.x=1.883`, `FallingCrate.y=0.565`, HUD updated live, smooth depth (`109` levels), bit-exact `node_id_mask` (`8/8` visible 3D+2D+UI nodes, `0` stray/AA pixels across `307,200` px). Exported `qa/gate3/build/gate3_game.exe` (`82,805,816` B) -> `--headless --quit-after 5` **`rc=0`** (`216.7 ms`); `0` ObjectDB leaks. | **PASS** |
| **Gate 4 — True Blind Agent-Docs Proof** | Isolated clean-room dir `godot-agent-blind-eval/` (ONLY `bin/`, `templates/`, `tools/`, `AGENTS.md`, `docs/`, `challenge/`); zero C++ source or external doc access | **Round 1 (`blind-tester`):** Completed full 3D game, caught seeded `RUNTIME_SCRIPT_ERROR`, patched, captured RGB + `8/8` `node_id_mask`, exported `83,128,640` B `.exe` (`rc=0`), and surfaced 4 doc friction points (`script.patch` `old_text`/`new_text`, `asset.scan` before `project.export`, same-batch `.gd` note, `sim_capture_and_debug.md` legend/stack keys), which were immediately fixed in `docs/workflows/*.md`. **Round 2 (`blind-tester-2`, clean-room re-run):** **Zero command failures on first attempt**, lazily consulted only **6** doc files (`AGENTS.md` + 5 sub-docs). Caught exact seeded `RUNTIME_SCRIPT_ERROR` at `res://scripts/player_controller.gd:42` in `_apply_boost_pulse` (`locals: {speed_mult: 1.5, current_tick: 30, player_tag: "runner_01", boost_charge: 150, pulse_target: null}`). Patched via `script.patch` (`validate: true`), re-verified `0` runtime errors, `Player.position = [6.94, 0.80, 0.0]`, `boost_active = true`, `score = 25`, bit-exact `9/9` `node_id_mask` (`0` unmatched pixels), visually caught & fixed HUD backdrop padding via `read_file` + legend `bbox`, and exported `83,035,536` B standalone `blind_game.exe` -> `--headless --rendering-driver dummy --quit-after 5` **`rc=0`**. Final 2-line doc polish (`bbox` `[x,y,w,h]` & Windows PowerShell wait note) applied prior to commit. | **PASS** |

### Archived Visual & QA Evidence (`qa/`)
- **Gate 3 RGB:** `qa/gate3/frame_rgb.png` (sunlit 3D golden `.glb` arch, fallen orange crate, cyan hero capsule, 2D bottom `TileMapLayer` strip, crisp top-left `Control` HUD)
- **Gate 3 Depth:** `qa/gate3/frame_depth.png` (linearized 3D eye-space depth buffer)
- **Gate 3 Node-ID Mask:** `qa/gate3/node_id_mask.png` (bit-exact) & `qa/gate3/node_id_mask_viz.png` (false-color visualization)
- **Gate 3 Reports & Export Binary:** `qa/gate3/all_gates_report.json`, `qa/gate3/gate3_report.json`, `qa/gate3/build/gate3_game.exe`
- **Gate 4 Blind Agent Game RGB:** `qa/gate4_blind_game_rgb.png` (clean-room blind agent 3D runner with procedural sky, lit runway + directional shadows, orange capsule player, 4 colored goal pillars, and crisp HUD)

---

## 10. Obscura Branding & GitHub Publication

- **Brand Identity:** Branded as **Obscura** (`Obscura Engine`, `short_name = "obscura"`, `website = "https://github.com/FarmerCarry/obscura"`) in `version.py` while keeping `major=4, minor=8, patch=0, status="rc"` intact for 100% template and `.tscn`/`.tres` compatibility.
- **Backward-Compatible Tooling & Binaries:** Added `tools/obscura-cli.py` and `tools/obscura-mcp.py` forwarding wrappers (preferring `bin/obscura.exe` with fallback to `bin/godot-agent.exe`), keeping `tools/godot-agent-cli.py`, `tools/godot-agent-mcp.py`, and `bin/godot-agent.exe` fully intact.
- **Documentation & Publication:** Replaced `README.md` with the publication-grade Obscura technical README, updated `AGENTS.md` (`60` lines) and `docs/INDEX.md` (`68` lines) headings/references, rebuilt `target=authoring`, smoke-verified `bin/obscura.exe`, and published clean source repository to `https://github.com/FarmerCarry/obscura` (`main` branch).

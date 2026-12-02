# Obscura Telemetry Audit & Performance Optimization Roadmap

**Scope:** Source-level telemetry accuracy audit, delivered P0–P8 performance engineering verification (`v4.8-rc-pre-opt` -> `v4.8-rc-perf-opt` -> `v4.8-rc-p0-p8`), live 3-wave benchmark telemetry, and next-horizon optimization roadmap for Obscura (`target=authoring`, Godot 4.8 headless authoring daemon).  
**Audited & Verified Sources:** `main/main.cpp`, `main/performance.cpp`, `core/os/memory.cpp`, `core/io/json.cpp`, `servers/display/display_server_headless.cpp`, `servers/rendering/rendering_device.{h,cpp}`, `servers/rendering/renderer_rd/renderer_compositor_rd.cpp`, `scene/resources/compositor.h`, `authoring/daemon/authoring_daemon.cpp`, `authoring/core/{authoring_service,authoring_session}.cpp`, `authoring/protocol/protocol_schema.cpp`, and `authoring/services/{debugger,sim_capture,scene,asset,filesystem,geometry,bake,tilemap,project,gridmap,animation}_service.cpp`.

---

## Executive Summary

Across **3 verified benchmark waves** (`v4.8-rc-pre-opt` -> `v4.8-rc-perf-opt` -> `v4.8-rc-p0-p8`), Obscura remediated its core headless telemetry blind spots and delivered all **9 ranked performance projects (`P0–P8`)** while maintaining **100% protocol compatibility** (`117` schema commands + `system.shutdown` = `118`), **`0` forbidden GUI symbols** across 67 archives (`333,157` symbols), **`100.0%` ClassDB parity** (`1,047` authoring vs `1,000` upstream), **`12/12` Parity Suite (`149/149` matrix items)**, bit-exact `node_id_mask` (`stray_px=0`), **`0` ObjectDB leaks**, and **`21/21 PASS` (`0 WARN`, `0 FAIL`)** on the CI deploy gate:

- **32.11x faster** 50-op atomic `scene.patch` batches (`245.900 ms` -> **`7.657 ms`**, `-96.89%`, **P6**).
- **20.72x faster** warm TCP socket `system.ping` p50 (`0.808 ms` -> **`0.039 ms`**, `-95.17%`, **P2/P6**); **16.17x faster** NDJSON stdio ping (`0.776 ms` -> **`0.048 ms`**).
- **3.87x faster** `1280x720` 4-buffer GPU capture (`129.507 ms` -> **`33.449 ms`**, `-74.17%`, **P0/P5**); **2.59x faster** `640x480` 4-buffer capture (`57.658 ms` -> **`22.273 ms`**, `-61.37%`); **3.10x faster** Gate 3 120-tick GPU capture (`252.7 ms` -> **`81.4 ms`**).
- **3.41x faster** atomic rollback (`7.539 ms` -> **`2.208 ms`**, `-70.71%`, **P1/P6**).
- **Sub-millisecond** reverse-dependency lookup (`fs_owners_120files_ms` = **`0.702 ms`** p50 / `0.863 ms` p95, **P3**) and **`4.813 ms`** flat 2,000-cell `tilemap.set_cells` (**1.89x** vs Wave 1 JSON objects, **P2/P7**).
- **Full-stack observability live**: `debug.get_metrics` reports OS RSS/Peak RSS (`397.6 MB` / `413.8 MB` vs `77.7 MB` `static_bytes`), per-command RPC `p50`/`p95` histograms (`serialize_usec_total = 1,426 us` across 196 requests = `~7.3 us/req`), sub-pass capture breakdown (`gpu_readback` / `encode` / `stats` / `parallel_encode_wall_usec` + `RD::capture_timestamp`), and valid Chrome Trace / Perfetto JSON export (**`840` live events**).
- **End-to-end Acceptance Gates (`tests/gates/run_all_gates.py`)**: **`11,559.2 ms`** total wall time (down from `16,752.5 ms`, **`-31.0%`**); SCons `target=authoring` build clean in **`14.72 s`**.

---

## Part 1 — Telemetry Accuracy & Comprehensiveness Assessment

### 1.1 Telemetry Surface Audit Matrix (Pre-Opt Baseline vs. Post-Wave-2 State)

| Telemetry Surface | Source Location (Live) | What It Measures | Baseline Accuracy / Overhead Defect | Status After Wave 2 (`v4.8-rc-p0-p8`) |
| :--- | :--- | :--- | :--- | :--- |
| **`debug.get_metrics`** | `debugger_service.cpp:1440-1575` | `Performance::MONITOR_MAX`, OS RSS/Peak RSS, daemon RPC histograms, sim snapshot, optional Chrome Trace export (`export_trace_path`, `clear_trace`) | `time.*` frozen at `0.0`; `memory.static_bytes` missed OS RSS/driver/thirdparty heaps; no RPC, sim, or trace export | **Remediated & Verified:** Exposes `time.daemon_loop_bypassed`, `time.uptime_msec`, `memory.process_rss_bytes`, `memory.process_peak_rss_bytes`, `memory.untracked_rss_bytes`, `sim`, `daemon`, `trace_export_path`, and `trace_exported_events`. |
| **`debug.objectdb_snapshot`** | `debugger_service.cpp:1577-1690` | Live `ObjectDB::debug_objects()` walk (`total_objects`, `node_count`, `orphan_node_count`, `resource_count`, `top_classes`, `by_class`) | Accurate for `ObjectDB`, but `O(N_objects)` synchronous stop-the-world walk; blind to non-ObjectDB server RIDs (`RenderingServer`/`PhysicsServer`/`NavigationServer`) | **Accurate for `ObjectDB` (`0` leaks enforced):** RID-level leak auditing remains a Next-Horizon item (**N2**). |
| **`debug.get_diagnostics`** | `debugger_service.cpp:435-510, 1300-1360` | In-process & remote errors/warnings, live GDScript stack + locals/members, captured logs | `_push_diagnostic_locked` / `_push_log_locked` previously used `O(N)` `Vector::remove_at(0)` memmoves under `capture_mutex` | **Remediated & Verified:** Upgraded to `O(1)` bounded circular ring buffers (`head`/`count`). |
| **`debug.poll`** | `debugger_service.cpp:540-850, 1180-1300` | Drains `EditorDebuggerServer` TCP/WS messages from child `--remote-debug` processes (`error`, `output`, `performance:profile_frame`, `servers:profile_frame`, `visual:profile_frame`, `servers:memory_usage`) | Previously used `O(64)` `Array::remove_at(0)` shifts on `last_profile_frames` / `last_visual_frames`; multi-session overwrite; 5 ms fixed sleep | **Partially Remediated:** `last_profile_frames` (`debugger_service.cpp:784-792, 1279`) and `last_visual_frames` upgraded to `O(1)` circular rings. Multi-session remote profiler aggregation remains Next-Horizon (**N3**). |
| **`Performance` Monitors** | `main/performance.cpp:155-298` | Engine FPS, process/physics/nav time, `Memory::get_mem_usage()`, `MessageQueue`, `ObjectDB`, `RenderingServer` draw calls/VRAM/pipeline compilations | `TIME_*` frozen at `0.0` in daemon mode (`main/main.cpp:5125-5138`); `MEMORY_STATIC` omits aligned/driver/thirdparty heaps and zeros when `!DEBUG_ENABLED`; `RENDER_TOTAL_*` reflects last auxiliary draw pass | **Mitigated via Additive Telemetry:** `daemon_loop_bypassed: true` flags the `TIME_*` freeze; OS RSS + `sim` snapshot provide true wall-clock & memory ground truth. `RENDER_TOTAL_*` aux-pass overwrite clears once full MRT lands (**N1**). |
| **`AuthoringDaemon`** | `authoring_daemon.cpp:584-960` | Wire framing (NDJSON / Content-Length over stdio & TCP/AF_UNIX), JSON parse, command dispatch, atomic commit/rollback, UTF-8 serialization | Baseline had **zero** RPC counters/histograms/phase timings, byte-by-byte `fgetc`, Nagle TCP delay, double-locked spec copies, and no trace spans | **Remediated & Verified:** Per-command 64-sample ring (`p50`/`p95`/`min`/`max`/`avg`/`last`), `parse`/`exec`/`serialize`/`rollback` totals, single-lock `resolve_command`, chunked `fgets`, `TCP_NODELAY`, UTF-8 streaming serializer, and 2,048-entry Chrome Trace span ring (`authoring_daemon.cpp:584`). |
| **`SimCaptureService`** | `sim_capture_service.cpp:565-895, 1980-2360` | Unlocked physics stepping + 4-buffer offscreen GPU capture (`rgb`, `depth`, `normal`, `node_id_mask`) | Baseline reported only coarse physics `elapsed_ms`, zero per-pass timings, zero GPU/readback/PNG split, and zero trace spans | **Remediated & Verified:** Full `timing_usec` (`physics`, `rgb`, `depth`, `normal`, `node_id_mask`, `<pass>_{gpu_readback,encode,stats}_usec`, `parallel_encode_wall_usec`, `gpu_timestamps` via `RD::capture_timestamp`), `SimCaptureService::get_telemetry_snapshot()`, and 2,048-entry Chrome Trace ring (`sim_capture_service.cpp:768`). |
| **Authoring Services (`asset.*`, `geom.*`, `bake.*`)** | `asset_service.cpp`, `geometry_service.cpp`, `bake_service.cpp` | Asset import/reimport/scan, 2D/3D geometry generation (`vhacd`, `xatlas`), nav/occluder/GI bakes | Baseline reported zero internal stage breakdown | **Remediated & Verified:** `asset.{import,reimport,scan}` emit `timing_usec` (`scan_usec`, `import_usec`, `uid_save_usec`, `total_usec`); all 13 `geom.*` and 7 `bake.*` commands emit `timing_usec` (`load_usec`, `compute_usec`, `save_usec`, `total_usec`). |

---

### 1.2 Root Causes of Core Telemetry Accuracy Gaps (Verified in Engine Source)

1. **`Main::iteration()` Early Return Freezes `Performance::TIME_*` at `0.0` (`main/main.cpp:5125-5138` vs `:5141-5364`):**
   - Whenever `AuthoringDaemon::is_active()` is true, `Main::iteration()` increments `_process_frames`, runs `AuthoringDaemon::step_iteration()`, flushes `message_queue`, and returns immediately.
   - `Engine::_fps` (`main/main.cpp:5354`) and `performance->set_{process,physics_process,navigation_process}_time()` (`:5355-5357`) never execute, leaving `TIME_FPS`, `TIME_PROCESS`, `TIME_PHYSICS_PROCESS`, and `TIME_NAVIGATION_PROCESS` frozen at `0.0`.
   - **Remediation:** `debug.get_metrics` now explicitly sets `time.daemon_loop_bypassed = true`, adds `time.uptime_msec`, and exposes live simulation throughput (`effective_tick_hz`, `last_usec_per_tick`, `last_capture_total_usec`, `last_pass_usec`) via top-level `sim`.
2. **`Performance::MEMORY_STATIC` Under-Reports True Process Footprint (`main/performance.cpp:263-266`, `core/os/memory.cpp:42-59, 82-113, 204-218`):**
   - `Memory::get_mem_usage()` tracks only `Memory::alloc_static`/`realloc_static` under `DEBUG_ENABLED`. It omits `Memory::alloc_aligned_static` (`core/os/memory.cpp:47-59`), Vulkan/D3D12 ICD & VMA host heaps (`servers/display/display_server_headless.cpp:64-115`), C++ STL/`std::string`/`malloc`, and thirdparty libraries (`xatlas`, `vhacd`, `oidn`, `clipper2`, `libpng`, `ufbx`).
   - **Live Proof from Wave 3 (`qa/perf/latest_report.json`):** `static_bytes = 77,718,364 B` (`74.1 MiB`) while true OS `process_rss_bytes = 397,619,200 B` (`379.2 MiB`) and `process_peak_rss_bytes = 413,761,536 B` (`394.6 MiB`) — confirming **`~320 MiB` (`80.5%` of actual RSS)** was previously invisible to `Performance::MEMORY_STATIC`!
3. **Missing Daemon RPC Histograms, Phase Timings & `O(N)` Ring Shifts (`authoring_daemon.cpp`, `debugger_service.cpp`):**
   - Resolved across Wave 1 & Wave 2: `AuthoringDaemon` records per-command `p50`/`p95` + phase totals (`parse`/`exec`/`serialize`/`rollback`) + 2,048-entry Chrome Trace spans; `DebuggerService` uses `O(1)` circular rings for both in-process diagnostics/logs and remote `last_profile_frames`/`last_visual_frames`.
4. **Missing Per-Pass & Sub-Pass GPU Capture Attribution (`sim_capture_service.cpp`):**
   - Resolved across Wave 1 & Wave 2: `sim.step_and_capture` emits per-pass `<pass>_usec`, `<pass>_{gpu_readback,encode,stats}_usec`, `parallel_encode_wall_usec`, and `RD::capture_timestamp` `gpu_timestamps`.

---

## Part 2 — Verified 3-Wave Benchmark Results (`v4.8-rc-pre-opt` -> `v4.8-rc-perf-opt` -> `v4.8-rc-p0-p8`)

### 2.1 Build & Acceptance Gates Summary (`tests/gates/run_all_gates.py`)

| Gate / Check | `v4.8-rc-perf-opt` (Wave 2) | `v4.8-rc-p0-p8` (Wave 3) | Delta / Status |
| :--- | ---: | ---: | :--- |
| **SCons `target=authoring` Build** | Clean (`rc=0`) | **`14.72 s`** (`16.81 s` wall, `rc=0`) | PASS |
| **API Docs (`--generate-agent-docs docs/api`)** | `118` cmds, `0` leaks | **`118` cmds** (`117` schema + `system.shutdown`), `985` `API_CORE` classes, `0` leaks | PASS |
| **Total `run_all_gates.py` Wall Time** | `16,752.5 ms` | **`11,559.2 ms`** | **-31.0%** (PASS) |
| **Gate 1a — Zero-GUI Binary Audit** | `0` GUI symbols | **`0` GUI symbols** (67 archives, `333,157` defined symbols) | PASS |
| **Gate 1b — Warm Boot (`vulkan` / `dummy`)** | `782.3 ms` avg / `~90 ms` | Vulkan min **`335.6 ms`** avg **`443.8 ms`** (**-43.3%**); Dummy min **`89.2 ms`** avg **`90.2 ms`**; `stray_stdout=0`, `leaks=0` | PASS |
| **Gate 1c — ClassDB Parity** | `100.0%` | `1,000` upstream vs `1,047` authoring (`+47`, **`100.0%`**) | PASS |
| **Gate 2 — Agent Parity Suite** | `7,319.1 ms` (`12/12`, `149/149`) | **`4,646.3 ms`** (**-36.5%**), **`12/12 PASS`**, **`149/149` (100.0%)** matrix | PASS |
| **Gate 3 — Visual + Export E2E** | 120-tick GPU capture `252.7 ms` | **120-tick GPU capture `81.4 ms`** (**-67.8% / 3.10x**), 4 deterministic `uid://` imports, 40 tiles, 6 VHACD hulls, 19 NavMesh3D polys, bit-exact `node_id_mask` = 8 nodes (`stray_px=0`), exported `.exe` `82,805,816 B` (smoke `rc=0` in `199.4 ms`), `leaks=0` | PASS |

### 2.2 3-Wave Performance Deploy Gate Comparison (`qa/perf/history.jsonl` — 21/21 PASS, 0 WARN, 0 FAIL, 0 Leaks)

| Metric | Wave 1 (`v4.8-rc-pre-opt`) | Wave 2 (`v4.8-rc-perf-opt`) | Wave 3 (`v4.8-rc-p0-p8`) | Cum Δ (W1→W3) | Speedup | Primary Driver |
| :--- | ---: | ---: | ---: | ---: | ---: | :--- |
| `batch_scene_patch_50ops_ms` | `245.900 ms` | `256.699 ms` | **`7.657 ms`** | **`-96.89%`** | **`32.11x`** | **P6b/P6c** (`ClassDB` prop cache + in-place coalesced save) |
| `ping_tcp_socket_p50_ms` | `0.808 ms` | `0.813 ms` | **`0.039 ms`** | **`-95.17%`** | **`20.72x`** | **P6a/P2a/P2b** (`O(1)` `get_command_count` + UTF-8 writer + `TCP_NODELAY`) |
| `ping_tcp_socket_p95_ms` | `0.926 ms` | `0.953 ms` | **`0.054 ms`** | **`-94.17%`** | **`17.15x`** | **P6a/P2a/P2b** |
| `ping_stdio_ndjson_p50_ms` | `0.776 ms` | `0.850 ms` | **`0.048 ms`** | **`-93.81%`** | **`16.17x`** | **P6a/P2a/P2b** (+ chunked `fgets`) |
| `ping_stdio_content_length_p50_ms` | `0.772 ms` | `0.806 ms` | **`0.051 ms`** | **`-93.39%`** | **`15.14x`** | **P6a/P2a/P2b** |
| `sim_capture_1280x720_4buf_ms` | `129.507 ms` | `122.865 ms` | **`33.449 ms`** | **`-74.17%`** | **`3.87x`** | **P0/P5** (shared guard, 1-frame settled aux, 4-way parallel fast PNG) |
| `atomic_rollback_ms` | `7.539 ms` | `8.151 ms` | **`2.208 ms`** | **`-70.71%`** | **`3.41x`** | **P1/P6b** (CoW settings + cached prop validation + faster rollback) |
| `sim_capture_640x480_4buf_ms` | `57.658 ms` | `53.909 ms` | **`22.273 ms`** | **`-61.37%`** | **`2.59x`** | **P0/P5** |
| `authoring_pipeline_ms` | `282.977 ms` | `294.656 ms` | **`213.905 ms`** | **`-24.41%`** | **`1.32x`** | **P1/P2/P6/P7/P8** (full E2E authoring pipeline) |
| `large_payload_tilemap_2000cells_ms` | `9.114 ms` | `7.170 ms` | **`7.721 ms`** | **`-15.28%`** | **`1.18x`** | **P2a/P2b** (legacy object-array payload) |
| `boot_vulkan_ms` | `365.240 ms` | `360.701 ms` | **`332.339 ms`** | **`-9.01%`** | **`1.10x`** | **P5** (persistent shared SPIR-V shader cache) |
| `peak_rss_mb` | `424.613 MB` | `447.648 MB` | **`394.594 MB`** | **`-7.07%`** | **`1.08x`** | **P1b/P2b/P5** (reduced transient allocs & viewport reuse) |
| `binary_size_mb` | `100.048 MB` | `100.066 MB` | `100.203 MB` | `+0.15%` | `1.00x` | Neutral (+155 KB for P0–P8) |
| `boot_dummy_ms` | `85.175 ms` | `87.590 ms` | `88.882 ms` | `+4.35%` | `0.96x` | Within `<250 ms` SLO (+3.7 ms schema compile at startup) |
| `export_pack_ms` | `25.308 ms` | `25.847 ms` | `27.858 ms` | `+10.08%` | `0.91x` | Within SLO (noise floor) |
| `sim_step_240ticks_ms` | `18.410 ms` | `18.640 ms` | `21.319 ms` | `+15.80%` | `0.86x` | Within SLO (physics engine bound) |
| `objectdb_orphan_nodes` | `0` | `0` | **`0`** | `0.00%` | — | Strict `0`-leak invariant |
| `fs_owners_120files_ms` *(NEW — P3)* | — | — | **`0.702 ms`** (`p95 0.863 ms`) | **NEW** | **PASS** | **P3** (incremental `DependencyGraphCache`) |
| `first_capture_cold_ms` *(NEW — P5)* | — | — | **`67.897 ms`** | **NEW** | **PASS** | **P5** (persistent SPIR-V cache + eager shaders) |
| `bulk_tilemap_flat_2000cells_ms` *(NEW — P2/P7)* | — | — | **`4.813 ms`** | **1.89x vs W1 dict** | **PASS** | **P2/P7** (stride-6 `cells_flat` fast-path) |
| `tileset_autoslice_merge_ms` *(NEW — P7)* | — | — | **`26.049 ms`** | **NEW** | **PASS** | **P7** (scanline Union-Find autoslice + 2-pass atlas merge) |

### 2.3 Live Sub-Pass Capture, Daemon & Chrome Trace Telemetry (`qa/perf/latest_report.json`)

- **Daemon RPC & Chrome Trace (`P2b/P4`):**
  - `requests_total = 196`, `ops_total = 358`, `by_command` populated across `28` distinct commands.
  - **`serialize_usec_total = 1,426 us`** (**`~7.3 us/request`** thanks to single-pass `DaemonResponse::to_utf8_json()`), `parse_usec_total = 16,624 us`, `exec_usec_total = 909,567 us`, `rollback_usec_total = 3,585 us`.
  - **`trace_exported_events = 840`** (valid Chrome Trace / Perfetto JSON merging daemon + sim spans, loadable in `ui.perfetto.dev` and `chrome://tracing`).
- **OS Memory & VRAM Snapshot:**
  - `process_rss_bytes = 397,619,200 B` (`379.2 MiB`), `process_peak_rss_bytes = 413,761,536 B` (`394.6 MiB`), `static_bytes = 77,718,364 B` (`74.1 MiB`), `video_mem_bytes = 112,953,728 B` (`107.7 MiB`).
- **Sub-Pass GPU Capture Breakdown (Demonstrating Parallel PNG Overlap):**
  - **`640x480` (`total_usec = 21,894 us`, `physics = 5,306 us`, `parallel_encode_wall_usec = 3,417 us`):**
    - `rgb`: `8,189 us` (`gpu_readback = 4,875`, `encode = 2,994`, `stats = 387`)
    - `depth`: `3,102 us` (`gpu_readback = 1,499`, `encode = 1,175`, `stats = 428`)
    - `normal`: `2,448 us` (`gpu_readback = 1,163`, `encode = 1,319`, `stats = 0`)
    - `node_id_mask`: `2,844 us` (`gpu_readback = 1,384`, `encode = 1,142`, `stats = 360`)
    - *Sum of 4 per-pass CPU encode+stats = `7,805 us` compressed into `3,417 us` wall time (`2.28x` parallel speedup).*
  - **`1280x720` (`total_usec = 32,646 us`, `physics = 5,453 us`, `parallel_encode_wall_usec = 8,850 us`):**
    - `rgb`: `14,665 us` (`gpu_readback = 5,884`, `encode = 7,615`, `stats = 1,166`)
    - `depth`: `6,363 us` (`gpu_readback = 2,794`, `encode = 2,353`, `stats = 1,216`)
    - `normal`: `5,240 us` (`gpu_readback = 2,506`, `encode = 2,734`, `stats = 0`)
    - `node_id_mask`: `6,043 us` (`gpu_readback = 2,480`, `encode = 2,525`, `stats = 1,080`)
    - *Sum of 4 per-pass CPU encode+stats = `18,689 us` compressed into `8,850 us` wall time (`2.11x` parallel speedup); GPU+readback across all 4 passes totaled only `13,664 us`.*

---

## Part 3 — Delivered Optimization Portfolio (P0–P8: Implemented & Verified)

| ID | Project | Status | Implemented Mechanism & Live `file:line` References | Verified Quantitative Result |
| :--- | :--- | :--- | :--- | :--- |
| **P0** | Shared `AuxiliaryPassGuard`, Single-Frame Settled Aux & 4-Way Parallel Fast PNG | **Implemented & Verified** | Consolidated `depth`/`normal`/`node_id_mask` under one `AuxiliaryPassGuard` + single `_collect_visible_renderables_recursive` traversal; settles linear tonemap/AA-off in `2` frames on first aux pass and `1` frame per subsequent aux pass (preserving bit-exact `node_id_mask`, `stray_px=0`). Decoupled GPU readbacks from CPU encode/stats and dispatched all passes in parallel via `WorkerThreadPool::add_native_group_task` (`sim_capture_service.cpp:2190`) using `Image::_save_png_to_buffer(true)` (`PNG_IMAGE_FLAG_FAST`, `sim_capture_service.cpp:445`) + direct `img->ptr()` scanlines. | `1280x720` 4-buf: `129.507 ms` -> **`33.449 ms` (`3.87x` / `-74.17%`)**; `640x480` 4-buf: `57.658 ms` -> **`22.273 ms` (`2.59x` / `-61.37%`)**; Gate 3 120-tick capture: `252.7 ms` -> **`81.4 ms` (`3.10x`)**. |
| **P1** | Copy-on-Write `ProjectSettings` Undo & Zero-Copy Disk Staging (`>256 KiB`) | **Implemented & Verified** | **P1a:** `AuthoringTransaction::record_project_setting_key()` (`authoring_session.cpp:255`) logs `{existed_before, old_value}` deltas without `get_property_list()`, wired across `project_service.cpp:563, 660, 710` and `filesystem_service.cpp:403, 447, 483`. **P1b:** `record_file_mutation()` streams files `>256 KiB` in `64 KiB` chunks to `<project>/.godot/.txn_undo/` (`authoring_session.cpp:84`) with `0` heap retention and cleans up on commit/rollback/reset; `64 KiB` chunked copy in `filesystem_service.cpp` and `asset_service.cpp`. | `atomic_rollback_ms`: `7.539 ms` -> **`2.208 ms` (`3.41x` / `-70.71%`)**; `peak_rss_mb`: `424.6 MB` -> **`394.6 MB` (`-7.07%`)**; `0` heap RAM retained for staged files `>256 KiB`. |
| **P2** | Pre-Compiled Schema Validators & Direct UTF-8 Streaming JSON Writer | **Implemented & Verified** | **P2a:** `ProtocolSchema::compile_command_schema()` (`protocol_schema.cpp:884`) pre-compiles every command's `args_schema` once at `register_service()` into `compiled_map` (`authoring_service.cpp:98`), resolved alongside `spec` in `resolve_command()` (`authoring_service.cpp:182`, `authoring_daemon.cpp:668`) and validated via `validate_args_with_compiled()` (`protocol_schema.cpp:957`) using `Dictionary::next()` (zero `keys()` allocs). **P2b:** Single-pass UTF-8 streaming serializer `DaemonResponse::to_utf8_json()` / `to_jsonrpc_utf8_json()` (`protocol_schema.cpp:637-645`, `authoring_daemon.cpp:852, 955`) using `std::to_chars`, direct `Vector*/Color/Packed*Array` emission, and zero eager `to_json_compatible()` deep-cloning. | `serialize_usec_total = 1,426 us` across 196 reqs (**`~7.3 us/req`**); `large_payload_tilemap_2000cells_ms`: `-15.28%`; `bulk_tilemap_flat_2000cells_ms`: **`4.813 ms` (`1.89x` vs W1 dict)**. |
| **P3** | Incremental Reverse-Dependency Graph in `FileSystemService` | **Implemented & Verified** | Per-`project_root` `DependencyGraphCache` (`file_mtime`, `forward_deps`, `reverse_owners`, `basename_index`, lazy `file_resource_type`) with invalidation hooks `FileSystemService::notify_path_mutated()` (`filesystem_service.cpp:690, 1290-1295, 1566, 1754, 1956`) invoked from `AuthoringTransaction` (`authoring_session.cpp:175, 353`). Serves `fs.{owners,move,rename,remove,fix_deps,orphans}` incrementally and removes duplicate `ruid->save_to_cache()` in `_do_move`. | `fs_owners_120files_ms`: **`0.702 ms` p50** (`0.863 ms` p95) on a 120-file `.tscn`/`.tres` project (eliminating full `res://` scans). |
| **P4** | Hardware GPU Timestamp Queries & Chrome Trace / Perfetto Export | **Implemented & Verified** | Render-thread guarded `RD::get_singleton()->capture_timestamp()` (`sim_capture_service.cpp:565, 589, 1985`) + sub-pass `<pass>_{gpu_readback,encode,stats}_usec` & `parallel_encode_wall_usec` (`sim_capture_service.cpp:2187-2340`). Bounded 2,048-entry circular Chrome Trace span rings on `AuthoringDaemon::get_trace_events()` (`authoring_daemon.cpp:584`) and `SimCaptureService::get_trace_events()` (`sim_capture_service.cpp:768`), merged & exported via `debug.get_metrics(export_trace_path, clear_trace)` (`debugger_service.cpp:983, 1449, 1532-1552`). Upgraded remote profiler rings `last_profile_frames`/`last_visual_frames` to `O(1)` circular buffers (`debugger_service.cpp:784-792, 1279`). | **`trace_exported_events = 840`** verified valid Chrome Trace JSON; live sub-pass CPU/GPU/PNG attribution on `640x480` & `1280x720`; `0` ObjectDB leaks. |
| **P5** | Warm Headless `SubViewport` Reuse & Shared Persistent SPIR-V Shader Cache | **Implemented & Verified** | `SimCaptureService::_stop_sim()` detaches/frees `sim_root` and resets viewport state (`UPDATE_DISABLED`) while keeping `sim_viewport` + `RenderSceneBuffersRD` warm across `sim.start`/`sim.stop` (tearing down cleanly in `_destroy_viewport()` at `sim_capture_service.cpp:819, 893` for `0` leaks). `RendererCompositorRD::initialize()` (`servers/rendering/renderer_rd/renderer_compositor_rd.cpp:335`) defaults empty `shader_cache_user_dir` under `AUTHORING_ENABLED` to `OBSCURA_SHADER_CACHE_DIR` or `OS::get_cache_path()/Obscura`, sharing compiled SPIR-V across ephemeral projects. | `first_capture_cold_ms`: **`67.897 ms`** (fresh temp project + fresh Vulkan daemon 4-buf capture); `boot_vulkan_ms`: `365.240 ms` -> **`332.339 ms` (`-9.01%`)**; Gate 1b avg Vulkan boot: `782.3 ms` -> **`443.8 ms` (`-43.3%`)**. |
| **P6** | Persistent In-Place `scene.patch`, `ClassDB` Property Cache & `O(1)` `system.ping` | **Implemented & Verified** | **P6a:** `AuthoringServiceRegistry::get_command_count()` (`authoring_service.cpp:230`) wired to `system.ping` (`protocol_schema.cpp:2422`) eliminating 117 schema reconstructions per ping. **P6b:** `ClassDB` `PropertyInfo` cache (`HashMap<StringName, HashMap<String, PropertyInfo>>`) cleared via `ProtocolSchema::clear_caches()` (`protocol_schema.cpp:878`, `authoring_service.cpp:272`). **P6c:** `AuthoringContext::reuse_open_scene_in_place` / `defer_scene_save` (`authoring_daemon.cpp:635-638`, `scene_service.cpp:517-524`) coalesces consecutive atomic `scene.patch` ops on the same scene into 1 load + 1 save while preserving rollback safety. | `batch_scene_patch_50ops_ms`: `245.900 ms` -> **`7.657 ms` (`32.11x` / `-96.89%`)**; `ping_tcp_socket_p50_ms`: `0.808 ms` -> **`0.039 ms` (`20.72x` / `-95.17%`)**. |
| **P7** | Scanline Union-Find Autoslice, 2-Pass Atlas Merge & Flat Bulk Cell API | **Implemented & Verified** | Direct `uint8_t*` scanlines in `image_rect_has_opaque_pixel`, `autoslice_image_alpha` (`asset_service.cpp:329`, replacing `O(W×H×R²)` `List<Rect2>` with `O(W×H)` 3-row rolling Disjoint-Set Union-Find), and `region_has_opaque_pixels` (`tilemap_service.cpp`). 2-pass single-allocation `cmd_tileset_merge_atlases` + hoisted `TileData` property/default lookup. Additive stride-6 / stride-5 `cells_flat` fast-path on `tilemap.set_cells` (`tilemap_service.cpp:1770-1860, 2402`) and `gridmap.set_cells` (`gridmap_service.cpp:300-382, 664`). | `tileset_autoslice_merge_ms`: **`26.049 ms`**; `bulk_tilemap_flat_2000cells_ms`: **`4.813 ms`** (**1.89x** vs Wave 1 object-array payload); `authoring_pipeline_ms`: **`-24.41%`**. |
| **P8** | Coalesced UID Flush, Parallel Pre-Hashed UIDs, Bulk `MultiMesh` & Sub-Stage Timings | **Implemented & Verified** | Hoisted `ResourceUID::save_to_cache()` and `_ensure_ready_internal()` out of per-file `_import_single_file()`; parallelized SHA-256 UID pre-hashing (`N >= 4`) via `ScopedPrehashedUIDs` + `WorkerThreadPool::add_native_group_task` (`asset_service.cpp:585-619, 1318, 1667`). Replaced `RBMap` CDF + per-instance setters in `geom.multimesh_populate` with contiguous `LocalVector<float>` CDF + `multimesh->set_buffer()` (`geometry_service.cpp:1876`). Added `timing_usec` to `asset.{import,reimport,scan}`, all 13 `geom.*`, and all 7 `bake.*` commands. | Contributes to **`-24.41%`** `authoring_pipeline_ms` (`282.977 ms` -> **`213.905 ms`**) and **`-36.5%`** Gate 2 Parity Suite (`7,319.1 ms` -> **`4,646.3 ms`**); full per-stage telemetry across asset/geom/bake. |

---

## Part 4 — Next-Horizon Opportunities Beyond P0–P8 (N1–N5)

With `P0–P8` delivered and the 3-wave deploy gate green (`21/21 PASS`), the next highest-leverage engineering horizon targets the remaining `13.7 ms` GPU+readback floor on `1280x720` captures, deeper server-level hygiene, and multi-process observability:

1. **N1 — True Single-Pass Forward+ MRT `CompositorEffect` Compute Pass & `RenderingDevice::texture_get_data_async` (`sim_capture_service.cpp`, `scene/resources/compositor.h`, `servers/rendering/rendering_device.h:475`):**
   - *Remaining Bottleneck:* Even after P0's shared guard and 1-frame settled aux passes, `1280x720` 4-buffer capture still executes `rgb` + 3 auxiliary raster passes (`gpu_readback` sum = `13.66 ms` across 4 passes) and overwrites `Performance::RENDER_TOTAL_*` with the final auxiliary pass.
   - *Next Architecture:* Attach an internal C++ `CompositorEffect` (`EFFECT_CALLBACK_TYPE_POST_OPAQUE`, `set_access_resolved_depth(true)`, `set_needs_normal_roughness(true)`) to extract linearized depth (`get_depth_layer(0)` + Reverse-Z inverse projection) and view-space normals (`get_texture("forward_clustered", "normal_roughness")`) directly from the RGB pass via one compute dispatch, plus `RD::texture_get_data_async()` to pipeline all 4 texture readbacks under a single GPU fence.
   - *Expected Gain:* Cuts `1280x720` GPU+readback from `13.66 ms` to **`~5–7 ms`** (bringing total `1280x720` 4-buffer capture under **`~18–22 ms`**) and keeps `Performance::RENDER_TOTAL_*` strictly accurate for the RGB pass.

2. **N2 — Server RID-Level Leak Auditor (`RenderingServer`, `PhysicsServer2D/3D`, `NavigationServer2D/3D`):**
   - *Remaining Blind Spot:* `debug.objectdb_snapshot` and shutdown leak gates strictly verify `0` `ObjectDB` leaks, but cannot detect orphaned raw RIDs (textures, meshes, shaders, physics shapes/bodies, nav regions) allocated directly through servers without an `Object` wrapper.
   - *Next Architecture:* Expose additive `rid_counts` (`rendering`, `physics_2d`, `physics_3d`, `navigation_2d`, `navigation_3d`) on `debug.objectdb_snapshot` / shutdown verification by querying `RID_Owner::get_rid_count()` across core servers.

3. **N3 — Multi-Session Remote Child Profiler Aggregation & Event-Driven `debug.poll` (`debugger_service.cpp`):**
   - *Remaining Blind Spot:* `debug.poll` currently overwrites `latest_monitors` / `latest_profiles` across multiple connected child `--remote-debug` sessions (`debugger_service.cpp:1260-1290`), does not roll remote child metrics into `debug.get_metrics`, and sleeps in fixed `5 ms` `delay_usec(5000)` increments when `timeout_ms > 0`.
   - *Next Architecture:* Key profiler/monitor summaries by `session_id`, expose optional `include_remote_sessions: true` on `debug.get_metrics` (merging remote `servers:profile_frame` / `visual:profile_frame` into Chrome Trace export), and switch `debug.poll` wait loops to socket readiness (`select`/`poll`) instead of fixed `5 ms` sleeps.

4. **N4 — Allowlisted Parallel `ResourceImporter` Fan-Out & Scoped Scene Cache Promotion (`asset_service.cpp`, `geometry_service.cpp`, `bake_service.cpp`):**
   - *Remaining Bottleneck:* `ScopedPrehashedUIDs` parallelizes SHA-256 UID hashing, but `ResourceImporter::import` still runs serialized on the main thread (`efs->set_use_threads(false)`), and chained `geom.*` / `bake.*` commands on unopened scenes still reload via `CACHE_MODE_IGNORE`.
   - *Next Architecture:* Audit and allowlist thread-safe stateless importers (`texture`, `wav`, `image`, `bitmask`, `csv_translation`) for `WorkerThreadPool` batch import, and unify `ScopedSceneEdit` / `ScopedBakeScene` onto an `AuthoringSession::acquire_scene_for_edit()` cache so chained `geom.*` -> `bake.*` pipelines parse and attach a scene once per batch.

5. **N5 — Streaming HDR / Log-Bucketed Latency Histograms & Daemon Sub-Allocator Attribution:**
   - *Remaining Blind Spot:* `AuthoringDaemon`'s 64-sample circular ring per command loses tail spikes beyond the last 64 invocations in long autonomous agent sessions, and `untracked_rss_bytes` (`~320 MiB`) is not yet broken down between Vulkan/D3D12 driver heaps vs `xatlas`/`vhacd`/`oidn` vs C++ STL.
   - *Next Architecture:* Replace the 64-entry sample array with a fixed-size log-linear HDR histogram (`~512 B` per command, exact across unlimited requests) and tag `untracked_rss_bytes` with `VMA`/`RD::get_memory_usage()` driver host allocation counters plus peak RSS delta tracking around `vhacd`/`xatlas`/`oidn` calls.

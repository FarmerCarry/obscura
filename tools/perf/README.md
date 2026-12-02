# Obscura Performance & Deploy Gate Runbook

Zero-dependency Python 3 tooling for continuous performance regression gating, live daemon/GPU telemetry & Chrome Trace export, and 3-wave offline HTML5/SVG observability dashboards.

| Artifact | Purpose |
| :--- | :--- |
| `tools/perf/obscura_perf_monitor.py` | 6-suite deterministic benchmark runner & regression gate comparator (21 metrics in `full`/`quick`) |
| `tools/perf/baselines/windows_x86_64.json` | Host baseline medians, SLO ceilings, warn/fail percentages, and noise floors |
| `tools/perf/generate_dashboard.py` | Pure-stdlib offline HTML5 + inline SVG + vanilla JS 3-wave dashboard generator |
| `.github/workflows/obscura_perf_deploy_gate.yml` | CI deploy gate workflow (PR/push/manual) publishing summary & dashboard |
| `qa/perf/latest_report.json` | Latest structured run report (schema `1.0`) |
| `qa/perf/history.jsonl` | Append-only multi-wave history powering cumulative/step deltas & trend sparklines |
| `qa/perf/deploy_regression_summary.md` | Markdown gate summary appended to `$GITHUB_STEP_SUMMARY` |
| `qa/perf/dashboard.html` | Self-contained dark-theme observability dashboard (open directly in any browser) |

---

## 1. Running `obscura_perf_monitor.py`

All benchmarks run inside isolated `tempfile.TemporaryDirectory()` workspaces so the repository stays clean.

```powershell
# Full 6-suite benchmark (includes Vulkan boot, cold first capture, 240-tick sim, 640x480 & 1280x720 4-buffer GPU capture, P0-P8 probes)
python tools/perf/obscura_perf_monitor.py `
  --bin bin/obscura.exe `
  --mode full `
  --label "v4.8-rc-p0-p8" `
  --fail-on-regression `
  --out-dir qa/perf

# Fast iteration mode (fewer boot iterations, still exercises all suites)
python tools/perf/obscura_perf_monitor.py --bin bin/obscura.exe --mode quick --label "local-dev"

# Headless CPU-only CI mode (skips Vulkan boot and GPU multi-buffer capture)
python tools/perf/obscura_perf_monitor.py --bin bin/obscura.exe --mode dummy-only --fail-on-regression
```

### Key CLI Flags

| Flag | Default | Description |
| :--- | :--- | :--- |
| `--bin <path>` | `bin/obscura.exe` (fallback `bin/godot-agent.exe`) | Target Obscura authoring binary |
| `--mode` | `full` | `full`, `quick`, or `dummy-only` (CI runners without Vulkan GPU) |
| `--baseline <path>` | `tools/perf/baselines/windows_x86_64.json` | SLO and baseline comparator file |
| `--out-dir <dir>` | `qa/perf` | Output directory for `latest_report.json`, `history.jsonl`, `deploy_regression_summary.md` |
| `--label <str>` | auto | Release or wave label (e.g. `v4.8-rc-pre-opt`, `v4.8-rc-perf-opt`, `v4.8-rc-p0-p8`) |
| `--update-baseline` | off | Writes observed `p50` medians back into the baseline JSON file |
| `--fail-on-regression` | off | Exits with code `1` on any `FAIL` metric, forbidden GUI symbol, or ObjectDB leak |
| `--llvm-nm <path>` | auto-detected | Optional `llvm-nm` binary path for the Zero-GUI symbol gate |

### Benchmark Suites Covered

1. **Binary & Hygiene**: `binary_size_mb`, Zero-GUI symbol scan (`forbidden_gui_symbols == 0`), stderr ObjectDB exit leak check (`0` required).
2. **Warm Daemon Boot**: `boot_dummy_ms` (`--rendering-driver dummy`) and `boot_vulkan_ms` (`--rendering-driver vulkan`, SLO `< 1000 ms`).
3. **Protocol & Dispatch**: `system.ping` ×50 over NDJSON stdio, Content-Length stdio, and warm TCP socket (`--daemon-socket 127.0.0.1:0`), 50-op atomic `scene.patch`, 2,000-cell `tilemap.set_cells` (dict & `cells_flat` P2/P7 `bulk_tilemap_flat_2000cells_ms`), and `INVALID_PROPERTY_TYPE` atomic rollback.
4. **Authoring Pipeline & P3/P7 Solvers**: `project.init` + procedural `.png`/`.glb`/`.wav` `asset.import` (`deterministic_uid: true`) + VHACD collisions + UV2 unwrap + TileSet slicing + terrain paint + 3D NavMesh bake (`authoring_pipeline_ms`), plus warm incremental `fs.owners` across 120 files (`fs_owners_120files_ms`, P3) and `asset.slice_sprite_sheet` autoslice + `tileset.merge_atlases` (`tileset_autoslice_merge_ms`, P7).
5. **Simulation & 4-Buffer GPU Capture**: Cold first 4-buffer `640x480` capture in a fresh project (`first_capture_cold_ms`, P5), `sim.step` (240 unlocked ticks), warm `sim.step_and_capture` at `640x480` and `1280x720` (`rgb`, `depth`, `normal`, `node_id_mask` with P0/P4 GPU+Readback / Parallel Fast PNG Encode / Stats sub-stage attribution), Chrome Trace export verification (`daemon_telemetry.trace_exported_events`, P4), `debug.get_metrics`, and `debug.objectdb_snapshot`.
6. **Standalone Export**: `project.export_pack` latency (`export_pack_ms`).

---

## 2. Calibrating Baselines

Baseline budgets live in `tools/perf/baselines/windows_x86_64.json`. Each metric defines:

- `slo_max`: Hard upper ceiling that must never be breached (e.g. `boot_vulkan_ms <= 1000`, `objectdb_orphan_nodes == 0`).
- `baseline`: Expected `p50` reference on the target hardware profile.
- `warn_pct` / `fail_pct`: Relative regression thresholds above `baseline`.
- `noise_floor`: Minimum absolute delta (e.g. in ms) below which sub-millisecond OS jitter will not trigger false alerts.

To recalibrate after an intentional optimization or runner hardware change:

```powershell
# 1. Measure on a quiet host and update baseline medians in-place
python tools/perf/obscura_perf_monitor.py `
  --bin bin/obscura.exe `
  --mode full `
  --label "baseline-calibration" `
  --update-baseline

# 2. Verify the calibrated baseline passes cleanly under strict gating
python tools/perf/obscura_perf_monitor.py `
  --bin bin/obscura.exe `
  --mode full `
  --label "v4.8-rc-p0-p8" `
  --fail-on-regression
```

Never relax `slo_max` for hard invariants (`objectdb_orphan_nodes: 0`, `forbidden_gui_symbols: 0`, `boot_vulkan_ms <= 1000`).

---

## 3. Querying Live Engine Telemetry & Chrome Trace Export (`debug.get_metrics`)

Query runtime metrics — or export a Chrome Trace / Perfetto timeline — directly from any running daemon:

```powershell
# Inspect full telemetry snapshot (OS RSS, sim throughput, daemon per-command histograms)
python tools/obscura-cli.py --project <proj> --driver vulkan debug.get_metrics include_daemon=true reset_daemon_stats=false

# Export Chrome Trace JSON (open in https://ui.perfetto.dev or chrome://tracing)
python tools/obscura-cli.py --project <proj> --driver vulkan debug.get_metrics export_trace_path=qa/perf/trace.json clear_trace=false

# Inspect ObjectDB class distribution and verify 0 orphan nodes
python tools/obscura-cli.py --project <proj> --driver vulkan debug.objectdb_snapshot
```

One-shot JSON envelope example:

```json
{
  "id": "metrics-1",
  "atomic": true,
  "ops": [
    {
      "cmd": "debug.get_metrics",
      "args": {
        "include_daemon": true,
        "reset_daemon_stats": false,
        "export_trace_path": "qa/perf/trace.json",
        "clear_trace": false
      }
    }
  ]
}
```

### Key Telemetry Fields

- **`time.daemon_loop_bypassed`**: `true` in headless daemon mode (`Main::iteration()` returns early, so Godot's `Performance::TIME_FPS`/`TIME_PROCESS` remain `0.0` by design; use `sim` and `daemon` wall-clock counters instead).
- **`memory.process_rss_bytes` / `process_peak_rss_bytes` / `untracked_rss_bytes`**: Real OS working set (`GetProcessMemoryInfo` on Windows, `/proc/self/statm` + `getrusage` on POSIX) compared against `static_bytes`, exposing Vulkan/D3D12 driver heaps and native C++/thirdparty allocations.
- **`daemon`**: Aggregate `requests_total`, `ops_total`, `errors_total`, `rollbacks_total`, `parse_usec_total`, `exec_usec_total`, `serialize_usec_total`, `rollback_usec_total`, `trace_exported_events`, and `by_command.<cmd>` (`count`, `errors`, `p50_usec`, `p95_usec`, `max_usec`, `avg_usec`).
- **`sim` & `capture_breakdown`**: `total_ticks`, `effective_tick_hz`, per-pass timings (`physics_usec`, `rgb_usec`, `depth_usec`, `normal_usec`, `node_id_mask_usec`), and P0/P4 sub-stage timings (`<pass>_gpu_readback_usec`, `<pass>_encode_usec`, `<pass>_stats_usec`).

---

## 4. Interpreting the CI Deploy Gate

`.github/workflows/obscura_perf_deploy_gate.yml` runs on pushes to `main`, pull requests, and manual `workflow_dispatch`:

| Gate Status | Exit Code (`--fail-on-regression`) | Meaning & Action |
| :--- | :---: | :--- |
| **`PASS`** | `0` | All metrics within baseline + noise floor and SLO limits; `0` forbidden GUI symbols; `0` ObjectDB leaks. Safe to deploy. |
| **`WARN`** | `0` | One or more metrics exceeded `warn_pct` above baseline (but stayed below `fail_pct` and `slo_max`). Inspect trend sparkline in `dashboard.html` before merging. |
| **`FAIL`** | `1` | Hard regression (`> fail_pct` above baseline + noise floor), SLO breach, forbidden GUI symbol (`> 0`), or ObjectDB leak (`> 0`). Blocks deployment until fixed or intentionally recalibrated. |

In GitHub Actions:
- Open the run's **Summary** tab to read `qa/perf/deploy_regression_summary.md` inline.
- Download the uploaded `qa/perf/` workflow artifact and open `dashboard.html` locally for full multi-wave drill-down charts.

---

## 5. Regenerating `qa/perf/dashboard.html`

`tools/perf/generate_dashboard.py` uses only the Python 3 standard library and produces a single, 100% offline HTML5 file with inline SVG charts and vanilla JS interactivity (no CDN or external assets).

```powershell
python tools/perf/generate_dashboard.py `
  --report qa/perf/latest_report.json `
  --history qa/perf/history.jsonl `
  --out qa/perf/dashboard.html
```

### Curated Dashboard Views

1. **Executive Deploy Gate & Multi-Wave Progression Header**: Overall `PASS`/`WARN`/`FAIL` badge, binary MB & SHA-256 copy button, Zero-GUI & ObjectDB leak gates, warm boot (`dummy`/`vulkan` vs SLO), Peak RSS, wave history drawer, and automatic **3-Wave Cumulative & Step Progression Banner** (`v4.8-rc-pre-opt` → `v4.8-rc-perf-opt` → `v4.8-rc-p0-p8`).
2. **P0–P8 Delivered Optimization Matrix**: Direct mapping of P0–P8 to live observed metrics (`sim_capture_1280x720_4buf_ms`, `batch_scene_patch_50ops_ms`, `ping_tcp_socket_p50_ms`, `fs_owners_120files_ms`, `tileset_autoslice_merge_ms`, `bulk_tilemap_flat_2000cells_ms`, `first_capture_cold_ms`, `trace_exported_events`) with step and cumulative deltas.
3. **Metric Budget & Deploy Trend Matrix**: Filterable and searchable table of every metric with `p50`/`p95`/`min`, SLO utilization bar, `% Δ Baseline`, `% Δ Prev`, `% Δ Cum`, status pill, and inline SVG sparklines across all waves in `history.jsonl`.
4. **Daemon RPC & Command Latency Explorer**: Parse/exec/serialize/rollback stacked overhead bar, NDJSON vs Content-Length vs Warm TCP Socket comparison chart, top-10 slowest commands SVG chart (`p50` + `p95` markers), and a client-side sortable/searchable command latency table.
5. **Simulation & Multi-Buffer GPU Capture Breakdown**: Unlocked physics step throughput (`ticks/s`, `µs/tick`, `× 60 Hz real-time`), P5 cold first-capture KPI, stacked per-pass GPU timing bars (`640x480` & `1280x720`), and P0/P4 **Sub-Stage Attribution** comparing `GPU+Readback` vs `Parallel Fast PNG Encode` vs `Scanline Stats`.
6. **Memory, VRAM & ObjectDB Hygiene + 5-Pillar Telemetry Scorecard**: OS Process RSS vs Godot `static_bytes` (untracked driver/heap delta), Vulkan VRAM breakdown, ObjectDB `top_classes` bar chart & orphan-node badge, and 5-pillar Telemetry Health Scorecard including **Chrome Trace / Perfetto Export (P4)** readiness.

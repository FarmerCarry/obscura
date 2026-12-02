# Binary Flags, Warm Sockets, CLI & MCP (`docs/protocol/cli_and_mcp.md`)

## 1. Direct Binary Invocation (`bin/godot-agent.exe`)

| Flag | Behavior |
| :--- | :--- |
| `--headless` | Windowless display + null audio (`DisplayServerHeadless`). |
| `--rendering-driver <vulkan\|d3d12\|dummy>` | `vulkan` or `d3d12` enables surfaceless offscreen GPU `RenderingDevice` (required for `sim.step_and_capture`, `bake.lightmap_gi`, `bake.voxel_gi`). `dummy` uses `RasterizerDummy` (~150 ms cold boot). |
| `--path <dir>` / `--project <dir>` | Target Godot project root (`project.godot` directory). |
| `--daemon-stdio` (aliases: `--daemon`, `--authoring-stdio`, `--authoring-daemon`) | Persistent warm stdio daemon (NDJSON + Content-Length). Exits on stdin EOF or `system.shutdown`. |
| `--daemon-socket [endpoint]` | Persistent warm socket daemon. Accepts `127.0.0.1:0` (ephemeral TCP port, default), `127.0.0.1:<port>`, or an `AF_UNIX` socket path (e.g. `./agent.sock`). |
| `--exec '<json>'` | Execute one `DaemonRequest` JSON payload and exit (`rc=0` on `ok:true`). |
| `--exec-file <path.json>` | Read one `DaemonRequest` JSON payload from disk and exit (avoids shell quoting issues). |
| `--generate-agent-docs [dir]` | Introspect live `ClassDB` + `system.schema` and emit `docs/api/**` (default `docs/api`), then exit cleanly. |

## 2. Socket Discovery File (`.godot/agent_daemon.json`)

When launched with `--daemon-socket`, the daemon writes `<project>/.godot/agent_daemon.json` upon binding and deletes it on `system.shutdown`:

```json
{
  "pid": 12345,
  "project_root": "C:/path/to/project",
  "protocol": "ndjson+content-length",
  "transport": "tcp",
  "host": "127.0.0.1",
  "port": 54321,
  "endpoint": "127.0.0.1:54321"
}
```
For `AF_UNIX`, `transport` is `"unix"` and `socket_path` + `endpoint` hold the socket file path.

## 3. Thin Python CLI (`tools/godot-agent-cli.py`)

Zero external dependencies. Routing priority: explicit `--socket` -> auto-discovered `<project>/.godot/agent_daemon.json` -> one-shot `--exec`.

```bash
# Start a persistent GPU-enabled warm daemon for a project
python tools/godot-agent-cli.py --project ./my_game --driver vulkan --start-daemon

# Single command with JSON args
python tools/godot-agent-cli.py --project ./my_game scene.create '{"path":"res://scenes/main.tscn","root_class":"Node3D"}'

# Single command with key=value args (values auto-parsed as JSON if valid)
python tools/godot-agent-cli.py --project ./my_game scene.inspect path=res://scenes/main.tscn max_depth=3

# Atomic batch from file (accepts full DaemonRequest OR raw ops[] array)
python tools/godot-agent-cli.py --project ./my_game --batch ./ops.json

# Raw request JSON (inline) or non-atomic mode
python tools/godot-agent-cli.py --project ./my_game --no-atomic --batch ./best_effort.json

# Stop warm socket daemon cleanly (sends system.shutdown)
python tools/godot-agent-cli.py --project ./my_game --stop-daemon
```
- Override binary path with `--binary <path>` or env `GODOT_AGENT_BIN`.
- Default `--driver` is `vulkan`; pass `--driver dummy` for non-GPU one-shot calls.
- Exits `0` when `resp.ok == true`, `1` otherwise, printing the exact `DaemonResponse` JSON to `stdout`.

## 4. Dynamic MCP Stdio Server (`tools/godot-agent-mcp.py`)

Zero external dependencies. Supports both NDJSON and `Content-Length` framed MCP JSON-RPC 2.0 (`protocolVersion: "2024-11-05"`).

```bash
python tools/godot-agent-mcp.py --project ./my_game --driver vulkan
```
- Auto-connects to `<project>/.godot/agent_daemon.json` (or `--socket`), otherwise spawns and reuses a persistent `--daemon-stdio` child.
- `tools/list` queries live `system.schema` and exposes:
  - Every command as `godot_<domain>_<action>` (e.g. `scene.patch` -> `godot_scene_patch`, `sim.step_and_capture` -> `godot_sim_step_and_capture`), plus
  - `godot_batch` accepting `{atomic?: boolean, ops: [{cmd, args}]}` for multi-op atomic transactions.
- `tools/call` also accepts raw `<domain>.<action>` names and returns `content[0].text` (serialized `DaemonResponse`), `structuredContent`, and `isError: !resp.ok`.

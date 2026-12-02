# Daemon Commands: `debug.*`

Namespace `debug` exposes **10** commands. Invoke via `DaemonRequest` (`{"id":"1","ops":[...]}`) or `tools/godot-agent-cli.py`.

## `debug.start_server`

Start headless EditorDebuggerServer listening on tcp:// or ws:// for remote Godot instances.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `uri` | `string` | no | Listen URI, e.g. 'tcp://127.0.0.1:6007' (default). |
| `port` | `integer` | no | Optional port shortcut (used when uri is omitted). |

```json
{"cmd":"debug.start_server","args":{"uri":"value","port":6007}}
```

## `debug.stop_server`

Stop headless EditorDebuggerServer and close active remote debug sessions.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `kill_child` | `boolean` | no | Also terminate any child process launched via debug.run_project (default true). |

```json
{"cmd":"debug.stop_server","args":{"kill_child":true}}
```

## `debug.run_project`

Launch a child Godot process connected to the headless debugger server via --remote-debug.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `project_path` | `string` | no | Project directory path (defaults to current project root). |
| `scene_path` | `string` | no | Optional scene path (res://...) to run. |
| `executable_path` | `string` | no | Optional executable path (defaults to current binary). |
| `remote_uri` | `string` | no | Remote debugger URI (defaults to active debug server URI). |
| `headless` | `boolean` | no | Pass --headless to child process (default true). |
| `extra_args` | `array<string>` | no | Extra CLI arguments. |

```json
{"cmd":"debug.run_project","args":{"project_path":"value","scene_path":"res://scenes/main.tscn"}}
```

## `debug.poll`

Poll headless EditorDebuggerServer and decode remote errors, output, stack dumps, monitors, and profiler frames.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `timeout_ms` | `integer` | no | Optional wait/poll budget in milliseconds (default 0, max 10000). |
| `max_messages` | `integer` | no | Maximum messages to drain per poll call (default 256). |

```json
{"cmd":"debug.poll","args":{"timeout_ms":0,"max_messages":0}}
```

## `debug.get_diagnostics`

Retrieve structured JSON runtime script/shader/engine errors, stack traces, local variables, and logs.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `since_seq` | `integer` | no | Only return diagnostics with seq > since_seq (default 0). |
| `include_warnings` | `boolean` | no | Include ENGINE_WARNING diagnostics (default true). |
| `include_logs` | `boolean` | no | Include captured log lines (default false). |
| `source` | `string` | no | Filter source: 'all', 'in_process', or 'remote'. |
| `clear` | `boolean` | no | Clear captured buffers after reading (default false). |

```json
{"cmd":"debug.get_diagnostics","args":{"since_seq":0,"include_warnings":true}}
```

## `debug.get_stack_trace`

Return the latest captured or live GDScript stack trace with local variables.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `include_locals` | `boolean` | no | Include local variables per frame (default true). |
| `source` | `string` | no | Stack source: 'auto', 'in_process', or 'remote' (default 'auto'). |

```json
{"cmd":"debug.get_stack_trace","args":{"include_locals":true,"source":"value"}}
```

## `debug.get_metrics`

Read live engine Performance monitors (FPS, frame/physics time, memory, objects, draw calls, physics counts).

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `include_custom` | `boolean` | no | Include custom Performance monitors (default true). |
| `include_daemon` | `boolean` | no | Include AuthoringDaemon telemetry counters and per-command latency stats (default true). |
| `reset_daemon_stats` | `boolean` | no | Reset AuthoringDaemon telemetry counters after snapshotting (default false). |
| `export_trace_path` | `string` | no | Optional output path (res:// or absolute) to export merged Chrome Trace / Perfetto JSON. |
| `clear_trace` | `boolean` | no | Clear daemon and sim Chrome Trace rings after export (default false). |

```json
{"cmd":"debug.get_metrics","args":{"include_custom":true,"include_daemon":true}}
```

## `debug.objectdb_snapshot`

Take a structured snapshot of live ObjectDB instances, counts by class, and orphan nodes.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `include_objects` | `boolean` | no | Include individual object entries (default false). |
| `class_filter` | `string` | no | Optional class name filter (exact or inheritance match). |
| `max_objects` | `integer` | no | Maximum individual objects to return when include_objects is true (default 200). |

```json
{"cmd":"debug.objectdb_snapshot","args":{"include_objects":true,"class_filter":"value"}}
```

## `debug.send_command`

Send a remote debugger command (e.g. 'continue', 'break', 'get_stack_dump', 'scene:request_scene_tree') to a connected session.

| Arg | Type | Req | Description |
| :--- | :--- | :---: | :--- |
| `message` | `string` | yes | Remote debugger message name. |
| `data` | `array` | no | Optional payload array. |
| `session_index` | `integer` | no | Target remote session index (default 0). |

```json
{"cmd":"debug.send_command","args":{"message":"ping"}}
```

## `debug.clear`

Clear all captured in-process and remote diagnostics and logs.

_No arguments (`args: {}`)._

```json
{"cmd":"debug.clear","args":{}}
```


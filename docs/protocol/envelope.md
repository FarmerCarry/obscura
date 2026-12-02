# Protocol Envelope, Framing & Transactions (`docs/protocol/envelope.md`)

All daemon transports (stdio, TCP/AF_UNIX sockets, `--exec`, CLI, MCP) share one C++ schema (`authoring/protocol/protocol_schema.cpp`).

## 1. Request Envelopes

### Native `DaemonRequest`
```json
{
  "id": "req-1",
  "atomic": true,
  "ops": [
    {"cmd": "scene.create", "args": {"path": "res://scenes/main.tscn", "root_class": "Node3D"}},
    {"cmd": "scene.patch", "args": {"path": "res://scenes/main.tscn", "ops": [{"op": "add_node", "parent": ".", "name": "Cam", "type": "Camera3D", "properties": {"position": [0, 2, 5], "current": true}}]}}
  ]
}
```
- `id` (`string`, echoed in response).
- `atomic` (`boolean`, default `true`): when `true`, the first failing op aborts remaining ops, restores all modified/created files byte-for-byte, and closes dirty cached scenes. Set `atomic: false` only when best-effort partial execution is desired.
- `ops` (`Array<{cmd: string, args: object}>`): executed sequentially on the Godot main thread.
- Single-op shorthand is also accepted: `{"id": "1", "cmd": "system.ping", "args": {}}`.

### JSON-RPC 2.0 (Single Command or Batch)
```json
{"jsonrpc": "2.0", "id": 1, "method": "system.ping", "params": {}}
```
```json
{"jsonrpc": "2.0", "id": 2, "method": "daemon.execute", "params": {"atomic": true, "ops": [{"cmd": "system.ping", "args": {}}]}}
```
JSON-RPC 2.0 responses wrap the `DaemonResponse` inside `{"jsonrpc": "2.0", "id": <raw_id>, "result": <DaemonResponse>}`.

## 2. Wire Framing & `stdout` Isolation

- **NDJSON (default):** One compact UTF-8 JSON line terminated by `\n`.
- **Content-Length (LSP/MCP style):** `Content-Length: <byte_len>\r\n\r\n<utf8_json>`. Replies automatically mirror the request's framing.
- **`stdout` isolation:** In `--daemon-stdio` / `--exec` modes, the daemon duplicates OS `stdout` exclusively for protocol frames and redirects `fd 1` + Godot `StdLogger` to `stderr`. Engine banners, `print()`, and Vulkan driver logs never corrupt protocol JSON.

## 3. `DaemonResponse` Schema

```json
{
  "id": "req-1",
  "ok": false,
  "results": [{"path": "res://scenes/main.tscn"}, null],
  "diagnostics": [
    {
      "op_index": 1,
      "code": "INVALID_PROPERTY_TYPE",
      "target": "Node3D.position",
      "message": "Invalid value for property 'Node3D.position': Expected array of 3 numbers.",
      "expected_schema": {
        "godot_type": "Vector3",
        "type": "array",
        "minItems": 3,
        "maxItems": 3,
        "items": {"type": "number"},
        "property": "position"
      }
    }
  ],
  "artifacts": [
    {"kind": "rgb", "path": "C:/.../captures/sim_rgb.png"},
    {"kind": "depth", "path": "C:/.../captures/sim_depth.png"},
    {"kind": "node_id_mask", "path": "C:/.../captures/sim_node_id_mask.png"}
  ]
}
```
- `ok`: `true` iff every op in `ops` succeeded.
- `results`: array aligned 1:1 with executed `ops` (`null` for a failed op).
- `diagnostics`: array of `{op_index, code, target, message, expected_schema?}`. `op_index = -1` indicates envelope/JSON parse error. See `docs/api/errors.md` for all error codes and recovery steps.
- `artifacts` (present when files are emitted): array of `{kind, path}` where `kind` is `"rgb" | "depth" | "node_id_mask" | "export_bin"`.

## 4. Strict Variant JSON Encoding (`ClassDB` Properties)

Used by `scene.create`, `scene.patch`, `resource.create`, `resource.patch`:

| Godot `Variant::Type` | Accepted JSON Representation | Example |
| :--- | :--- | :--- |
| `bool`, `int`, `float`, `String`, `StringName`, `NodePath` | Native JSON scalar | `true`, `42`, `1.5`, `"Player"` |
| `int` (`PROPERTY_HINT_ENUM`) | Integer value OR enum name string (exact/lower/snake_case) | `1` or `"STATIC"` |
| `Vector2` / `Vector2i` | `[x, y]` (2 numbers / integers) | `[32, 32]` |
| `Vector3` / `Vector3i` | `[x, y, z]` (3 numbers / integers) | `[0.0, 1.5, -3.0]` |
| `Vector4` / `Quaternion` / `Plane` / `Rect2` | `[a, b, c, d]` (4 numbers) | `[0, 0, 512, 384]` |
| `Color` | `[r, g, b]` / `[r, g, b, a]` (0..1 floats) OR hex string | `[0.2, 0.8, 0.4, 1.0]` or `"#33cc66"` |
| `Transform2D` / `AABB` | 6 numbers | `[0, 0, 0, 2, 2, 2]` |
| `Basis` | 9 numbers | `[1,0,0, 0,1,0, 0,0,1]` |
| `Transform3D` | 12 numbers (basis columns + origin) | `[1,0,0, 0,1,0, 0,0,1, 0,2,5]` |
| `Object` (`Resource`) | `"res://..."`, `"uid://..."`, `{"class":"BoxMesh","properties":{"size":[2,2,2]}}`, or `null` | `"res://assets/mat.tres"` |

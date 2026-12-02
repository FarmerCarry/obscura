#!/usr/bin/env python3
"""
godot-agent-mcp.py — Zero-external-dependency MCP stdio server for godot-agent.

Dynamically discovers every tool from the daemon's single-source `system.schema`
command and forwards `tools/call` to either:
  - A warm socket daemon (--socket or <project>/.godot/agent_daemon.json), OR
  - A persistent warm stdio child daemon (`bin/godot-agent.exe --daemon-stdio`).

Supports both newline-delimited JSON-RPC 2.0 (NDJSON) and Content-Length framed
JSON-RPC 2.0 on MCP stdin/stdout automatically.
"""

from __future__ import annotations

import argparse
import atexit
import json
import os
import socket
import subprocess
import sys
import uuid
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple


def find_default_binary() -> str:
    env_bin = os.environ.get("GODOT_AGENT_BIN")
    if env_bin and os.path.isfile(env_bin):
        return env_bin
    repo_root = Path(__file__).resolve().parent.parent
    for name in ("godot-agent.exe", "godot-agent", "godot.windows.authoring.x86_64.llvm.exe"):
        candidate = repo_root / "bin" / name
        if candidate.is_file():
            return str(candidate)
    return "godot-agent.exe" if os.name == "nt" else "godot-agent"


def parse_socket_endpoint(endpoint: str) -> Tuple[str, Any]:
    ep = endpoint.strip()
    if ep.startswith("tcp://"):
        ep = ep[6:]
    if ep.startswith("unix://"):
        return ("unix", ep[7:])
    if ":" in ep:
        host, _, port_s = ep.rpartition(":")
        if port_s.isdigit() and host in ("127.0.0.1", "localhost", "0.0.0.0", ""):
            return ("tcp", (host or "127.0.0.1", int(port_s)))
    return ("unix", ep)


class DaemonBridge:
    def __init__(self, binary: str, project: Optional[str], driver: str, endpoint: Optional[str]) -> None:
        self.binary = binary
        self.project = os.path.abspath(project) if project else None
        self.driver = driver
        self.endpoint = endpoint
        self.proc: Optional[subprocess.Popen[bytes]] = None
        atexit.register(self.close)

    def _discover_socket(self) -> Optional[str]:
        if self.endpoint:
            return self.endpoint
        if self.project:
            disc = Path(self.project) / ".godot" / "agent_daemon.json"
            if disc.is_file():
                try:
                    data = json.loads(disc.read_text(encoding="utf-8"))
                    if data.get("endpoint"):
                        return str(data["endpoint"])
                except Exception:
                    pass
        return None

    def _send_socket(self, endpoint: str, req: Dict[str, Any], timeout: float = 180.0) -> Dict[str, Any]:
        kind, target = parse_socket_endpoint(endpoint)
        if kind == "tcp":
            sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        else:
            sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        sock.settimeout(timeout)
        try:
            sock.connect(target)
            sock.sendall((json.dumps(req, separators=(",", ":")) + "\n").encode("utf-8"))
            buf = bytearray()
            while True:
                chunk = sock.recv(65536)
                if not chunk:
                    break
                buf.extend(chunk)
                nl = buf.find(b"\n")
                if nl >= 0:
                    return json.loads(buf[:nl].decode("utf-8", errors="replace").strip())
            if buf:
                return json.loads(buf.decode("utf-8", errors="replace").strip())
            raise RuntimeError("Socket daemon closed without response")
        finally:
            sock.close()

    def _ensure_stdio_proc(self) -> subprocess.Popen[bytes]:
        if self.proc is not None and self.proc.poll() is None:
            return self.proc
        cmd = [self.binary, "--headless", "--rendering-driver", self.driver]
        if self.project:
            flag = "--path" if os.path.isdir(self.project) else "--project"
            cmd.extend([flag, self.project])
        cmd.append("--daemon-stdio")
        self.proc = subprocess.Popen(
            cmd,
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=sys.stderr,
        )
        return self.proc

    def request(self, ops: List[Dict[str, Any]], atomic: bool = True) -> Dict[str, Any]:
        req = {
            "id": str(uuid.uuid4()),
            "atomic": atomic,
            "ops": ops,
        }
        ep = self._discover_socket()
        if ep:
            try:
                return self._send_socket(ep, req)
            except Exception:
                if self.endpoint:
                    raise

        proc = self._ensure_stdio_proc()
        assert proc.stdin is not None and proc.stdout is not None
        raw = (json.dumps(req, separators=(",", ":")) + "\n").encode("utf-8")
        proc.stdin.write(raw)
        proc.stdin.flush()
        line = proc.stdout.readline()
        if not line:
            raise RuntimeError(f"Stdio daemon exited unexpectedly (rc={proc.poll()})")
        return json.loads(line.decode("utf-8", errors="replace").strip())

    def close(self) -> None:
        if self.proc is not None:
            try:
                if self.proc.stdin:
                    self.proc.stdin.close()
                self.proc.wait(timeout=3.0)
            except Exception:
                try:
                    self.proc.terminate()
                except Exception:
                    pass
            self.proc = None


def cmd_to_tool_name(cmd: str) -> str:
    return "godot_" + cmd.replace(".", "_")


class MCPServer:
    def __init__(self, bridge: DaemonBridge) -> None:
        self.bridge = bridge
        self.tool_to_cmd: Dict[str, str] = {}
        self.cached_tools: Optional[List[Dict[str, Any]]] = None

    def _refresh_tools(self) -> List[Dict[str, Any]]:
        resp = self.bridge.request([{"cmd": "system.schema", "args": {}}], atomic=True)
        tools: List[Dict[str, Any]] = []
        self.tool_to_cmd.clear()

        if resp.get("ok") and resp.get("results"):
            schema = resp["results"][0]
            for spec in schema.get("commands", []):
                cmd = spec.get("cmd", "")
                if not cmd:
                    continue
                tname = cmd_to_tool_name(cmd)
                self.tool_to_cmd[tname] = cmd
                self.tool_to_cmd[cmd] = cmd
                input_schema = spec.get("args_schema") or {"type": "object", "properties": {}}
                if "type" not in input_schema:
                    input_schema = {"type": "object", "properties": {}}
                tools.append(
                    {
                        "name": tname,
                        "description": f"[{cmd}] {spec.get('summary', '')}".strip(),
                        "inputSchema": input_schema,
                    }
                )

        # Also expose atomic batch execution tool.
        tools.append(
            {
                "name": "godot_batch",
                "description": "Execute multiple godot-agent operations in a single atomic transaction.",
                "inputSchema": {
                    "type": "object",
                    "properties": {
                        "atomic": {"type": "boolean", "description": "Roll back entire batch on first error (default true)"},
                        "ops": {
                            "type": "array",
                            "items": {
                                "type": "object",
                                "properties": {
                                    "cmd": {"type": "string"},
                                    "args": {"type": "object"},
                                },
                                "required": ["cmd"],
                            },
                        },
                    },
                    "required": ["ops"],
                },
            }
        )
        self.cached_tools = tools
        return tools

    def handle_rpc(self, msg: Dict[str, Any]) -> Optional[Dict[str, Any]]:
        method = msg.get("method", "")
        msg_id = msg.get("id")
        params = msg.get("params") or {}

        # Notifications have no id and require no response.
        if msg_id is None and method.startswith("notifications/"):
            return None

        if method == "initialize":
            return {
                "jsonrpc": "2.0",
                "id": msg_id,
                "result": {
                    "protocolVersion": "2024-11-05",
                    "capabilities": {"tools": {"listChanged": False}},
                    "serverInfo": {"name": "godot-agent-mcp", "version": "1.0.0"},
                },
            }

        if method == "ping":
            return {"jsonrpc": "2.0", "id": msg_id, "result": {}}

        if method == "tools/list":
            tools = self._refresh_tools()
            return {"jsonrpc": "2.0", "id": msg_id, "result": {"tools": tools}}

        if method == "tools/call":
            name = params.get("name", "")
            arguments = params.get("arguments") or {}
            if self.cached_tools is None:
                self._refresh_tools()

            try:
                if name == "godot_batch":
                    ops = arguments.get("ops", [])
                    atomic = bool(arguments.get("atomic", True))
                    resp = self.bridge.request(ops, atomic=atomic)
                else:
                    cmd = self.tool_to_cmd.get(name)
                    if not cmd:
                        # Allow calling raw <domain>.<action> or auto-translating godot_<domain>_<action>
                        if "." in name:
                            cmd = name
                        elif name.startswith("godot_"):
                            rest = name[6:]
                            if "_" in rest:
                                dom, act = rest.split("_", 1)
                                cmd = f"{dom}.{act}"
                    if not cmd:
                        return {
                            "jsonrpc": "2.0",
                            "id": msg_id,
                            "error": {"code": -32602, "message": f"Unknown tool: {name}"},
                        }
                    resp = self.bridge.request([{"cmd": cmd, "args": arguments}], atomic=True)

                is_err = not bool(resp.get("ok", False))
                return {
                    "jsonrpc": "2.0",
                    "id": msg_id,
                    "result": {
                        "content": [{"type": "text", "text": json.dumps(resp)}],
                        "structuredContent": resp,
                        "isError": is_err,
                    },
                }
            except Exception as exc:
                return {
                    "jsonrpc": "2.0",
                    "id": msg_id,
                    "result": {
                        "content": [{"type": "text", "text": json.dumps({"ok": False, "error": str(exc)})}],
                        "isError": True,
                    },
                }

        return {
            "jsonrpc": "2.0",
            "id": msg_id,
            "error": {"code": -32601, "message": f"Method not found: {method}"},
        }


def read_mcp_message(stream) -> Tuple[Optional[Dict[str, Any]], bool]:
    """Reads one NDJSON or Content-Length framed JSON-RPC message. Returns (msg_dict_or_None, used_content_length)."""
    while True:
        raw_line = stream.readline()
        if not raw_line:
            return (None, False)
        line = raw_line.decode("utf-8", errors="replace").strip()
        if not line:
            continue
        if line.lower().startswith("content-length:"):
            length = int(line.split(":", 1)[1].strip())
            while True:
                hdr = stream.readline()
                if not hdr or hdr in (b"\r\n", b"\n"):
                    break
            body = stream.read(length)
            if not body:
                return (None, True)
            return (json.loads(body.decode("utf-8", errors="replace")), True)
        return (json.loads(line), False)


def write_mcp_message(stream, msg: Dict[str, Any], content_length: bool) -> None:
    encoded = json.dumps(msg, separators=(",", ":")).encode("utf-8")
    if content_length:
        header = f"Content-Length: {len(encoded)}\r\n\r\n".encode("ascii")
        stream.write(header + encoded)
    else:
        stream.write(encoded + b"\n")
    stream.flush()


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description="Zero-dependency MCP stdio server for godot-agent")
    parser.add_argument("--binary", default=None, help="Path to godot-agent executable")
    parser.add_argument("--project", "-p", default=None, help="Target Godot project directory")
    parser.add_argument("--socket", "-s", default=None, help="Warm daemon socket endpoint")
    parser.add_argument("--driver", default="vulkan", choices=["vulkan", "d3d12", "dummy"], help="Headless rendering driver")
    ns = parser.parse_args(argv)

    bridge = DaemonBridge(
        binary=ns.binary or find_default_binary(),
        project=ns.project,
        driver=ns.driver,
        endpoint=ns.socket,
    )
    server = MCPServer(bridge)

    stdin_bin = sys.stdin.buffer
    stdout_bin = sys.stdout.buffer

    try:
        while True:
            msg, framed = read_mcp_message(stdin_bin)
            if msg is None:
                break
            reply = server.handle_rpc(msg)
            if reply is not None:
                write_mcp_message(stdout_bin, reply, framed)
    finally:
        bridge.close()

    return 0


if __name__ == "__main__":
    raise SystemExit(main())

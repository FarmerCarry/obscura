#!/usr/bin/env python3
"""
godot-agent-cli.py — Zero-dependency thin CLI wrapper for the godot-agent daemon.

Routes commands through a single-source DaemonRequest/DaemonResponse contract:
  1. Explicit --socket <host:port | unix_path>, OR
  2. Auto-discovered warm daemon in <project>/.godot/agent_daemon.json, OR
  3. One-shot execution via `godot-agent.exe --headless --exec <json>`.

Examples:
  python tools/godot-agent-cli.py system.ping
  python tools/godot-agent-cli.py --project ./my_game scene.create '{"path":"res://main.tscn","root_class":"Node3D"}'
  python tools/godot-agent-cli.py --project ./my_game scene.inspect path=res://main.tscn
  python tools/godot-agent-cli.py --project ./my_game --batch ops.json
  python tools/godot-agent-cli.py --project ./my_game --start-daemon --socket 127.0.0.1:0
  python tools/godot-agent-cli.py --project ./my_game --stop-daemon
"""

from __future__ import annotations

import argparse
import json
import os
import socket
import subprocess
import sys
import time
import uuid
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple


def find_default_binary() -> str:
    env_bin = os.environ.get("GODOT_AGENT_BIN")
    if env_bin and os.path.isfile(env_bin):
        return env_bin
    repo_root = Path(__file__).resolve().parent.parent
    candidates = [
        repo_root / "bin" / "godot-agent.exe",
        repo_root / "bin" / "godot-agent",
        repo_root / "bin" / "godot.windows.authoring.x86_64.llvm.exe",
    ]
    for c in candidates:
        if c.is_file():
            return str(c)
    return "godot-agent.exe" if os.name == "nt" else "godot-agent"


def load_discovery(project_dir: Optional[str]) -> Optional[Dict[str, Any]]:
    if not project_dir:
        return None
    disc = Path(project_dir) / ".godot" / "agent_daemon.json"
    if not disc.is_file():
        return None
    try:
        return json.loads(disc.read_text(encoding="utf-8"))
    except Exception:
        return None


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


def send_over_socket(endpoint: str, payload: Dict[str, Any], timeout: float = 120.0) -> Dict[str, Any]:
    kind, target = parse_socket_endpoint(endpoint)
    if kind == "tcp":
        sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    else:
        if not hasattr(socket, "AF_UNIX"):
            raise RuntimeError("AF_UNIX sockets are not supported by this Python build.")
        sock = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)

    sock.settimeout(timeout)
    try:
        sock.connect(target)
        raw = (json.dumps(payload, separators=(",", ":")) + "\n").encode("utf-8")
        sock.sendall(raw)
        buf = bytearray()
        while True:
            chunk = sock.recv(65536)
            if not chunk:
                break
            buf.extend(chunk)
            nl = buf.find(b"\n")
            if nl >= 0:
                line = buf[:nl].decode("utf-8", errors="replace").strip()
                return json.loads(line)
        if buf:
            return json.loads(buf.decode("utf-8", errors="replace").strip())
        raise RuntimeError("Daemon socket closed before sending response.")
    finally:
        sock.close()


def send_one_shot(
    binary: str,
    project_dir: Optional[str],
    driver: str,
    payload: Dict[str, Any],
    timeout: float = 180.0,
) -> Dict[str, Any]:
    cmd: List[str] = [binary, "--headless", "--rendering-driver", driver]
    if project_dir:
        if os.path.isdir(project_dir):
            cmd.extend(["--path", os.path.abspath(project_dir)])
        else:
            cmd.extend(["--project", os.path.abspath(project_dir)])
    cmd.extend(["--exec", json.dumps(payload, separators=(",", ":"))])

    proc = subprocess.run(
        cmd,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=timeout,
    )
    out = proc.stdout.strip()
    if not out:
        return {
            "id": payload.get("id", ""),
            "ok": False,
            "results": [],
            "diagnostics": [
                {
                    "op_index": -1,
                    "code": "DAEMON_CRASHED",
                    "target": binary,
                    "message": f"Daemon exited with rc={proc.returncode} and empty stdout. stderr: {proc.stderr[-1000:]}",
                }
            ],
        }
    last_line = out.splitlines()[-1].strip()
    return json.loads(last_line)


def coerce_cli_value(raw: str) -> Any:
    try:
        return json.loads(raw)
    except Exception:
        return raw


def parse_command_args(tokens: List[str]) -> Dict[str, Any]:
    if not tokens:
        return {}
    if len(tokens) == 1 and tokens[0].lstrip().startswith("{"):
        parsed = json.loads(tokens[0])
        if not isinstance(parsed, dict):
            raise ValueError("JSON args must be an object.")
        return parsed
    args: Dict[str, Any] = {}
    for tok in tokens:
        if "=" not in tok:
            raise ValueError(f"Expected JSON object or key=value pair, got: {tok!r}")
        k, v = tok.split("=", 1)
        args[k] = coerce_cli_value(v)
    return args


def start_daemon(binary: str, project_dir: Optional[str], driver: str, endpoint: str, timeout: float = 15.0) -> Dict[str, Any]:
    proj = os.path.abspath(project_dir) if project_dir else os.getcwd()
    disc_path = Path(proj) / ".godot" / "agent_daemon.json"
    if disc_path.is_file():
        try:
            disc_path.unlink()
        except OSError:
            pass

    cmd = [
        binary,
        "--headless",
        "--rendering-driver",
        driver,
        "--path" if os.path.isdir(proj) else "--project",
        proj,
        "--daemon-socket",
        endpoint,
    ]
    creationflags = 0
    if os.name == "nt":
        creationflags = getattr(subprocess, "DETACHED_PROCESS", 0) | getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0)

    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.DEVNULL,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        creationflags=creationflags,
    )

    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if disc_path.is_file():
            try:
                info = json.loads(disc_path.read_text(encoding="utf-8"))
                ep = info.get("endpoint")
                if ep:
                    ping = send_over_socket(ep, {"id": "ready", "ops": [{"cmd": "system.ping", "args": {}}]}, timeout=2.0)
                    if ping.get("ok"):
                        return {"ok": True, "daemon": info, "pid": proc.pid}
            except Exception:
                pass
        if proc.poll() is not None:
            raise RuntimeError(f"Daemon process exited prematurely with code {proc.returncode}")
        time.sleep(0.05)

    raise TimeoutError(f"Timed out waiting for daemon discovery file at {disc_path}")


def main(argv: Optional[List[str]] = None) -> int:
    parser = argparse.ArgumentParser(description="Thin CLI wrapper for godot-agent daemon")
    parser.add_argument("--binary", default=None, help="Path to godot-agent executable")
    parser.add_argument("--project", "-p", default=None, help="Target Godot project directory")
    parser.add_argument("--socket", "-s", default=None, help="Warm daemon socket endpoint (127.0.0.1:PORT or unix path)")
    parser.add_argument("--driver", default="vulkan", choices=["vulkan", "d3d12", "dummy"], help="Headless rendering driver")
    parser.add_argument("--no-atomic", action="store_true", help="Disable atomic rollback for batch requests")
    parser.add_argument("--batch", default=None, help="Path to JSON file containing DaemonRequest or ops array")
    parser.add_argument("--json", dest="raw_json", default=None, help="Raw DaemonRequest JSON string")
    parser.add_argument("--start-daemon", action="store_true", help="Start a persistent background socket daemon")
    parser.add_argument("--stop-daemon", action="store_true", help="Stop a running warm socket daemon")
    parser.add_argument("--timeout", type=float, default=180.0, help="Request timeout in seconds")
    parser.add_argument("command", nargs="?", help="Daemon command name (e.g. system.ping, scene.create)")
    parser.add_argument("args", nargs=argparse.REMAINDER, help="JSON args object or key=value pairs")

    ns = parser.parse_args(argv)
    binary = ns.binary or find_default_binary()

    if ns.start_daemon:
        ep = ns.socket or "127.0.0.1:0"
        info = start_daemon(binary, ns.project, ns.driver, ep)
        print(json.dumps(info, indent=2))
        return 0

    if ns.stop_daemon:
        ep = ns.socket
        if not ep:
            disc = load_discovery(ns.project or os.getcwd())
            ep = disc.get("endpoint") if disc else None
        if not ep:
            print(json.dumps({"ok": False, "error": "No warm daemon endpoint found."}))
            return 1
        resp = send_over_socket(ep, {"id": str(uuid.uuid4()), "ops": [{"cmd": "system.shutdown", "args": {}}]}, timeout=10.0)
        print(json.dumps(resp))
        return 0 if resp.get("ok") else 1

    # Build DaemonRequest payload.
    payload: Dict[str, Any]
    if ns.raw_json:
        payload = json.loads(ns.raw_json)
    elif ns.batch:
        loaded = json.loads(Path(ns.batch).read_text(encoding="utf-8"))
        if isinstance(loaded, list):
            payload = {"id": str(uuid.uuid4()), "atomic": not ns.no_atomic, "ops": loaded}
        else:
            payload = loaded
    elif ns.command:
        cmd_args = parse_command_args(ns.args)
        payload = {
            "id": str(uuid.uuid4()),
            "atomic": not ns.no_atomic,
            "ops": [{"cmd": ns.command, "args": cmd_args}],
        }
    else:
        parser.print_help(sys.stderr)
        return 2

    # Prefer explicit socket, then auto-discovered warm daemon, then one-shot --exec.
    endpoint = ns.socket
    if not endpoint:
        disc = load_discovery(ns.project or os.getcwd())
        if disc and disc.get("endpoint"):
            endpoint = disc["endpoint"]

    resp: Optional[Dict[str, Any]] = None
    if endpoint:
        try:
            resp = send_over_socket(endpoint, payload, timeout=ns.timeout)
        except Exception:
            if ns.socket:
                raise
            # Stale discovery file; fall back to one-shot execution.
            resp = None

    if resp is None:
        resp = send_one_shot(binary, ns.project, ns.driver, payload, timeout=ns.timeout)

    print(json.dumps(resp))
    return 0 if resp.get("ok") else 1


if __name__ == "__main__":
    raise SystemExit(main())

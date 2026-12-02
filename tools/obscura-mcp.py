#!/usr/bin/env python3
"""
obscura-mcp.py — Obscura Engine MCP stdio server wrapper (forwards to tools/godot-agent-mcp.py).

Prefers OBSCURA_BIN / bin/obscura.exe (or bin/obscura) with automatic fallback to
GODOT_AGENT_BIN / bin/godot-agent.exe for 100% backward compatibility.
"""

from __future__ import annotations

import importlib.util
import os
from pathlib import Path
from typing import List, Optional


def find_obscura_binary() -> str:
    for env_var in ("OBSCURA_BIN", "GODOT_AGENT_BIN"):
        env_bin = os.environ.get(env_var)
        if env_bin and os.path.isfile(env_bin):
            return env_bin

    repo_root = Path(__file__).resolve().parent.parent
    candidates = [
        repo_root / "bin" / "obscura.exe",
        repo_root / "bin" / "obscura",
        repo_root / "bin" / "godot-agent.exe",
        repo_root / "bin" / "godot-agent",
        repo_root / "bin" / "godot.windows.authoring.x86_64.llvm.exe",
    ]
    for candidate in candidates:
        if candidate.is_file():
            return str(candidate)
    return "obscura.exe" if os.name == "nt" else "obscura"


def _load_mcp_module():
    target = Path(__file__).resolve().with_name("godot-agent-mcp.py")
    spec = importlib.util.spec_from_file_location("_obscura_godot_agent_mcp", target)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"Failed to load MCP server implementation from {target}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main(argv: Optional[List[str]] = None) -> int:
    mcp_mod = _load_mcp_module()
    mcp_mod.find_default_binary = find_obscura_binary
    return int(mcp_mod.main(argv))


if __name__ == "__main__":
    raise SystemExit(main())

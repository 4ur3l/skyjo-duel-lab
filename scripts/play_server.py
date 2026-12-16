#!/usr/bin/env python3
"""HTTP server for the interactive Skyjo arena with V4 Human and V3 coaches.

Serves static assets from play/ and proxies JSON RPC commands to build/play_engine
(compiled directly from src/engine.hpp + src/policies/*). Zero third-party deps.
"""

from __future__ import annotations

import argparse
import http.server
import json
import os
import secrets
import subprocess
import threading
import time
from contextlib import contextmanager
from dataclasses import dataclass
from http.cookies import CookieError, SimpleCookie
from pathlib import Path
from typing import Any

from play_analytics import MatchEvents, public_config

ROOT = Path(__file__).resolve().parent.parent
PLAY_DIR = ROOT / "play"
ENGINE_BIN = ROOT / "build" / "play_engine"


class EngineProcess:
    """Thread-safe wrapper around a persistent build/play_engine stdio process."""

    def __init__(self, binary: Path) -> None:
        self._lock = threading.Lock()
        self._events = None
        self._proc = subprocess.Popen(
            [str(binary)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            text=True,
            bufsize=1,
            cwd=str(ROOT),
        )

    def send(self, payload: dict[str, Any], analytics: bool = False) -> dict[str, Any]:
        with self._lock:
            assert self._proc.stdin and self._proc.stdout
            self._proc.stdin.write(json.dumps(payload, separators=(",", ":")) + "\n")
            self._proc.stdin.flush()
            line = self._proc.stdout.readline()
            if not line:
                raise RuntimeError("Game engine stopped")
            result = json.loads(line)
            if not analytics:
                if payload.get("cmd") != "state":
                    self._events = None
            elif result.get("ok"):
                if self._events is None:
                    self._events = MatchEvents()
                result["events"] = self._events.events(payload, result)
            return result

    def close(self) -> None:
        with self._lock:
            self._proc.terminate()
            try:
                self._proc.wait(timeout=2)
            except subprocess.TimeoutExpired:
                self._proc.kill()
                self._proc.wait()
            self._proc.stdin.close()
            self._proc.stdout.close()


@dataclass
class GameSession:
    engine: EngineProcess
    last_used: float
    active: int = 0


class SessionError(Exception):
    def __init__(self, status: int, message: str) -> None:
        super().__init__(message)
        self.status = status


class GameSessions:
    def __init__(self, limit: int = 64, idle_seconds: int = 1800) -> None:
        self.limit = limit
        self.idle_seconds = idle_seconds
        self.games: dict[str, GameSession] = {}
        self.lock = threading.Lock()

    @contextmanager
    def acquire(self, key: str, create: bool):
        with self.lock:
            game = self.games.get(key)
            if game is None:
                if not create:
                    raise SessionError(409, "Match expired. Start a new game to play again.")
                if len(self.games) >= self.limit:
                    raise SessionError(503, "All game slots are busy. Try again shortly.")
                key = secrets.token_urlsafe(32)
                game = GameSession(EngineProcess(ENGINE_BIN), time.monotonic())
                self.games[key] = game
            game.active += 1
        try:
            yield key, game.engine
        except (OSError, RuntimeError, ValueError) as exc:
            with self.lock:
                if self.games.pop(key, None) is not None:
                    game.engine.close()
            raise SessionError(503, "Game engine stopped. Start a new match to play again.") from exc
        finally:
            with self.lock:
                game.active -= 1
                game.last_used = time.monotonic()

    def expire(self) -> None:
        cutoff = time.monotonic() - self.idle_seconds
        with self.lock:
            idle = [key for key, game in self.games.items()
                    if game.active == 0 and game.last_used <= cutoff]
            for key in idle:
                self.games.pop(key).engine.close()

    def close(self) -> None:
        with self.lock:
            for game in self.games.values():
                game.engine.close()
            self.games.clear()


def ensure_binary() -> None:
    if not ENGINE_BIN.exists():
        print("Building build/play_engine via make...", flush=True)
        subprocess.check_call(["make", "-s", "build/play_engine"], cwd=str(ROOT))


def make_handler(sessions: GameSessions, policies: dict[str, Any]) -> type[http.server.SimpleHTTPRequestHandler]:
    config = public_config()

    class SkyjoHandler(http.server.SimpleHTTPRequestHandler):
        timeout = 15

        def __init__(self, *args: Any, **kwargs: Any) -> None:
            super().__init__(*args, directory=str(PLAY_DIR), **kwargs)

        def log_message(self, fmt: str, *args: Any) -> None:
            # Keep terminal output clean; log only errors
            if args and len(args) >= 2 and str(args[1]).startswith(("4", "5")):
                super().log_message(fmt, *args)

        def _send_json(self, data: Any, status: int = 200, session_key: str = "") -> None:
            body = json.dumps(data).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            if session_key:
                secure = "; Secure" if self.headers.get("X-Forwarded-Proto") == "https" else ""
                self.send_header("Set-Cookie", f"skyjo_session={session_key}; Path=/; HttpOnly; SameSite=Lax{secure}")
            self.end_headers()
            self.wfile.write(body)

        def _command(self, payload: dict[str, Any]) -> None:
            if payload["cmd"] == "policies":
                self._send_json(policies)
                return
            cookies = SimpleCookie()
            try:
                cookies.load(self.headers.get("Cookie", ""))
            except CookieError:
                cookies.clear()
            cookie = cookies.get("skyjo_session")
            key = cookie.value if cookie else ""
            try:
                with sessions.acquire(key, payload["cmd"] in ("state", "new_game")) as (session_key, engine):
                    analytics_enabled = bool(config) and self.headers.get("X-Skyjo-Analytics") == "yes"
                    result = engine.send(payload, analytics_enabled)
                self._send_json(result, 200 if result.get("ok") else 400,
                                session_key if session_key != key else "")
            except SessionError as exc:
                self._send_json({"ok": False, "error": str(exc)}, exc.status)

        def do_GET(self) -> None:
            if self.path == "/api/analytics":
                self._send_json(config)
                return
            if self.path == "/api/health":
                self._send_json({"ok": True})
                return
            if self.path in ("/api/state", "/api/policies"):
                self._command({"cmd": self.path.rsplit("/", 1)[1]})
                return
            super().do_GET()

        def do_POST(self) -> None:
            if self.path != "/api/cmd":
                self._send_json({"ok": False, "error": "not found"}, status=404)
                return
            try:
                length = int(self.headers.get("Content-Length", "0"))
                if length <= 0 or length > 65536:
                    self._send_json({"ok": False, "error": "invalid body size"}, status=400)
                    return
                raw = self.rfile.read(length).decode("utf-8")
                payload = json.loads(raw)
                if not isinstance(payload, dict) or "cmd" not in payload:
                    self._send_json({"ok": False, "error": "JSON object with 'cmd' required"}, status=400)
                    return
            except (ValueError, RecursionError) as exc:
                self._send_json({"ok": False, "error": str(exc)}, status=400)
                return
            self._command(payload)

    return SkyjoHandler


def main() -> int:
    parser = argparse.ArgumentParser(description="Run the 1v1 Skyjo playable UI server.")
    parser.add_argument("--host", default="127.0.0.1", help="Bind host (default: 127.0.0.1)")
    parser.add_argument("--port", type=int, default=int(os.environ.get("PORT", "8765")), help="Bind port (default: $PORT or 8765)")
    args = parser.parse_args()

    ensure_binary()
    probe = EngineProcess(ENGINE_BIN)
    try:
        policies = probe.send({"cmd": "policies"})
    finally:
        probe.close()
    sessions = GameSessions()

    class GameServer(http.server.ThreadingHTTPServer):
        def service_actions(self) -> None:
            sessions.expire()

    server = GameServer((args.host, args.port), make_handler(sessions, policies))
    url = f"http://{args.host}:{args.port}/"
    print(f"Skyjo 1v1 Arena + META Coach running at {url}", flush=True)
    print("Press Ctrl+C to stop.", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nShutting down Skyjo server...", flush=True)
    finally:
        server.server_close()
        sessions.close()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

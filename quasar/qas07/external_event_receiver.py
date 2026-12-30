"""Bounded Unix-domain IPC receiver for native QNIL JSONL v1 events.

Runs outside libvulkan_radeon. Linux/Android peer credentials are checked when
SO_PEERCRED is exposed; the default allow-list is the service's effective UID.
"""
from __future__ import annotations

import argparse
import json
import logging
import os
import socket
import struct
import threading
from collections import Counter, deque
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from typing import Any

from qas05.telemetry import metric
from .native_event_bridge import MAX_MESSAGE_BYTES, NativeEventBridge, ProtocolError

_LOG = logging.getLogger("quasar.qas07.ipc")


class ExternalEventReceiver:
    def __init__(self, socket_path: str, *, socket_kind: str = "seqpacket",
                 allowed_uids: set[int] | None = None, max_clients: int = 16,
                 backlog: int = 16, max_buffer_bytes: int = 4096) -> None:
        if socket_kind not in {"seqpacket", "stream"}:
            raise ValueError("socket_kind must be seqpacket or stream")
        if not socket_path or len(os.fsencode(socket_path)) >= 108:
            raise ValueError("Unix socket path is empty or too long")
        if max_clients < 1 or max_clients > 64 or max_buffer_bytes < MAX_MESSAGE_BYTES:
            raise ValueError("invalid receiver limits")
        self.socket_path = socket_path
        self.socket_kind = socket_kind
        self.allowed_uids = allowed_uids if allowed_uids is not None else {os.geteuid()}
        self.max_clients = max_clients
        self.backlog = backlog
        self.max_buffer_bytes = max_buffer_bytes
        self.bridge = NativeEventBridge()
        self.last_result: dict[str, Any] | None = None
        self.stats: Counter[str] = Counter()
        self._stats_lock = threading.Lock()
        self._bridge_lock = threading.Lock()
        self._stop = threading.Event()
        self._server: socket.socket | None = None
        self._pool = ThreadPoolExecutor(max_workers=max_clients, thread_name_prefix="quasar-ipc-client")
        self._active = 0
        self._seen_sessions: set[tuple[int, int]] = set()
        self._seen_session_order: deque[tuple[int, int]] = deque()
        self._session_history_limit = 1024
        self._session_lock = threading.Lock()
        self._active_lock = threading.Lock()
        self._connections: set[socket.socket] = set()
        self._connections_lock = threading.Lock()
        self._socket_created = False

    def _inc(self, key: str, value: int = 1) -> None:
        with self._stats_lock:
            self.stats[key] += value

    def snapshot(self) -> dict[str, int]:
        with self._stats_lock:
            out = dict(self.stats)
        with self._active_lock:
            out["active_clients"] = self._active
        return out

    def start(self) -> None:
        path = Path(self.socket_path)
        if path.exists() or path.is_symlink():
            raise FileExistsError(f"refusing to replace existing IPC path: {self.socket_path}")
        kind = socket.SOCK_SEQPACKET if self.socket_kind == "seqpacket" else socket.SOCK_STREAM
        old_umask = os.umask(0o077)
        try:
            server = socket.socket(socket.AF_UNIX, kind)
            server.bind(self.socket_path)
            os.chmod(self.socket_path, 0o600)
            server.listen(self.backlog)
            server.settimeout(0.25)
            self._server = server
            self._socket_created = True
        except Exception:
            try:
                server.close()  # type: ignore[possibly-undefined]
            except Exception:
                pass
            raise
        finally:
            os.umask(old_umask)

    def _authorized(self, conn: socket.socket) -> bool:
        if not hasattr(socket, "SO_PEERCRED"):
            # The filesystem mode remains the available access boundary.
            return True
        try:
            raw = conn.getsockopt(socket.SOL_SOCKET, socket.SO_PEERCRED, struct.calcsize("3i"))
            _pid, uid, _gid = struct.unpack("3i", raw)
            return uid in self.allowed_uids
        except OSError:
            return False

    def _process_packet(self, packet: bytes, connection_state: dict[str, bool] | None = None) -> None:
        if len(packet) > MAX_MESSAGE_BYTES:
            self._inc("invalid_messages")
            self._inc("events_rejected")
            return
        try:
            with self._bridge_lock:
                result = self.bridge.ingest_jsonl(packet)
                self.last_result = result
        except (ProtocolError, UnicodeError, ValueError) as exc:
            self._inc("invalid_messages")
            self._inc("events_rejected")
            _LOG.warning("Rejected invalid QNIL IPC message: %s", exc)
            return
        accepted = int(result.get("accepted_events", 0))
        if accepted and connection_state is not None and not connection_state.get("session_seen", False):
            try:
                first_record = json.loads(packet.decode("utf-8").splitlines()[0])
                identity = (int(first_record["session_id"]), int(first_record["device_id"]))
                with self._session_lock:
                    if identity in self._seen_sessions:
                        self._inc("reconnects")
                    else:
                        self._seen_sessions.add(identity)
                        self._seen_session_order.append(identity)
                        if len(self._seen_session_order) > self._session_history_limit:
                            expired = self._seen_session_order.popleft()
                            self._seen_sessions.discard(expired)
                connection_state["session_seen"] = True
            except (ValueError, KeyError, TypeError, IndexError, UnicodeError):
                pass
        self._inc("events_received", accepted)
        self._inc("events_rejected", max(0, len([x for x in packet.splitlines() if x.strip()]) - accepted))
        self._inc("messages_received")
        # Extend the existing QAS-05 envelope rather than creating a parallel telemetry system.
        telemetry = result.get("telemetry")
        if isinstance(telemetry, dict) and isinstance(telemetry.get("metrics"), list):
            snap = self.snapshot()
            for name, key in (("ipc_events_received", "events_received"),
                              ("ipc_events_rejected", "events_rejected"),
                              ("ipc_invalid_messages", "invalid_messages"),
                              ("ipc_disconnects", "disconnects"),
                              ("ipc_reconnects", "reconnects"),
                              ("ipc_bytes_received", "bytes_received"),
                              ("ipc_transport_failures", "transport_failures")):
                telemetry["metrics"].append(metric(name, snap.get(key, 0), "count", "QUASAR_IPC", "counter_derived"))
        self._inc("telemetry_forwarded", accepted)
        if accepted:
            self._inc("aco_updates")

    def disconnect_all_clients(self) -> None:
        """Force active clients closed; useful for controlled recovery and supervision."""
        with self._connections_lock:
            clients = list(self._connections)
        for conn in clients:
            try:
                conn.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
            try:
                conn.close()
            except OSError:
                pass

    def _serve_client(self, conn: socket.socket) -> None:
        with self._connections_lock:
            self._connections.add(conn)
        try:
            if not self._authorized(conn):
                self._inc("unauthorized_connections")
                return
            self._inc("authorized_connections")
            connection_state: dict[str, bool] = {}
            conn.settimeout(0.5)
            if self.socket_kind == "seqpacket":
                while not self._stop.is_set():
                    try:
                        packet, _anc, flags, _addr = conn.recvmsg(MAX_MESSAGE_BYTES + 1)
                    except socket.timeout:
                        continue
                    except OSError:
                        break
                    if not packet:
                        break
                    self._inc("bytes_received", len(packet))
                    if flags & getattr(socket, "MSG_TRUNC", 0):
                        self._inc("invalid_messages")
                        self._inc("events_rejected")
                        continue
                    self._process_packet(packet, connection_state)
            else:
                buffer = bytearray()
                while not self._stop.is_set():
                    try:
                        chunk = conn.recv(1024)
                    except socket.timeout:
                        continue
                    except OSError:
                        break
                    if not chunk:
                        break
                    self._inc("bytes_received", len(chunk))
                    buffer.extend(chunk)
                    if len(buffer) > self.max_buffer_bytes:
                        self._inc("invalid_messages")
                        self._inc("events_rejected")
                        buffer.clear()
                        break
                    while b"\n" in buffer:
                        line, _, rest = buffer.partition(b"\n")
                        buffer = bytearray(rest)
                        if line:
                            self._process_packet(bytes(line) + b"\n", connection_state)
                if buffer:
                    self._inc("invalid_messages")
                    self._inc("events_rejected")
        finally:
            try:
                conn.close()
            finally:
                with self._connections_lock:
                    self._connections.discard(conn)
                self._inc("disconnects")
                with self._active_lock:
                    self._active -= 1

    def serve_forever(self) -> None:
        if self._server is None:
            self.start()
        assert self._server is not None
        try:
            while not self._stop.is_set():
                try:
                    conn, _ = self._server.accept()
                except socket.timeout:
                    continue
                except OSError:
                    if self._stop.is_set():
                        break
                    self._inc("transport_failures")
                    continue
                with self._active_lock:
                    if self._active >= self.max_clients:
                        conn.close()
                        self._inc("rejected_connections")
                        continue
                    self._active += 1
                self._pool.submit(self._serve_client, conn)
        finally:
            self.shutdown()

    def shutdown(self) -> None:
        if self._stop.is_set():
            return
        self._stop.set()
        if self._server is not None:
            self._server.close()
            self._server = None
        self._pool.shutdown(wait=True, cancel_futures=True)
        if self._socket_created:
            try:
                os.unlink(self.socket_path)
            except FileNotFoundError:
                pass
            self._socket_created = False


def main() -> int:
    parser = argparse.ArgumentParser(description="QUASAR QAS-07 native event IPC receiver")
    parser.add_argument("--socket", required=True, help="Unix-domain socket path")
    parser.add_argument("--socket-kind", choices=("seqpacket", "stream"), default="seqpacket")
    parser.add_argument("--max-clients", type=int, default=16)
    args = parser.parse_args()
    receiver = ExternalEventReceiver(args.socket, socket_kind=args.socket_kind, max_clients=args.max_clients)
    try:
        receiver.serve_forever()
    except KeyboardInterrupt:
        receiver.shutdown()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

from __future__ import annotations

import os
import shutil
import socket
import subprocess
import threading
import time
from pathlib import Path

import pytest

from qas07.external_event_receiver import ExternalEventReceiver

ROOT = Path(__file__).resolve().parents[2]


def _record(seq: int, event_type: str = "cache_lookup") -> bytes:
    import json
    obj = {"protocol_version": 1, "session_id": 99, "device_id": 5,
           "sequence": seq, "event_id": seq, "timestamp_ns": 1000 + seq,
           "event_type": event_type, "resource_id": 12, "allocation_id": 34,
           "task_id": 0, "status": 1, "source": 2, "value0": 3,
           "value1": 4, "dropped_events": 0, "sequence_gaps": 0}
    return (json.dumps(obj, separators=(",", ":")) + "\n").encode()


def test_receiver_seqpacket_validates_and_counts(tmp_path):
    path = str(tmp_path / "receiver.sock")
    receiver = ExternalEventReceiver(path)
    receiver.start()
    thread = threading.Thread(target=receiver.serve_forever, daemon=True)
    thread.start()
    try:
        client = socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET)
        client.connect(path)
        client.sendall(_record(1))
        client.sendall(_record(2, "compile_end"))
        client.sendall(b'{"protocol_version":99}\n')
        time.sleep(0.1)
        client.close()
        time.sleep(0.1)
        stats = receiver.snapshot()
        assert stats["events_received"] == 2
        assert stats["invalid_messages"] == 1
        assert stats["bytes_received"] > 0
        assert receiver.bridge.events[-1]["event_type"] == "compile_end"
        assert receiver.last_result["qas05_aco"]["schema"] == "quasar.qas05.controller"
        assert receiver.last_result["telemetry"]["schema"] == "quasar.qas05.telemetry"
    finally:
        receiver.shutdown()
        thread.join(timeout=2)


def test_receiver_rejects_oversize_and_duplicate(tmp_path):
    path = str(tmp_path / "receiver.sock")
    receiver = ExternalEventReceiver(path)
    receiver.start()
    thread = threading.Thread(target=receiver.serve_forever, daemon=True)
    thread.start()
    try:
        client = socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET)
        client.connect(path)
        packet = _record(1)
        client.sendall(packet)
        client.sendall(packet)
        client.sendall(b"x" * 769)
        time.sleep(0.1)
        client.close()
        time.sleep(0.1)
        stats = receiver.snapshot()
        assert stats["events_received"] == 1
        assert stats["events_rejected"] >= 2
    finally:
        receiver.shutdown()
        thread.join(timeout=2)


def test_real_native_ipc_producer_to_python_receiver(tmp_path):
    if not hasattr(socket, "SOCK_SEQPACKET"):
        pytest.skip("SOCK_SEQPACKET unavailable")
    path = str(tmp_path / "native.sock")
    receiver = ExternalEventReceiver(path)
    receiver.start()
    thread = threading.Thread(target=receiver.serve_forever, daemon=True)
    thread.start()
    exe = tmp_path / "ipc_fixture"
    sources = [ROOT / "native/quasar_native.c",
               ROOT / "native/bridge/quasar_native_exporter.c",
               ROOT / "native/bridge/quasar_native_ipc.c",
               ROOT / "native/bridge/tests/ipc_fixture.c"]
    compiler = shutil.which("gcc") or shutil.which("clang")
    if compiler is None:
        pytest.skip("no C compiler available for native IPC integration test")
    cmd = [compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
           "-pthread", "-I", str(ROOT / "native"), "-I", str(ROOT / "native/bridge"),
           *map(str, sources), "-o", str(exe)]
    try:
        subprocess.run(cmd, check=True, capture_output=True, text=True, timeout=60)
        result = subprocess.run([str(exe), path], check=False, capture_output=True,
                                text=True, timeout=10)
        assert result.returncode == 0, result.stderr + result.stdout
        deadline = time.monotonic() + 2
        while receiver.snapshot().get("events_received", 0) < 3 and time.monotonic() < deadline:
            time.sleep(0.02)
        stats = receiver.snapshot()
        assert stats["events_received"] == 3
        assert stats["telemetry_forwarded"] == 3
        assert stats["aco_updates"] == 3
        assert receiver.bridge.events[-1]["event_type"] == "compile_end"
    finally:
        receiver.shutdown()
        thread.join(timeout=2)


def test_receiver_stream_partial_and_invalid(tmp_path):
    path = str(tmp_path / "stream.sock")
    receiver = ExternalEventReceiver(path, socket_kind="stream")
    receiver.start()
    thread = threading.Thread(target=receiver.serve_forever, daemon=True)
    thread.start()
    try:
        client = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        client.connect(path)
        packet = _record(1)
        client.sendall(packet[:15])
        client.sendall(packet[15:])
        client.sendall(b'{"broken"')
        client.close()
        time.sleep(0.1)
        stats = receiver.snapshot()
        assert stats["events_received"] == 1
        assert stats["invalid_messages"] == 1
    finally:
        receiver.shutdown()
        thread.join(timeout=2)


def _compile_native_fixture(tmp_path: Path, name: str) -> Path:
    exe = tmp_path / name
    source = ROOT / f"native/bridge/tests/{name}.c"
    sources = [ROOT / "native/quasar_native.c",
               ROOT / "native/bridge/quasar_native_exporter.c",
               ROOT / "native/bridge/quasar_native_ipc.c", source]
    compiler = shutil.which("gcc") or shutil.which("clang")
    if compiler is None:
        pytest.skip("no C compiler available for native IPC integration test")
    cmd = [compiler, "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
           "-pthread", "-I", str(ROOT / "native"), "-I", str(ROOT / "native/bridge"),
           *map(str, sources), "-o", str(exe)]
    subprocess.run(cmd, check=True, capture_output=True, text=True, timeout=60)
    return exe


def test_real_native_ipc_stream_transport(tmp_path):
    path = str(tmp_path / "native-stream.sock")
    receiver = ExternalEventReceiver(path, socket_kind="stream")
    receiver.start()
    thread = threading.Thread(target=receiver.serve_forever, daemon=True)
    thread.start()
    try:
        exe = _compile_native_fixture(tmp_path, "ipc_fixture")
        result = subprocess.run([str(exe), path, "stream"], capture_output=True,
                                text=True, timeout=10)
        assert result.returncode == 0, result.stderr + result.stdout
        deadline = time.monotonic() + 2
        while receiver.snapshot().get("events_received", 0) < 3 and time.monotonic() < deadline:
            time.sleep(0.02)
        assert receiver.snapshot()["events_received"] == 3
    finally:
        receiver.shutdown()
        thread.join(timeout=2)


def test_native_ipc_multi_producer_overflow_and_slow_consumer(tmp_path):
    class SlowReceiver(ExternalEventReceiver):
        def _process_packet(self, packet, connection_state=None):
            time.sleep(0.001)
            super()._process_packet(packet, connection_state)

    path = str(tmp_path / "stress.sock")
    receiver = SlowReceiver(path)
    receiver.start()
    thread = threading.Thread(target=receiver.serve_forever, daemon=True)
    thread.start()
    try:
        exe = _compile_native_fixture(tmp_path, "ipc_stress_fixture")
        result = subprocess.run([str(exe), path], capture_output=True, text=True, timeout=20)
        assert result.returncode == 0, result.stderr + result.stdout
        assert "dropped=0" not in result.stdout
        assert receiver.snapshot().get("events_received", 0) > 0
    finally:
        receiver.shutdown()
        thread.join(timeout=2)


def test_native_ipc_reconnect_after_consumer_disconnect(tmp_path):
    path = str(tmp_path / "reconnect.sock")
    receiver = ExternalEventReceiver(path)
    receiver.start()
    receiver_thread = threading.Thread(target=receiver.serve_forever, daemon=True)
    receiver_thread.start()
    exe = _compile_native_fixture(tmp_path, "ipc_reconnect_fixture")
    process = subprocess.Popen([str(exe), path], stdout=subprocess.PIPE,
                               stderr=subprocess.PIPE, text=True)
    try:
        deadline = time.monotonic() + 3
        while receiver.snapshot().get("events_received", 0) < 1 and time.monotonic() < deadline:
            time.sleep(0.01)
        assert receiver.snapshot().get("events_received", 0) >= 1
        receiver.disconnect_all_clients()
        stdout, stderr = process.communicate(timeout=10)
        assert process.returncode == 0, stderr + stdout
        assert "connections=2" in stdout or "connections=3" in stdout
        assert "reconnects=1" in stdout or "reconnects=2" in stdout
        stats = receiver.snapshot()
        assert stats.get("events_received", 0) >= 3
        assert stats.get("reconnects", 0) >= 1
        assert receiver.bridge.events[-1]["event_type"] == "cache_lookup"
    finally:
        if process.poll() is None:
            process.kill()
            process.wait(timeout=2)
        receiver.shutdown()
        receiver_thread.join(timeout=2)


def test_receiver_rejects_unauthorized_peer_uid(tmp_path):
    path = str(tmp_path / "private.sock")
    receiver = ExternalEventReceiver(path, allowed_uids={-1})
    receiver.start()
    thread = threading.Thread(target=receiver.serve_forever, daemon=True)
    thread.start()
    try:
        client = socket.socket(socket.AF_UNIX, socket.SOCK_SEQPACKET)
        client.connect(path)
        client.sendall(_record(1))
        time.sleep(0.1)
        client.close()
        time.sleep(0.1)
        stats = receiver.snapshot()
        assert stats.get("unauthorized_connections", 0) == 1
        assert stats.get("events_received", 0) == 0
    finally:
        receiver.shutdown()
        thread.join(timeout=2)

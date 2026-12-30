from __future__ import annotations
import os, subprocess, tempfile, time
from pathlib import Path
from quasar.qas07.native_event_bridge import NativePolicyAdapter
from quasar.qas07.native_policy_control import UnixPolicyClient

def main() -> int:
    daemon = os.environ.get("QNIL_POLICY_DAEMON")
    if not daemon:
        raise SystemExit("QNIL_POLICY_DAEMON must point to compiled policy_daemon")
    path = f"/tmp/qnil-policy-python-{os.getpid()}.sock"
    proc = subprocess.Popen([daemon, path], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    try:
        ready = False
        for _ in range(200):
            if Path(path).exists():
                ready = True
                break
            if proc.poll() is not None:
                raise RuntimeError(proc.stderr.read() if proc.stderr else "daemon exited")
            time.sleep(.01)
        assert ready
        adapter = NativePolicyAdapter()
        adapter.register_unix_endpoint("QNIL_MODULE_ARTIFACT", path, session_id=42, device_id=77)
        applied = adapter.apply("QNIL_MODULE_ARTIFACT", False)
        assert applied["action"] == "APPLIED" and applied["applied"] is True
        assert applied["evidence"]["current_value"] is False
        state = UnixPolicyClient(path).query("QNIL_MODULE_ARTIFACT", session_id=42, device_id=77)
        assert state["action"] == "CONFIGURATION" and state["current_value"] is False
        restored = adapter.apply("QNIL_MODULE_ARTIFACT", True)
        assert restored["action"] == "APPLIED" and restored["evidence"]["current_value"] is True
        print("Python NativePolicyAdapter ↔ native C endpoint: PASS (apply, ACK, readback query, restore)")
        return 0
    finally:
        proc.terminate()
        try: proc.wait(timeout=2)
        except subprocess.TimeoutExpired: proc.kill(); proc.wait()

if __name__ == "__main__":
    raise SystemExit(main())

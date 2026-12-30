"""Versioned, bounded bidirectional policy-control protocol for QAS-07 Round11.

This host-side transport is deliberately fail-closed. A command is APPLIED only
when the native endpoint returns an explicit acknowledgement with matching IDs.
"""
from __future__ import annotations
import json, os, socket, struct, time, uuid
from collections import deque
from dataclasses import dataclass
from typing import Any, Callable

PROTOCOL_VERSION = 1
MAX_FRAME_BYTES = 4096
_HEADER = struct.Struct("!I")
_ALLOWED_CLASSES = {"OBSERVATION", "RECOMMENDATION", "CONFIGURATION", "APPLIED", "UNSUPPORTED"}

class PolicyProtocolError(ValueError): pass

@dataclass(frozen=True)
class PolicyCommand:
    request_id: str
    session_id: int
    device_id: int
    policy_id: str
    value: Any
    expected_generation: int
    ttl_ms: int
    reversible: bool = True
    rollback_of: str | None = None

    def encode(self) -> bytes:
        obj = {"protocol_version": PROTOCOL_VERSION, "kind": "policy_command",
               "request_id": self.request_id, "session_id": self.session_id,
               "device_id": self.device_id, "policy_id": self.policy_id,
               "value": self.value, "expected_generation": self.expected_generation,
               "ttl_ms": self.ttl_ms, "reversible": self.reversible,
               "rollback_of": self.rollback_of}
        raw = json.dumps(obj, separators=(",", ":"), sort_keys=True).encode()
        if len(raw) > MAX_FRAME_BYTES: raise PolicyProtocolError("command frame too large")
        return _HEADER.pack(len(raw)) + raw

@dataclass(frozen=True)
class PolicyAck:
    request_id: str
    action: str
    applied: bool
    generation: int
    reason: str = ""
    previous_value: Any = None
    current_value: Any = None

    def encode(self) -> bytes:
        raw = json.dumps({"protocol_version": PROTOCOL_VERSION, "kind": "policy_ack",
            "request_id": self.request_id, "action": self.action, "applied": self.applied,
            "generation": self.generation, "reason": self.reason,
            "previous_value": self.previous_value, "current_value": self.current_value},
            separators=(",", ":"), sort_keys=True).encode()
        if len(raw) > MAX_FRAME_BYTES: raise PolicyProtocolError("ack frame too large")
        return _HEADER.pack(len(raw)) + raw

def _recv_exact(sock: socket.socket, count: int) -> bytes:
    out=bytearray()
    while len(out)<count:
        part=sock.recv(count-len(out))
        if not part: raise ConnectionError("peer closed during frame")
        out.extend(part)
    return bytes(out)

def recv_frame(sock: socket.socket) -> dict[str, Any]:
    size=_HEADER.unpack(_recv_exact(sock,4))[0]
    if size < 2 or size > MAX_FRAME_BYTES: raise PolicyProtocolError("invalid frame length")
    try: obj=json.loads(_recv_exact(sock,size).decode("utf-8"))
    except (UnicodeDecodeError,json.JSONDecodeError) as exc: raise PolicyProtocolError("invalid frame JSON") from exc
    if not isinstance(obj,dict) or obj.get("protocol_version") != PROTOCOL_VERSION:
        raise PolicyProtocolError("unsupported protocol version")
    return obj

class UnixPolicyClient:
    """Bounded client for a native policy endpoint; never claims success without ACK."""
    def __init__(self, path: str, timeout: float=0.25):
        if not path or len(os.fsencode(path)) >= 108 or not (0 < timeout <= 5):
            raise ValueError("invalid policy endpoint configuration")
        self.path, self.timeout = path, timeout

    def _exchange(self, payload: dict[str, Any], request_id: str) -> dict[str, Any]:
        raw = json.dumps(payload, separators=(",", ":"), sort_keys=True).encode()
        if len(raw) > MAX_FRAME_BYTES:
            raise PolicyProtocolError("command frame too large")
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as sock:
            sock.settimeout(self.timeout)
            sock.connect(self.path)
            sock.sendall(_HEADER.pack(len(raw)) + raw)
            ack = recv_frame(sock)
        if ack.get("kind") != "policy_ack" or ack.get("request_id") != request_id:
            raise PolicyProtocolError("ACK identity mismatch")
        if ack.get("action") not in _ALLOWED_CLASSES or not isinstance(ack.get("applied"), bool):
            raise PolicyProtocolError("invalid ACK action")
        if ack["action"] == "APPLIED" and ack["applied"] is not True:
            raise PolicyProtocolError("APPLIED ACK must explicitly confirm applied=true")
        if ack["action"] != "APPLIED" and ack["applied"]:
            raise PolicyProtocolError("non-APPLIED ACK cannot claim application")
        return ack

    def request(self, command: PolicyCommand) -> dict[str, Any]:
        payload = {"protocol_version": PROTOCOL_VERSION, "kind": "policy_command",
                   "request_id": command.request_id, "session_id": command.session_id,
                   "device_id": command.device_id, "policy_id": command.policy_id,
                   "value": command.value, "expected_generation": command.expected_generation,
                   "ttl_ms": command.ttl_ms, "reversible": command.reversible,
                   "rollback_of": command.rollback_of}
        return self._exchange(payload, command.request_id)

    def query(self, policy_id: str, *, session_id: int, device_id: int,
              request_id: str | None = None) -> dict[str, Any]:
        rid = request_id or uuid.uuid4().hex
        return self._exchange({"protocol_version": PROTOCOL_VERSION, "kind": "policy_query",
                               "request_id": rid, "session_id": session_id,
                               "device_id": device_id, "policy_id": policy_id}, rid)

class PolicyControlServer:
    """Small reference endpoint with bounded frames and explicit native handler."""
    def __init__(self, path: str, handler: Callable[[dict[str,Any]],dict[str,Any]], *, timeout: float=.25):
        if not callable(handler): raise ValueError("native handler required")
        self.path, self.handler, self.timeout = path, handler, timeout
        self._server: socket.socket | None = None
        self._generation=0
        self._seen: set[str]=set()
        self._seen_order: deque[str]=deque()
        self._history: dict[str,dict[str,Any]]={}

    def start(self):
        if os.path.lexists(self.path): raise FileExistsError(self.path)
        srv=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM)
        old=os.umask(0o077)
        try:
            srv.bind(self.path); os.chmod(self.path,0o600); srv.listen(8); srv.settimeout(self.timeout)
            self._server=srv
        except Exception:
            srv.close(); raise
        finally: os.umask(old)

    def serve_once(self) -> bool:
        if self._server is None: self.start()
        assert self._server is not None
        try: conn,_=self._server.accept()
        except socket.timeout: return False
        with conn:
            conn.settimeout(self.timeout)
            try:
                cmd=recv_frame(conn)
                ack=self._handle(cmd)
            except (OSError,PolicyProtocolError,ValueError,TypeError) as exc:
                ack={"protocol_version":PROTOCOL_VERSION,"kind":"policy_ack",
                     "request_id":"invalid","action":"UNSUPPORTED","applied":False,
                     "generation":self._generation,"reason":type(exc).__name__}
            raw=json.dumps(ack,separators=(",",":"),sort_keys=True).encode()
            if len(raw)<=MAX_FRAME_BYTES: conn.sendall(_HEADER.pack(len(raw))+raw)
        return True

    def _handle(self, cmd: dict[str,Any]) -> dict[str,Any]:
        rid=cmd.get("request_id")
        if cmd.get("kind")!="policy_command" or not isinstance(rid,str) or not rid or len(rid)>64:
            raise PolicyProtocolError("invalid command identity")
        if rid in self._seen: raise PolicyProtocolError("duplicate request")
        self._seen.add(rid)
        self._seen_order.append(rid)
        while len(self._seen_order) > 8192:
            self._seen.discard(self._seen_order.popleft())
        sid,did=cmd.get("session_id"),cmd.get("device_id")
        gen,ttl=cmd.get("expected_generation"),cmd.get("ttl_ms")
        if any(isinstance(x,bool) or not isinstance(x,int) or not 1<=x<=(1<<64)-1 for x in (sid,did)):
            raise PolicyProtocolError("invalid session/device")
        if isinstance(gen,bool) or not isinstance(gen,int) or not 0<=gen<=(1<<64)-1 or isinstance(ttl,bool) or not isinstance(ttl,int) or not 1<=ttl<=30000:
            raise PolicyProtocolError("invalid generation or TTL")
        if not isinstance(cmd.get("reversible"), bool):
            raise PolicyProtocolError("invalid reversible flag")
        rollback_of=cmd.get("rollback_of")
        if rollback_of is not None and (not isinstance(rollback_of,str) or len(rollback_of)>64):
            raise PolicyProtocolError("invalid rollback reference")
        if gen!=self._generation:
            return self._ack(rid,"UNSUPPORTED",False,"generation conflict")
        policy=cmd.get("policy_id")
        if not isinstance(policy,str) or not 1<=len(policy)<=96: raise PolicyProtocolError("invalid policy_id")
        result=self.handler(cmd)
        if not isinstance(result,dict): raise PolicyProtocolError("native handler returned invalid result")
        applied=result.get("applied") is True
        action="APPLIED" if applied else "UNSUPPORTED"
        if applied:
            self._generation+=1
            self._history[rid]={"policy_id":policy,"previous_value":result.get("previous_value"),
                                "current_value":result.get("current_value"),"generation":self._generation}
        return self._ack(rid,action,applied,str(result.get("reason","")),
                         result.get("previous_value"),result.get("current_value"))

    def _ack(self,rid,action,applied,reason="",previous=None,current=None):
        return {"protocol_version":PROTOCOL_VERSION,"kind":"policy_ack","request_id":rid,
                "action":action,"applied":applied,"generation":self._generation,
                "reason":reason,"previous_value":previous,"current_value":current}

    def close(self):
        if self._server: self._server.close(); self._server=None
        try: os.unlink(self.path)
        except FileNotFoundError: pass

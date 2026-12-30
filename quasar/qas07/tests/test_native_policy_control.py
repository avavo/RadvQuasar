import os, socket, threading, uuid
import pytest
from qas07.native_policy_control import (PolicyCommand, PolicyControlServer,
    UnixPolicyClient, PolicyProtocolError, MAX_FRAME_BYTES)

def run_server(server, stop):
    while not stop.is_set():
        try: server.serve_once()
        except OSError: break

def test_real_unix_command_ack_and_explicit_apply(tmp_path):
    path=str(tmp_path/"policy.sock")
    values={"v":1}
    def handler(cmd):
        old=values["v"]; values["v"]=cmd["value"]
        return {"applied":True,"previous_value":old,"current_value":values["v"]}
    server=PolicyControlServer(path,handler,timeout=.05); server.start()
    stop=threading.Event(); th=threading.Thread(target=run_server,args=(server,stop)); th.start()
    try:
        command=PolicyCommand(uuid.uuid4().hex,7,9,"test.policy",2,0,1000)
        ack=UnixPolicyClient(path,.5).request(command)
        assert ack["action"]=="APPLIED" and ack["applied"] is True
        assert ack["previous_value"]==1 and ack["current_value"]==2
    finally:
        stop.set(); server.close(); th.join(timeout=1)

def test_unsupported_is_not_reported_applied(tmp_path):
    path=str(tmp_path/"policy.sock")
    server=PolicyControlServer(path,lambda cmd:{"applied":False,"reason":"no native capability"},timeout=.05)
    server.start(); stop=threading.Event(); th=threading.Thread(target=run_server,args=(server,stop)); th.start()
    try:
        ack=UnixPolicyClient(path,.5).request(PolicyCommand(uuid.uuid4().hex,1,2,"missing",3,0,1000))
        assert ack["action"]=="UNSUPPORTED" and ack["applied"] is False
    finally: stop.set(); server.close(); th.join(timeout=1)

def test_stale_generation_fails_closed(tmp_path):
    path=str(tmp_path/"policy.sock"); server=PolicyControlServer(path,lambda cmd:{"applied":True},timeout=.05)
    server.start(); stop=threading.Event(); th=threading.Thread(target=run_server,args=(server,stop)); th.start()
    try:
        ack=UnixPolicyClient(path,.5).request(PolicyCommand(uuid.uuid4().hex,1,2,"p",1,9,1000))
        assert ack["action"]=="UNSUPPORTED" and not ack["applied"]
        assert "generation conflict" in ack["reason"]
    finally: stop.set(); server.close(); th.join(timeout=1)

def test_oversized_frame_rejected():
    cmd=PolicyCommand(uuid.uuid4().hex,1,2,"p","x"*(MAX_FRAME_BYTES+10),0,1000)
    with pytest.raises(PolicyProtocolError): cmd.encode()

def test_adapter_never_marks_applied_without_explicit_confirmation():
    from qas07.native_event_bridge import NativePolicyAdapter
    adapter=NativePolicyAdapter()
    adapter.register("unsafe",lambda payload:{"action":"APPLIED","applied":False})
    result=adapter.apply("unsafe",1)
    assert result["action"]=="UNSUPPORTED" and result["applied"] is False


def test_adapter_unix_endpoint_tracks_generation_between_commands(tmp_path):
    from qas07.native_event_bridge import NativePolicyAdapter
    path=str(tmp_path/"policy.sock"); value={"v":0}
    def handler(cmd):
        old=value["v"]; value["v"]=cmd["value"]
        return {"applied":True,"previous_value":old,"current_value":value["v"]}
    server=PolicyControlServer(path,handler,timeout=.05); server.start()
    stop=threading.Event(); th=threading.Thread(target=run_server,args=(server,stop)); th.start()
    try:
        adapter=NativePolicyAdapter()
        adapter.register_unix_endpoint("runtime.test",path,session_id=3,device_id=4,timeout=.5)
        first=adapter.apply("runtime.test",1)
        second=adapter.apply("runtime.test",2)
        assert first["action"]==second["action"]=="APPLIED"
        assert second["evidence"]["generation"]==2
    finally: stop.set(); server.close(); th.join(timeout=1)


def test_adapter_rejects_ack_when_owner_readback_differs_from_request():
    from qas07.native_event_bridge import NativePolicyAdapter
    adapter = NativePolicyAdapter()
    adapter.register("native.toggle", lambda payload: {
        "action": "APPLIED", "applied": True, "current_value": not payload["value"]})
    result = adapter.apply("native.toggle", True)
    assert result["action"] == "UNSUPPORTED" and result["applied"] is False

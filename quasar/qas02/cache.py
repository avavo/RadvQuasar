"""Content-addressed, atomic shader artifact cache with integrity checking."""
from __future__ import annotations
import hashlib, json, os, tempfile, time
from pathlib import Path

class ShaderCache:
    def __init__(self, directory: str, namespace: str="quasar-qas02-v1", max_bytes: int=256*1024*1024):
        self.root=Path(directory); self.namespace=namespace; self.max_bytes=max(0,int(max_bytes))
        self.root.mkdir(parents=True,exist_ok=True); self.hits=0; self.misses=0; self.corruptions=0
    def _key(self, shader: bytes, compiler_key: str="", driver_version: str="unknown") -> str:
        h=hashlib.sha256(); h.update(self.namespace.encode()); h.update(b'\0'); h.update(driver_version.encode()); h.update(b'\0'); h.update(compiler_key.encode()); h.update(b'\0'); h.update(shader)
        return h.hexdigest()
    def get(self, shader: bytes, compiler_key: str="", driver_version: str="unknown") -> bytes|None:
        key=self._key(shader,compiler_key,driver_version); p=self.root/(key+'.json')
        try:
            obj=json.loads(p.read_text())
            if not isinstance(obj,dict): raise ValueError('cache entry is not an object')
            payload=bytes.fromhex(obj['payload_hex'])
            if obj.get('key') != key or hashlib.sha256(payload).hexdigest()!=obj.get('payload_sha256'):
                raise ValueError('cache integrity mismatch')
            self.hits+=1; return payload
        except FileNotFoundError:
            self.misses+=1; return None
        except (OSError,ValueError,KeyError,TypeError,json.JSONDecodeError):
            self.corruptions+=1; self.misses+=1
            try: p.unlink()
            except OSError: pass
            return None
    def put(self, shader: bytes, artifact: bytes, compiler_key: str="", driver_version: str="unknown") -> str:
        key=self._key(shader,compiler_key,driver_version); payload=bytes(artifact)
        obj={"schema":"quasar.qas02.cache-entry","version":1,"key":key,
             "created_unix":time.time(),"payload_sha256":hashlib.sha256(payload).hexdigest(),
             "payload_hex":payload.hex()}
        encoded=(json.dumps(obj,separators=(',',':'))+'\n').encode()
        if self.max_bytes and len(encoded)>self.max_bytes: raise ValueError('artifact exceeds cache size limit')
        destination=self.root/(key+'.json')
        if self.max_bytes:
            existing=destination.stat().st_size if destination.exists() else 0
            files=sorted((x for x in self.root.glob('*.json') if x != destination),key=lambda x: x.stat().st_mtime_ns)
            total=sum(x.stat().st_size for x in files)+existing
            while total+len(encoded)>self.max_bytes and files:
                victim=files.pop(0); size=victim.stat().st_size; victim.unlink(); total-=size
            if total+len(encoded)>self.max_bytes: raise ValueError('cache capacity cannot accommodate artifact')
        fd,tmp=tempfile.mkstemp(prefix='.qas02-',dir=self.root)
        try:
            with os.fdopen(fd,'wb') as f: f.write(encoded); f.flush(); os.fsync(f.fileno())
            os.replace(tmp,destination)
        finally:
            try: os.unlink(tmp)
            except FileNotFoundError: pass
        return key
    def stats(self) -> dict:
        files=list(self.root.glob('*.json'))
        return {"hits":self.hits,"misses":self.misses,"corruptions":self.corruptions,
                "entries":len(files),"bytes":sum(p.stat().st_size for p in files if p.exists()),
                "namespace":self.namespace}

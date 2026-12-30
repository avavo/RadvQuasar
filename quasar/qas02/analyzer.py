"""Conservative SPIR-V/NIR inspection. Never rewrites shader programs."""
from __future__ import annotations
import hashlib, struct
from collections import Counter

SPIRV_MAGIC = 0x07230203

def analyze_shader(data: bytes, label: str = "shader") -> dict:
    if not isinstance(data, (bytes, bytearray)):
        raise TypeError("shader input must be bytes")
    raw = bytes(data)
    digest = hashlib.sha256(raw).hexdigest()
    result = {"schema":"quasar.qas02.shader-analysis", "version":1,
              "label":label, "sha256":digest, "size_bytes":len(raw),
              "format":"unknown", "validity":"unrecognized", "instruction_count":None,
              "opcode_histogram":{}, "entry_points":[], "warnings":[]}
    if len(raw) >= 20 and len(raw) % 4 == 0:
        words = struct.unpack('<' + 'I'*(len(raw)//4), raw)
        if words[0] == SPIRV_MAGIC:
            result.update(format="SPIR-V", validity="valid-header", spirv_version=f"{(words[1]>>16)&255}.{(words[1]>>8)&255}",
                          generator=words[2], bound=words[3])
            hist=Counter(); entries=[]; offset=5; count=0
            while offset < len(words):
                first=words[offset]; wc=first>>16; opcode=first&0xffff
                if wc == 0 or offset+wc > len(words):
                    result["validity"]="malformed-instruction-stream"
                    result["warnings"].append(f"Malformed instruction at word {offset}.")
                    break
                hist[str(opcode)] += 1; count += 1
                if opcode == 15 and wc >= 4: # OpEntryPoint
                    model=words[offset+1]; ident=words[offset+2]
                    name_words=words[offset+3:offset+wc]
                    name_bytes=b''.join(struct.pack('<I',w) for w in name_words).split(b'\0',1)[0]
                    entries.append({"execution_model":model,"function_id":ident,"name":name_bytes.decode('utf-8','replace')})
                offset += wc
            result["instruction_count"]=count; result["opcode_histogram"]=dict(hist); result["entry_points"]=entries
            if result["validity"] == "valid-header": result["validity"]="instruction-stream-parsed"
            if not entries: result["warnings"].append("No OpEntryPoint found; module may be incomplete or library-like.")
        else:
            result["warnings"].append("Input is not a SPIR-V binary (magic mismatch).")
    else:
        result["warnings"].append("Input is too small or not word-aligned for SPIR-V parsing.")
    return result

def analyze_nir_text(text: str, label: str="nir") -> dict:
    lines=[line.strip() for line in text.splitlines() if line.strip() and not line.lstrip().startswith('#')]
    op_counts=Counter()
    for line in lines:
        # Mesa NIR dumps commonly use '%N = opcode ...'; retain conservative tokenization.
        rhs=line.split('=',1)[-1].strip() if '=' in line else line
        token=rhs.split(None,1)[0] if rhs else "unknown"
        op_counts[token]+=1
    return {"schema":"quasar.qas02.nir-analysis","version":1,"label":label,
            "line_count":len(lines),"instruction_estimate":sum(op_counts.values()),
            "opcode_histogram":dict(op_counts),"format":"NIR text dump",
            "transformations_applied":False,
            "note":"Textual heuristic only; this is not Mesa's NIR parser or validator."}

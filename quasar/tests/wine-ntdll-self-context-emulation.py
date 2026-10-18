"""Compare original and candidate AArch64 NtGetContextThread machine code.

Dependencies: unicorn, pyelftools. Wine/server calls are mocked at their actual
entry points; the original and patched function bodies execute in the emulator.
"""
import argparse
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import random
import struct
import sys

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('original', type=Path)
p.add_argument('candidate', type=Path)
p.add_argument('--libraries', type=Path, required=True)
p.add_argument('--output', type=Path, required=True)
a = p.parse_args()
sys.path.insert(0, str(a.libraries.resolve()))
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM64, UC_MODE_ARM, UC_HOOK_CODE
import unicorn.arm64_const as R

TEB, FRAME, CTX, IMAGE, STACK, STOP = 0x200000, 0x210000, 0x220000, 0x230000, 0x300000, 0x400000
MASK = (1 << 64) - 1


def run(binary, handle, flags, seed):
    u = Uc(UC_ARCH_ARM64, UC_MODE_ARM)
    u.mem_map(0, 0x500000)
    u.reg_write(R.UC_ARM64_REG_CPACR_EL1, 3 << 20)
    for segment in ELFFile(io.BytesIO(binary)).iter_segments():
        if segment['p_type'] == 'PT_LOAD':
            u.mem_write(segment['p_vaddr'], segment.data())
    rng = random.Random(seed)
    u.mem_write(FRAME, rng.randbytes(0x400))
    u.mem_write(CTX, rng.randbytes(0x400))
    u.mem_write(CTX, struct.pack('<I', flags))
    u.mem_write(TEB + 0x2f0, struct.pack('<Q', FRAME))
    u.mem_write(TEB + 0x48, struct.pack('<I', 1234))
    u.mem_write(0x88810, struct.pack('<Q', IMAGE))
    u.mem_write(IMAGE + 0x30, struct.pack('<H', 0x8664))
    u.reg_write(R.UC_ARM64_REG_X0, handle & MASK)
    u.reg_write(R.UC_ARM64_REG_X1, CTX)
    u.reg_write(R.UC_ARM64_REG_SP, STACK + 0x8000)
    u.reg_write(R.UC_ARM64_REG_LR, STOP)
    saved = {}
    for n in range(19, 30):
        reg = getattr(R, 'UC_ARM64_REG_X' + str(n))
        saved[reg] = rng.getrandbits(64)
        u.reg_write(reg, saved[reg])
    calls = []

    def hook(uc, pc, size, user):
        if pc == STOP:
            uc.emu_stop()
            return
        handled = True
        if pc == 0x72424:  # NtCurrentTeb
            uc.reg_write(R.UC_ARM64_REG_X0, TEB)
        elif pc == 0x75ab4:  # NtQueryInformationThread
            calls.append('query')
            assert uc.reg_read(R.UC_ARM64_REG_X1) == 0
            target = uc.reg_read(R.UC_ARM64_REG_X2)
            tid = 1234 if handle in (-2, 0x1234) else 5678
            uc.mem_write(target, bytes(48))
            uc.mem_write(target + 24, struct.pack('<Q', tid))
            uc.reg_write(R.UC_ARM64_REG_X0, 0)
        elif pc in (0x732f0, 0x733d8):
            calls.append('suspend' if pc == 0x732f0 else 'resume')
            uc.reg_write(R.UC_ARM64_REG_X0, 0)
        elif pc == 0x7462c:  # get_thread_context
            calls.append('context')
            uc.mem_write(uc.reg_read(R.UC_ARM64_REG_X2), bytes(4))
            uc.reg_write(R.UC_ARM64_REG_X0, 0)
        elif pc == 0x85d40:  # memcpy
            dst, src, count = [uc.reg_read(getattr(R, 'UC_ARM64_REG_X' + str(n))) for n in range(3)]
            uc.mem_write(dst, bytes(uc.mem_read(src, count)))
        elif pc == 0x5c2f4:  # wine_dbg_log: diagnostics have no context side effects
            uc.reg_write(R.UC_ARM64_REG_X0, 0)
        else:
            handled = False
        if handled:
            uc.reg_write(R.UC_ARM64_REG_PC, uc.reg_read(R.UC_ARM64_REG_LR))

    u.hook_add(UC_HOOK_CODE, hook)
    try:
        u.emu_start(0x5c6a8, STOP + 4, count=2000)
    except Exception as error:
        raise RuntimeError(f'Emulation failed at PC={u.reg_read(R.UC_ARM64_REG_PC):#x}, handle={handle}, flags={flags:#x}') from error
    assert u.reg_read(R.UC_ARM64_REG_PC) == STOP, 'Function did not return'
    assert u.reg_read(R.UC_ARM64_REG_SP) == STACK + 0x8000
    for reg, value in saved.items():
        assert u.reg_read(reg) == value, 'Callee-saved register was changed'
    return bytes(u.mem_read(CTX, 0x400)), u.reg_read(R.UC_ARM64_REG_X0), calls


original, candidate = a.original.read_bytes(), a.candidate.read_bytes()
cases = []
for handle in (-2, 0x1234, 0x5678):
    for seed, bits in enumerate([0, 1, 2, 4, 8, 16, 7, 15, 31, 0x10000000, 0x80000007, 0xffffffff]):
        flags = bits | 0x400000
        before = run(original, handle, flags, seed)
        after = run(candidate, handle, flags, seed)
        assert before[:2] == after[:2], (handle, hex(flags), 'Output differs')
        if handle == -2:
            assert before[2] == ['query'] and after[2] == [], (before[2], after[2])
        else:
            assert before[2] == after[2]
        cases.append({'handle': handle, 'flags': hex(flags), 'before': before[2], 'after': after[2]})

spec = importlib.util.spec_from_file_location('patcher', Path(__file__).parents[1] / 'scripts/patch-wine-ntdll-thread-fastpath.py')
patcher = importlib.util.module_from_spec(spec)
spec.loader.exec_module(patcher)
assert patcher.patch(original) == candidate
try:
    patcher.patch(candidate)
except ValueError:
    pass
else:
    raise AssertionError('Already-patched input was accepted')

summary = {'status': 'PASS', 'cases': len(cases), 'detail': cases,
           'candidate_sha256': hashlib.sha256(candidate).hexdigest(),
           'scope': 'AArch64 body execution with mocked Wine/server calls; not a game test'}
a.output.parent.mkdir(parents=True, exist_ok=True)
a.output.write_text(json.dumps(summary, indent=2) + '\n')
print('PASS', len(cases), 'cases; identical context, result and callee-saved registers; self query 1 -> 0')

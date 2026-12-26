import importlib.util
from pathlib import Path
import tempfile

script=Path(__file__).resolve().parents[1]/'scripts'/'analyze-xpc03-memory-trace.py'
spec=importlib.util.spec_from_file_location('xpc03_trace',script)
mod=importlib.util.module_from_spec(spec); spec.loader.exec_module(mod)

def test_peak_is_exact_event_peak_and_lifetimes():
    trace='''create image=0x1 format=37 extent=64x64x1 mips=1 layers=1 size=16384 planes=1 p0=16384 p1=0 target=37
allocate memory=0xa size=16384 bo_size=32768 type=1 dedicated_image=0x1
allocate memory=0xb size=8192 bo_size=8192 type=2 dedicated_image=0x0
free memory=0xa
destroy image=0x1
free memory=0xb
'''
    with tempfile.TemporaryDirectory() as td:
        path=Path(td)/'trace.log'; path.write_text(trace)
        result=mod.analyze(path)
    assert result['peak']['live_device_memory_bytes']==40960
    assert result['peak']['line']==3
    assert result['end']['live_device_memory_bytes']==0
    assert result['end']['live_images']==0
    assert result['statistics']['memory_allocate']==2
    assert result['statistics']['memory_free']==2
    assert result['interpretation']['cache_hit_rate']=='not_available_from_this_trace'

def test_unknown_free_is_reported():
    with tempfile.TemporaryDirectory() as td:
        path=Path(td)/'trace.log'; path.write_text('free memory=0xdead\n')
        result=mod.analyze(path)
    assert result['statistics']['free_unknown_memory']==1

if __name__=='__main__':
    test_peak_is_exact_event_peak_and_lifetimes(); test_unknown_free_is_reported()
    print('XPC-03 trace analyzer tests: PASS (2 tests)')

"""Capture a short manual sample with temporary existing driver diagnostics."""
import os
import argparse
import json
from pathlib import Path
import re
import subprocess
import time
import xml.etree.ElementTree as ET

p = argparse.ArgumentParser()
p.add_argument('tag')
p.add_argument('--property', action='append', default=[])
p.add_argument('--landscape',action='store_true')
p.add_argument('--burst',type=int,default=1)
p.add_argument('--camera-path',action='store_true')
p.add_argument('--motion-burst',action='store_true')
a = p.parse_args()
if not re.fullmatch(r'[a-z0-9-]+', a.tag): raise SystemExit('Invalid capture tag')
if not 1<=a.burst<=12:raise SystemExit('Burst must be 1..12')
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', os.environ['QUASAR_ADB_SERIAL']]
out = Path(__file__).resolve().parents[2] / 'data/devices/SM-S926B/2026-10-13-artifacts-perf8'
allowed = {'debug.radv_xclipse_cbflush': {'all', 'meta', 'begin', 'end', 'boundary'}, 'debug.radv_xclipse_depth_sync': {'0', '1'},
           'debug.radv_xclipse_adpf': {'0', '1'}, 'debug.radv_xclipse_adpf_fps': {'30', '60', '120'},
           'debug.radv_xclipse_hang_wa': {'1', '2', '3'},
           'debug.radv_xclipse_nodcc':{'0','1'},'debug.radv_xclipse_mrt_share_disable':{'0','1'}}
props = {}
for entry in a.property:
    name, sep, value = entry.partition('=')
    if not sep or value not in allowed.get(name, set()): raise SystemExit('Invalid diagnostic property')
    props[name] = value

def call(*args):
    return subprocess.check_output(adb + list(args), timeout=20)

def foreground():
    return next((line.strip() for line in call('shell', 'dumpsys', 'activity', 'activities').decode().splitlines()
                 if 'topResumedActivity=' in line), '')

for _ in range(8):
    activity=foreground()
    if 'com.faux.vktest/com.khronos.vulkan_samples.NativeSampleActivity' not in activity:break
    time.sleep(0.25)
if 'com.faux.vktest/com.khronos.vulkan_samples.SampleLauncherActivity' not in activity:
    raise SystemExit('Open the Faux Samples screen first')
names = call('shell', 'ps -A -o NAME')
if re.search(rb'wineserver|GhostOfTsushima[.]exe|RE2[.]exe|com[.]faux[.]vktest:run', names):
    raise SystemExit('Another GPU workload is active')
original = {name: call('shell', 'getprop', name).decode().strip() for name in props}
rotation={name:call('shell','settings','get','system',name).decode().strip() for name in
          ('accelerometer_rotation','user_rotation')} if a.landscape else {}
before = call('shell', 'cat', '/sys/kernel/gpu/gpu_info')
started = False
try:
    if a.landscape:
        call('shell','settings','put','system','accelerometer_rotation','0')
        call('shell','settings','put','system','user_rotation','1')
        time.sleep(0.8)
    for name, value in props.items():
        call('shell', 'setprop ' + name + ' ' + value)
        if call('shell', 'getprop', name).decode().strip() != value: raise RuntimeError('Property not applied')
    call('shell', 'uiautomator dump /sdcard/quasar-ui.xml')
    tabs=ET.fromstring(call('shell','cat /sdcard/quasar-ui.xml'))
    tab=next((n for n in tabs.iter('node') if n.get('package')=='com.faux.vktest' and n.get('text')=='Performance'),None)
    if tab is None:raise RuntimeError('Faux Samples tabs are not visible')
    tx0,ty0,tx1,ty1=map(int,re.findall(r'\d+',tab.get('bounds')))
    call('shell','input','tap',str((tx0+tx1)//2),str((ty0+ty1)//2))
    target = None
    for _ in range(10):
        call('shell', 'uiautomator dump /sdcard/quasar-ui.xml')
        tree = ET.fromstring(call('shell', 'cat /sdcard/quasar-ui.xml'))
        target = next((n for n in tree.iter('node') if n.get('package') == 'com.faux.vktest' and n.get('text') == 'Pipeline Barriers'), None)
        if target is not None: break
        bounds = [int(v) for v in re.findall(r'\d+', tree.find('node').get('bounds'))]
        w, h = bounds[2], bounds[3]
        call('shell', 'input', 'swipe', str(w * 3 // 4), str(h * 9 // 10), str(w * 3 // 4), str(h // 2), '180')
    if target is None: raise RuntimeError('Pipeline Barriers is not visible')
    x0, y0, x1, y1 = map(int, re.findall(r'\d+', target.get('bounds')))
    call('shell', 'input', 'tap', str((x0 + x1) // 2), str((y0 + y1) // 2))
    started = True
    time.sleep(3)
    if 'com.faux.vktest/com.khronos.vulkan_samples.NativeSampleActivity' not in foreground():
        raise RuntimeError('Native sample did not open')
    pid = call('shell', 'pidof com.faux.vktest:run').decode().strip()
    if not re.fullmatch(r'\d+', pid): raise RuntimeError('Unexpected native process')
    (out / (a.tag + '.png')).write_bytes(call('exec-out', 'screencap', '-p'))
    for index in range(a.burst):
        (out/(a.tag+'-burst-'+str(index)+'.png')).write_bytes(call('exec-out','screencap','-p'))
    if a.camera_path:
        if not a.landscape:raise RuntimeError('Camera path requires fixed landscape orientation')
        for index,gesture in enumerate([('700','250','400','250'),('600','180','600','300'),('400','250','700','250')]):
            if a.motion_burst:
                process=subprocess.Popen(adb+['shell','input','swipe',*gesture,'1600'],stdout=subprocess.DEVNULL,
                                         stderr=subprocess.PIPE,creationflags=0x08000000)
                for frame in range(4):
                    (out/(a.tag+'-motion-'+str(index)+'-'+str(frame)+'.png')).write_bytes(call('exec-out','screencap','-p'))
                process.communicate(timeout=6)
                if process.returncode:raise RuntimeError('Camera gesture failed')
            else:call('shell','input','swipe',*gesture,'400')
            time.sleep(0.7)
            (out/(a.tag+'-camera-'+str(index)+'.png')).write_bytes(call('exec-out','screencap','-p'))
    (out / (a.tag + '.log')).write_bytes(call('logcat', '-d', '--pid=' + pid, '-t', '1000'))
    clock = call('shell', 'cat', '/sys/kernel/gpu/gpu_clock').decode().strip()
finally:
    if started and 'com.faux.vktest/com.khronos.vulkan_samples.NativeSampleActivity' in foreground():
        call('shell', 'input', 'keyevent', '4')
    for name, value in original.items():
        call('shell', 'setprop ' + name + " '" + value + "'")
        if call('shell', 'getprop', name).decode().strip() != value: raise RuntimeError('Property restore failed')
    for name,value in rotation.items():
        if value=='null':call('shell','settings','delete','system',name)
        else:call('shell','settings','put','system',name,value)
after = call('shell', 'cat', '/sys/kernel/gpu/gpu_info')
record = {'properties': props, 'original_properties_restored': original,'rotation_settings_restored':rotation, 'counters_before': before.decode(),
          'counters_after': after.decode(), 'counters_stable': before == after, 'gpu_clock_khz': clock,
          'initial_settle_seconds': 3,'burst_frames':a.burst,'camera_path':a.camera_path,
          'motion_burst':a.motion_burst,'benchmark': False}
(out / (a.tag + '.json')).write_text(json.dumps(record, indent=2) + '\n')
if before != after: raise SystemExit('STOP: GPU fault counters changed')
print('capture=PASS tag=' + a.tag + ' counters_stable=1 properties_restored=1')

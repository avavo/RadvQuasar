"""Import/select a test driver through the Faux UI, preserving rotation settings."""
import os
import argparse
import json
from pathlib import Path
import re
import subprocess
import time
import xml.etree.ElementTree as ET

p=argparse.ArgumentParser()
p.add_argument('driver',help='ZIP stem as displayed by Faux, or system')
p.add_argument('--import-zip',action='store_true')
p.add_argument('--tab',choices=['run','samples'],default='samples')
a=p.parse_args()
if not re.fullmatch(r'[A-Za-z0-9._-]+',a.driver):raise SystemExit('Invalid driver identifier')
adb=['C:/Users/usuario/Downloads/platform-tools/adb.exe','-s',os.environ['QUASAR_ADB_SERIAL']]
def call(*args):return subprocess.check_output(adb+list(args),timeout=20)
def ui():
    call('shell','uiautomator dump /sdcard/quasar-ui.xml')
    return list(ET.fromstring(call('shell','cat /sdcard/quasar-ui.xml')).iter('node'))
def find(nodes,text=None,rid=None):
    return next((n for n in nodes if n.get('package') in ['com.faux.vktest','com.google.android.documentsui'] and
                 (text is None or n.get('text')==text) and (rid is None or n.get('resource-id')==rid)),None)
def tap(node):
    if node is None:raise RuntimeError('UI item is missing')
    x0,y0,x1,y1=map(int,re.findall(r'\d+',node.get('bounds')))
    if x1<=x0 or y1<=y0:raise RuntimeError('UI item is not visible')
    call('shell','input','tap',str((x0+x1)//2),str((y0+y1)//2))
activity=call('shell','dumpsys','activity','activities').decode()
if not any('topResumedActivity=' in s and 'com.faux.vktest/com.khronos.vulkan_samples.SampleLauncherActivity' in s for s in activity.splitlines()):
    raise SystemExit('Open the Faux launcher first')
if re.search(rb'wineserver|GhostOfTsushima[.]exe|RE2[.]exe|com[.]faux[.]vktest:run',call('shell','ps -A -o NAME')):
    raise SystemExit('A GPU workload is active')
rotation={n:call('shell','settings','get','system',n).decode().strip() for n in ['accelerometer_rotation','user_rotation']}
try:
    call('shell','settings','put','system','accelerometer_rotation','0')
    call('shell','settings','put','system','user_rotation','0')
    time.sleep(0.3)
    nodes=ui();tap(find(nodes,rid='com.faux.vktest:id/nav_drivers'))
    if a.import_zip:
        tap(find(ui(),text='Adicionar driver (ZIP)'))
        tap(find(ui(),rid='com.google.android.documentsui:id/option_menu_search'))
        call('shell','input','text',a.driver)
        call('shell','input','keyevent','66')
        tap(find(ui(),text=a.driver+'.zip'))
    label='O driver que veio com o aparelho (driver do sistema)' if a.driver=='system' else a.driver
    for _ in range(8):
        nodes=ui();target=find(nodes,text=label)
        if target is not None:break
        call('shell','input','swipe','239','908','239','655','200')
    else:raise RuntimeError('Driver is not visible in the list')
    tap(target)
    nodes=ui()
    header=next((n.get('text') for n in nodes if n.get('package')=='com.faux.vktest' and n.get('text','').startswith('Driver: ')),'')
    if a.driver!='system' and a.driver not in header:raise RuntimeError('Selected driver header differs')
    if a.driver=='system' and not re.search(r'system|sistema',header,re.I):raise RuntimeError('System driver header differs')
    tap(find(nodes,rid='com.faux.vktest:id/nav_'+a.tab))
finally:
    for n,v in rotation.items():
        if v=='null':call('shell','settings','delete','system',n)
        else:call('shell','settings','put','system',n,v)
print(json.dumps({'status':'SELECTED','header':header,'rotation_settings_restored':rotation}))

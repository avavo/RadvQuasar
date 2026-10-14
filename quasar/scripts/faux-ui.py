"""Read only FauxVkTest/Android picker UI text, without dumping other apps."""
import subprocess
import sys
import xml.etree.ElementTree as ET
sys.stdout.reconfigure(encoding='utf-8')
adb = 'C:/Users/usuario/Downloads/platform-tools/adb.exe'
subprocess.run([adb, 'shell', 'uiautomator dump /sdcard/quasar-ui.xml'], capture_output=True, check=True, timeout=10)
x = subprocess.run([adb, 'shell', 'cat /sdcard/quasar-ui.xml'], capture_output=True, check=True, timeout=5).stdout
r = ET.fromstring(x)
print('packages=' + ','.join(sorted(set(n.get('package', '') for n in r.iter('node')))))
for n in r.iter('node'):
    if n.get('package') in ('android', 'com.faux.vktest', 'com.google.android.documentsui') and (n.get('text') or n.get('content-desc')):
        print(n.get('text', '')[:200], n.get('content-desc', ''), n.get('bounds'), n.get('resource-id'))

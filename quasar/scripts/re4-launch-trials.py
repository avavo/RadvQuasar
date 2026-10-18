"""Launch RE4 repeatedly and classify each start as reaching an image or hanging on black.

Each trial calls configure-re4-attempt.py (force-stop + launch through the shortcut), then polls
screenshots: a start counts as OK once the centre of the screen (away from the touch overlay)
shows real content. On a hang, thread states are captured with the on-device sampler.
"""
from quasar_lab_device import default_adb_target
import argparse
import io
import json
from pathlib import Path
import re
import statistics
import subprocess
import sys
import time

from PIL import Image

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--first-attempt', type=int, required=True)
p.add_argument('--trials', type=int, default=3)
p.add_argument('--timeout', type=float, default=110.0)
p.add_argument('--label', required=True)
p.add_argument('--serial', default=default_adb_target(), required=not default_adb_target())
p.add_argument('--exec-path', default='/data/user/0/com.winlator.vanilla/files/imagefs/home/xuser-1/'
               '.wine/drive_c/QuasarGames/RE4/re4.exe')
p.add_argument('--env', action='append', default=[])
a = p.parse_args()
root = Path(__file__).resolve().parents[2]
base = root / 'artifacts/re4-startup-20261018'
adb = ['C:/Users/usuario/Downloads/platform-tools/adb.exe', '-s', a.serial]
cache = 'cache/quasar-re4-profile-20261018'


def sh(command, timeout=30):
    return subprocess.run([*adb, 'shell', command], capture_output=True, timeout=timeout).stdout.decode(errors='replace')


def centre_stats():
    png = subprocess.run([*adb, 'exec-out', 'screencap', '-p'], capture_output=True, timeout=30).stdout
    im = Image.open(io.BytesIO(png)).convert('L')
    w, h = im.size
    crop = im.crop((int(w * 0.36), int(h * 0.30), int(w * 0.70), int(h * 0.62))).resize((96, 48))
    px = list(crop.getdata())
    return statistics.mean(px), statistics.pstdev(px), png


def game_pid():
    for line in sh('ps -A -o PID,NAME').splitlines():
        if line.strip().lower().endswith('re4.exe'):
            return line.split()[0]
    return None


results = []
for i in range(a.trials):
    attempt = 'attempt%02d' % (a.first_attempt + i)
    cmd = [sys.executable, str(root / 'quasar/scripts/configure-re4-attempt.py'), '--attempt', attempt,
           '--debug', 'none', '--vkd3d-version', '3.0.1-arm64ec-0', '--env', 'DXVK_LOG_LEVEL=error',
           '--exec-path', a.exec_path]
    for e in a.env:
        cmd += ['--env', e]
    r = subprocess.run(cmd, capture_output=True, timeout=120)
    if r.returncode:
        raise RuntimeError(r.stdout.decode() + r.stderr.decode())
    start = time.time()
    out = base / attempt
    samples, verdict, streak = [], 'hang', 0
    while time.time() - start < a.timeout:
        time.sleep(5)
        mean, sd, png = centre_stats()
        gpu = sh('cat /sys/kernel/gpu/gpu_clock /sys/kernel/gpu/gpu_busy').split()
        t = round(time.time() - start, 1)
        samples.append({'t': t, 'mean': round(mean, 1), 'sd': round(sd, 1), 'gpu': gpu})
        # A black frame is exactly 0/0 in the centre; the dark menu forest is ~18/5. Logos can
        # flash early, so require two consecutive non-black samples after 35 s.
        streak = streak + 1 if (mean > 3 or sd > 2) and t >= 35 else 0
        if streak >= 2:
            verdict = 'ok'
            (out / 'first-image.png').write_bytes(png)
            break
    if verdict == 'hang':
        (out / 'hang-screen.png').write_bytes(png)
        pid = game_pid()
        if pid:
            sh('run-as com.winlator.vanilla sh -c "cd %s && ./wtss %s 3 4000 hang-%s.txt"' % (cache, pid, attempt), 60)
            data = subprocess.run([*adb, 'exec-out', 'run-as', 'com.winlator.vanilla', 'cat',
                                   '%s/hang-%s.txt' % (cache, attempt)], capture_output=True, timeout=60).stdout
            (out / 'threads-hang.txt').write_bytes(data)
    rec = {'attempt': attempt, 'label': a.label, 'env': a.env, 'verdict': verdict,
           'seconds': round(time.time() - start, 1), 'samples': samples}
    (out / 'trial.json').write_text(json.dumps(rec, indent=2) + '\n')
    results.append(rec)
    print('TRIAL', attempt, a.label, verdict, rec['seconds'], 's', flush=True)

summary = base / ('trials-%s.json' % re.sub(r'[^A-Za-z0-9_-]', '_', a.label))
summary.write_text(json.dumps(results, indent=2) + '\n')
print('SUMMARY', a.label, sum(r['verdict'] == 'ok' for r in results), '/', len(results), 'ok')

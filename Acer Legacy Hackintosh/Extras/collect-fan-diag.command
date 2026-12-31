#!/bin/sh
# Acer 5920G - find the fan registers in EC RAM and calibrate the MCH (northbridge) sensor (needs SMC5920G.kext loaded: 1.2.0 publishes "ec-ram" every 10 s).
# About 11 minutes: 3 min idle, 4 min full CPU load, 4 min cool-down. Plug in AC, leave the lid open.
# While it runs, press Enter in this window every time you HEAR the fan change (faster or slower).
# Result: ~/Desktop/fan-diag-<date>.txt   Run:  sh collect-fan-diag.command
{ [ -x /usr/bin/python ] && /usr/bin/python -c 'import subprocess' 2>/dev/null; } || { echo "The fan test needs Mac OS X 10.5 to macOS 12.2 (it uses Apple's Python). Nothing was collected."; exit 1; }
OUT="$HOME/Desktop/fan-diag-$(date +%Y%m%d-%H%M%S).txt"
/usr/bin/python - "$OUT" <<'PY'
import sys, os, re, time, select, subprocess
out = open(sys.argv[1], 'w')
def log(s):
    out.write(s + '\n'); out.flush()
def snap():
    p = subprocess.Popen(['/usr/sbin/ioreg', '-r', '-c', 'SMC5920G', '-l', '-w0'], stdout=subprocess.PIPE)
    t = p.communicate()[0]
    m = re.search(r'"ec-ram" = <([0-9a-fA-F]+)>', t)
    ram = m and [int(m.group(1)[i:i + 2], 16) for i in range(0, len(m.group(1)), 2)]
    def num(k):
        m2 = re.search(r'"%s" = (\d+)' % k, t)
        return m2 and int(m2.group(1))
    temps = re.search(r'"cpu-temps" = <([0-9a-fA-F]+)>', t) or re.search(r'"cpu-temps" = \(([^)]*)\)', t)
    mch = re.search(r'"mch-therm" = \(([^)]*)\)', t)
    ct = temps and temps.group(1).replace(' ', '')
    if mch: ct = '%s mch=%s' % (ct, mch.group(1).replace(' ', ''))
    return ram, num('ec-cpu-temp'), num('gpu-temp'), ct
ram, ect, gt, ct = snap()
if not ram:
    print('The fan registers could not be read: SMC5920G.kext is not loaded, and it is what publishes the EC RAM. Start up with the 5920G EFI, then try again.'); sys.exit(1)
log('### fan-diag  ' + time.ctime() + '  ' + os.popen('sw_vers -productVersion').read().strip())
log('columns: t(s) phase mark ec-cpu-temp gpu-temp cpu-temps mch=TSC1,TSS1,TR1,RTR1,TSTTP1 | 255 EC RAM bytes (hex, offset 0x00..0xFE)')
phases = [('idle', 180), ('load', 240), ('cool', 240)]
samples, marks, load = [], [], []
t0 = time.time(); last = -1; mark_pending = 0
try:
    tty = open('/dev/tty')          # the keyboard: stdin is this script itself (here-document)
except IOError:
    tty = None
print('Watching the fan registers for 11 minutes, one reading every 10 seconds. Plug in the power adapter and leave the lid open.')
print('Press Return whenever you hear the fan change (faster or slower)\xe2\x80\xa6')
for name, dur in phases:
    if name == 'load':
        load = [subprocess.Popen(['/usr/bin/yes'], stdout=open('/dev/null', 'w')) for i in range(2)]
        print('Putting the CPU under full load for 4 minutes\xe2\x80\xa6')
    if name == 'cool':
        for p in load: p.kill() if hasattr(p, 'kill') else os.kill(p.pid, 15)
        print('Load stopped. Cooling down for 4 minutes\xe2\x80\xa6')
    end = time.time() + dur
    while time.time() < end:
        if tty:
            r = select.select([tty], [], [], 1.0)[0]
        else:
            time.sleep(1.0); r = []
        if r and tty.readline() != '':
            mark_pending += 1
            marks.append((int(time.time() - t0), name)); print('Noted a fan change at %d seconds.' % marks[-1][0])
        ram, ect, gt, ct = snap()
        if ram and (ram != last or mark_pending):
            last = ram; ts = int(time.time() - t0)
            samples.append((ts, name, ram, ect))
            log('%4d %-4s %s %s %s %s | %s' % (ts, name, 'M' * mark_pending or '-', ect, gt, ct, ' '.join('%02x' % b for b in ram)))
            mark_pending = 0
for p in load:
    try: os.kill(p.pid, 15)
    except: pass
log('\n### fan changes heard (s, phase): %s' % marks)
log('### bytes that changed (offset: min..max, distinct values, change count, idle avg / load avg / cool avg)')
n = min(len(s[2]) for s in samples)
for o in range(n):
    v = [s[2][o] for s in samples]
    if min(v) == max(v): continue
    ch = sum(1 for i in range(1, len(v)) if v[i] != v[i - 1])
    avg = lambda ph: (lambda l: l and '%.1f' % (float(sum(l)) / len(l)) or '-')([s[2][o] for s in samples if s[1] == ph])
    log('  0x%02x: %3d..%3d  %2d values  %2d changes   %s / %s / %s' % (o, min(v), max(v), len(set(v)), ch, avg('idle'), avg('load'), avg('cool')))
out.close()
print('Saved ' + os.path.basename(sys.argv[1]) + ' to the Desktop.')
PY

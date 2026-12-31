#!/usr/bin/env python3
"""patch_smc_debug1.py <SMC5920G.cpp> - adds the DEBUG flavour to SMC5920G (x64 1.5.49 and the 1.5.49-leo file).

Everything new sits under #ifdef SMC5920G_DEBUG, so a build without -DSMC5920G_DEBUG is byte-identical to the
shipped RELEASE binary (x64 d2cf37c1). The DEBUG build makes the same decisions: no thermal, fan, P-state or timer
change. It only logs more:
  - "smc5920g-build" = DEBUG in ioreg and a start line saying so;
  - the sleep/wake trace on (EC RAM 0xF0-0xFA crumbs via port 2; -smc5920g-notrace still turns it off);
  - an EC RAM snapshot every 60 s unless EcDumpSec asks for another period;
  - invariant checks that log "check failed" with the line (never panic): guard stage/level range, a fan write
    asked for a level outside 1-4.
Same CFBundleVersion and SMC5920G_VERSION as RELEASE; the twin Info.plist differs only in AcerBuildFlavour.
"""
import sys
p = sys.argv[1]; s = open(p).read()
if 'SMC5920G_DEBUG' in s:
    print('already patched'); sys.exit(0)
def rep(a, b, n=1):
    global s
    c = s.count(a)
    if c != n: sys.exit('anchor count %d != %d: %r' % (c, n, a))
    s = s.replace(a, b)
rep('#define EC_BIAS 10', '''#define EC_BIAS 10
#ifdef SMC5920G_DEBUG                               // debug flavour (patch_smc_debug1): same decisions, more logging
#define SMC_CHECK(c) do { if (!(c)) IOLog("SMC5920G: check failed (DEBUG build) line %d: %s\\n", __LINE__, #c); } while (0)
#else
#define SMC_CHECK(c) do { } while (0)
#endif''')
rep('traceOn = cfg("SleepTrace", 0) != 0', 'traceOn = (cfg("SleepTrace", 0) != 0\n#ifdef SMC5920G_DEBUG\n\t\t\t|| true\n#endif\n\t\t\t)')
rep('dumpEvery = cfg("EcDumpSec", 0);', 'dumpEvery = cfg("EcDumpSec", 0);\n#ifdef SMC5920G_DEBUG\n\tif (!dumpEvery) dumpEvery = 60;\n#endif')
rep('setProperty("smc5920g-version", SMC5920G_VERSION);', '''setProperty("smc5920g-version", SMC5920G_VERSION);
#ifdef SMC5920G_DEBUG
		setProperty("smc5920g-build", "DEBUG");
		IOLog("SMC5920G: DEBUG build of " SMC5920G_VERSION ": same decisions as RELEASE; sleep trace, EC RAM snapshots and checks on\\n");
#endif''')
rep('\t\tguardStage = st;', '\t\tguardStage = st;\n\t\tSMC_CHECK(st <= 2 && nl <= 5);')
rep('if (!acpi || !ecReady || lv < 1 || lv > 4)', 'SMC_CHECK(lv >= 1 && lv <= 4);\n\tif (!acpi || !ecReady || lv < 1 || lv > 4)', 2)
open(p, 'w').write(s); print('patched', p)

#!/bin/sh
# build.sh: ACPIBacklight-Leopard.kext (Mac OS X 10.5 / Darwin 9, i386 MH_OBJECT) plus every Leopard gate in kit/.
# Needs: clang/llvm 18, python3, /opt/build/kx (MacKernelSDK, zerofill_last.py, pad105.py) and the
# xnu-1228.9.59 export lists in /opt/build/research/xnu-1228.9.59/config. Exit non-zero on any failed gate.
set -e
H=$(cd "$(dirname "$0")" && pwd); K=$H/kit; O=$H/out; ID=com.darwin.driver.ACPIBacklightLeopard; VER=2.0.3
KX=$O/ACPIBacklight-Leopard.kext
rm -rf $O; mkdir -p $O/obj $O/obj105 $O/logs $KX/Contents/MacOS
# 1. object (MacKernelSDK headers) + gate105 (10.5 kld link rules, xnu-1228.9.59 KPI exports) + abi105proof
PLIST=$H/src/Info.plist sh $K/build-leo-abi105.sh $O/obj/ACPIBacklight.o $ID $VER $H/src -- $H/src/ACPIBacklight-Leopard.cpp
# 2. same source against the 10.5 family headers (IOGraphics-193.2 IODisplay.h, IOACPIFamily IOACPIPlatformDevice.h):
#    the objects must be byte-identical (same vtable slots and mangled names as the 10.5 families)
PREINC=$K/fam105 sh $K/build-leo-abi105.sh $O/obj105/ACPIBacklight.o $ID $VER $H/src -- $H/src/ACPIBacklight-Leopard.cpp >/dev/null
cmp $O/obj/ACPIBacklight.o $O/obj105/ACPIBacklight.o && echo "fam105 headers: object identical"
# 3. family symbols the KPI lists do not cover must be defined by the declared 10.5 families
python3 -I $K/fam105.py $O/obj/ACPIBacklight.o $H/src/Info.plist $K/fam105/src > $O/logs/fam105.txt || { cat $O/logs/fam105.txt; exit 1; }
# 4. bundle
cp $O/obj/ACPIBacklight.o $KX/Contents/MacOS/ACPIBacklight
cp $H/src/Info.plist $KX/Contents/Info.plist
cp $O/obj/ACPIBacklight.o.gate105.txt $O/obj/ACPIBacklight.o.abi105.txt $O/logs/
# 5. duplicate globals vs kernel exports and in-set libraries (10.5 kld "multiple definitions of symbol")
DUP105_EXPORTS=$K/x105 python3 -I $K/dup105.py $KX > $O/logs/dup105.txt || { cat $O/logs/dup105.txt; exit 1; }
# 6. chk105: undefined symbols vs the KPI lists of each OSBundleLibraries entry (no System6.0-only names)
C=$(mktemp -d); mkdir -p $C/kx; cp -R $KX $C/kx/; for f in $K/x105/x-*.exports; do ln -s $f $C/; done
(cd $C && python3 -I $K/chk105.py) > $O/logs/chk105.txt; rm -rf $C
! grep -q "KERNEL-NOT-IN-KPI\|!!" $O/logs/chk105.txt || { cat $O/logs/chk105.txt; exit 1; }
# 7. thin i386 MH_OBJECT, load commands only SEGMENT/SYMTAB/DYSYMTAB, no fat header
python3 -I - $KX/Contents/MacOS/ACPIBacklight > $O/logs/macho.txt <<'EOP'
import sys, struct
d = open(sys.argv[1], 'rb').read()
magic, ct, cst, ft, n = struct.unpack('<5I', d[:20])
assert magic == 0xfeedface and ct == 7 and ft == 1, 'not a thin i386 MH_OBJECT'
o = 28; cmds = []
for _ in range(n):
    c, s = struct.unpack('<2I', d[o:o+8]); cmds.append(c); o += s
assert set(cmds) <= {0x1, 0x2, 0xb, 0x1b}, 'load commands %s' % [hex(c) for c in cmds]
print('thin i386 MH_OBJECT, cpusubtype %d, load commands %s' % (cst, ' '.join({1:'LC_SEGMENT',2:'LC_SYMTAB',0xb:'LC_DYSYMTAB',0x1b:'LC_UUID'}[c] for c in cmds)))
EOP
python3 -I $K/fatcheck.py $KX > $O/logs/fatcheck.txt
# 8. what the code calls (relocations in __text; inherited vtable slots do not count): no 10.6+ API, no logging other than IOLog, no power / idle / wake calls, no new[]
if llvm-objdump --macho -r $KX/Contents/MacOS/ACPIBacklight | awk '/^Relocation information/{t=($3=="(__TEXT,__text)")} t && $4=="True"{print $NF}' | sort -u | grep -E "os_log|kprintf|OSKext|waitForMatchingService|IOPMAssertion|IOPMrootDomain|setIdleTimerPeriod|activityTickle|changePowerState|registerPowerDriver|PMinit|joinPMtree|__Znam|__ZdaPv|cxa_"; then
    echo "build.sh: forbidden import"; exit 1; fi
# no machine names in anything shipped or in the build files
if grep -rniE "5920|aspire|acer" $H/src $KX $K/*.sh $K/*.py $K/tools; then echo "build.sh: machine name in files"; exit 1; fi
(cd $O && md5sum ACPIBacklight-Leopard.kext/Contents/Info.plist ACPIBacklight-Leopard.kext/Contents/MacOS/ACPIBacklight) > $O/MD5SUMS.txt
cat $O/logs/macho.txt $O/MD5SUMS.txt; tail -1 $O/logs/gate105.txt 2>/dev/null || tail -1 $O/logs/ACPIBacklight.o.gate105.txt

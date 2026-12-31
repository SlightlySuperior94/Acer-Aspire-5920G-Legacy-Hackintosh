import sys, os, re, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from vtcheck_lib import load
def metasize(binpath, cls, tag):
    f, s = load(binpath, tag)
    sym = '__ZN%d%s9MetaClassC2Ev' % (len(cls), cls)
    out = subprocess.run(['llvm-objdump', '-d', '--no-show-raw-insn', '--disassemble-symbols=' + sym, f], capture_output=True, text=True).stdout
    imms = re.findall(r'movl\s+\$0x([0-9a-f]+), 0xc\(%esp\)', out) or re.findall(r'movl\s+\$0x([0-9a-f]+), 12\(%esp\)', out)
    return [int(x, 16) for x in imms], len(out)
X = '/opt/build/work/audit/10.5.8/Extensions'; K = '/opt/build/work/audit/10.5.8/mach_kernel'
for b, c in ((X + '/IOHIDFamily.kext/Contents/MacOS/IOHIDFamily', 'IOHIKeyboard'), (X + '/IOHIDFamily.kext/Contents/MacOS/IOHIDFamily', 'IOHIPointing'),
             (X + '/IOHIDFamily.kext/Contents/MacOS/IOHIDFamily', 'IOHIDevice'), (K, 'IOService'), (K, 'IOPlatformDevice')):
    print('10.5.8', c, metasize(b, c, 'm'))

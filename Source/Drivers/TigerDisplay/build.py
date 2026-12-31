# build.py: src/TigerDisplay.c -> TigerDisplay.kext (i386 object file, as 10.4 links it). 10.4's kld knows no LC_VERSION_MIN_MACOSX: taken out.
import subprocess,struct,os,plistlib,shutil,hashlib
os.chdir(os.path.dirname(os.path.abspath(__file__)))
subprocess.check_call('clang -c -target i386-apple-macosx10.4 -Os -static -mkernel -ffreestanding -fno-builtin -fno-common -msoft-float -mno-sse -mno-mmx '
                      '-fno-asynchronous-unwind-tables -fno-stack-protector -Wall -Wextra -Werror -Wno-unused-parameter -Wno-missing-field-initializers -o t.o src/TigerDisplay.c'.split())
b=open('t.o','rb').read(); os.remove('t.o'); h=list(struct.unpack('<7I',b[:28])); o=28; keep=b''; n=0
for _ in range(h[4]):
    c,s=struct.unpack('<II',b[o:o+8])
    if c<0x24: keep+=b[o:o+s]; n+=1
    o+=s
end=28+h[5]; h[4]=n; h[5]=len(keep); b=struct.pack('<7I',*h)+keep+b'\0'*(end-28-len(keep))+b[end:]
shutil.rmtree('TigerDisplay.kext',True); os.makedirs('TigerDisplay.kext/Contents/MacOS')
p='TigerDisplay.kext/Contents/MacOS/TigerDisplay'; open(p,'wb').write(b); os.chmod(p,0o755)
I='local.acer.TigerDisplay'
plistlib.dump({'CFBundleDevelopmentRegion':'English','CFBundleExecutable':'TigerDisplay','CFBundleIdentifier':I,'CFBundleInfoDictionaryVersion':'6.0',
 'CFBundleName':'TigerDisplay','CFBundlePackageType':'KEXT','CFBundleShortVersionString':'1.1.0','CFBundleVersion':'1.1.0','CFBundleSignature':'????',
 'IOKitPersonalities':{'TigerDisplay':{'CFBundleIdentifier':I,'IOClass':'IOService','IOMatchCategory':'TigerDisplay','IOProviderClass':'IOResources','IOResourceMatch':'IOKit'}},
 'OSBundleLibraries':{'com.apple.kpi.bsd':'8.0.0','com.apple.kpi.iokit':'8.0.0','com.apple.kpi.libkern':'8.0.0'},'OSBundleRequired':'Root'},open('TigerDisplay.kext/Contents/Info.plist','wb'))
print(hashlib.md5(b).hexdigest(),len(b))

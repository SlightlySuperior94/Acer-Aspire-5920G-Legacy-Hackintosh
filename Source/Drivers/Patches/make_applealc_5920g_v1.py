#!/usr/bin/env python3
"""AppleALC 1.9.7 -> AppleALC-5920G.kext (x86_64 only), for ALC888S (10ec:0888 rev 0x100101, sub 1025:0121).
1. ALC888 AppleHDA patch 8b19d411->8808ec10 (route to AD1988 function group) MinKernel 13 -> 10.
2. ALC888 patch 8319d411->00000000 (range compare) min/max 15/15 -> 11/11 (Lion; per osxlatitude 10.7 guide; unverified binary).
3b. Layout 29 blobs: 0x17 group removed, MuteGPIO (VRef 80) Mic->0x19, LineIn->0x18. Fixed pins/always-on jacks carry misc=1.
3. HDAConfigDefault: only CodecID 0x10ec0888 LayoutID 29, with 5920G pins + Acer EAPD COEF.
Every byte change asserts the original value."""
import struct,plistlib,sys,os,shutil,hashlib
src_bin,src_plist,out=sys.argv[1:4]
d=bytearray(open(src_bin,'rb').read())
assert struct.unpack_from('<I',d,0)[0]==0xfeedfacf and struct.unpack_from('<I',d,12)[0]==11
def entry(off,find,repl,mn,mx):
    k,f,r,sz,cnt=struct.unpack_from('<5Q',d,off); a,b=struct.unpack_from('<2I',d,off+0x28)
    assert bytes(d[f:f+4]).hex()==find and bytes(d[r:r+4]).hex()==repl and sz==4 and cnt==2 and (a,b)==(mn,mx),(hex(off),a,b)
entry(0x1b6560,'8b19d411','8808ec10',13,0); struct.pack_into('<I',d,0x1b6560+0x28,10)
entry(0x1b6590,'8319d411','00000000',15,15); struct.pack_into('<2I',d,0x1b6590+0x28,11,11)
# 4. ALC888 layout 29 resources (zlib blobs, replaced in place, never larger than the original)
import zlib,sys as _s
_s.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from alc_blobs import parse,emit
def blob(ent,fn):
    p,ln,mn,mx,lay=struct.unpack_from('<QIIII',d,ent); assert lay==29
    x=zlib.decompress(bytes(d[p:p+ln])); y=fn(x); z=zlib.compress(y,9)
    assert len(z)<=ln,(len(z),ln)
    d[p:p+ln]=z+bytes(ln-len(z)); struct.pack_into('<I',d,ent+8,len(z))
    assert zlib.decompress(bytes(d[p:p+len(z)]))==y
def plat(x):      # path map 29: drop the 0x17 line-out group (pin unused on the 5920G)
    o=parse(x); pm=o['PathMaps'][0]; assert pm['PathMapID']==29 and len(pm['PathMap'])==5
    g=pm['PathMap'].pop(3); assert b'<integer>23</integer>' in emit(g)
    return emit(o)
def lay(x):       # VRef-80 hack on the right pins: Mic = 0x19 (internal), LineIn = 0x18 (pink jack); no LineOut
    A,B=b'<integer>1342242841</integer>',b'<integer>1342242840</integer>'
    assert x.count(A)==1 and x.count(B)==1 and x.find(b'<key>LineIn</key>')<x.find(A)<x.find(b'<key>Mic</key>')<x.find(B)
    x=x.replace(A,b'@A@').replace(B,A).replace(b'@A@',B)
    L=b'<string>LineOut</string>'; assert x.count(L)==1
    x=x.replace(L,b''); o=parse(x); r=o['PathMapRef'][0]
    assert r['Outputs']==['Headphone','IntSpeaker','SPDIFOut'] and r['Mic']['MuteGPIO']==0x50010019 and r['LineIn']['MuteGPIO']==0x50010018
    return x
blob(0x1a89c8,plat); blob(0x1a8ab8,lay)
os.makedirs(out+'/Contents/MacOS',exist_ok=True)
open(out+'/Contents/MacOS/AppleALC','wb').write(d)
p=plistlib.load(open(src_plist,'rb'))
pers=p['IOKitPersonalities']['as.vit9696.AppleALC']
old=[e for e in pers['HDAConfigDefault'] if e.get('CodecID')==0x10ec0888 and e.get('LayoutID')==29]
assert len(old)==1
def pin(nid,cfg): return [(nid<<20)|((0x71c+i)<<8)|((cfg>>(8*i))&0xff) for i in range(4)]
v=[]
v+=pin(0x14,0x00211060)+[0x01470c02]   # HP jack (BIOS 0x0221101F), EAPD
v+=pin(0x15,0x90130110)+[0x01570c02]   # internal speakers (BIOS 0x99130110), EAPD
v+=pin(0x17,0x411111f0)                # unused on 5920G
v+=pin(0x18,0x00811150)                # pink jack -> LineIn path (8-23-18)
v+=pin(0x19,0x90a30140)                # internal mic (BIOS 0x99a30941), path 9-22-19
v+=pin(0x1e,0x00451130)                # S/PDIF out (BIOS 0x02451120)
v+=[0x02050007,0x02043050]             # Linux ALC883_FIXUP_ACER_EAPD for 1025:0121: COEF7=0x3050
wake=[0x01470c02,0x01570c02,0x02050007,0x02043050]
ent={'AFGLowPowerState':old[0].get('AFGLowPowerState',b'\x03\x00\x00\x00'),'Codec':'ALC888S Acer Aspire 5920G (1025:0121)','CodecID':0x10ec0888,
     'ConfigData':b''.join(struct.pack('>I',x) for x in v),'FuncGroup':1,'LayoutID':29,
     'WakeConfigData':b''.join(struct.pack('>I',x) for x in wake),'WakeVerbReinit':True}
pers['HDAConfigDefault']=[ent]
p['CFBundleVersion']='1.9.7'   # 19 Nov: '1.9.7-5920G' is not a valid kext version: the kernel refused the kext (Mavericks log 17:21); p['CFBundleShortVersionString']='1.9.7'
plistlib.dump(p,open(out+'/Contents/Info.plist','wb'))
print('ok', hashlib.sha256(d).hexdigest()[:16], len(v),'verbs')

#!/usr/bin/env python3
"""AppleALC 1.9.7 -> AppleALC-5920G.kext (x86_64 only), for ALC888S (10ec:0888 rev 0x100101, sub 1025:0121).
1. ALC888 AppleHDA patch 8b19d411->8808ec10 (route to AD1988 function group) MinKernel 13 -> 10.
2. ALC888 patch 8319d411->00000000 (range compare) min/max 15/15 -> 11/11 (Lion; per osxlatitude 10.7 guide; unverified binary).
3b. Layout 29 blobs: 0x17 group removed, MuteGPIO (VRef 80) Mic->0x19, LineIn->0x18. Fixed pins/always-on jacks carry misc=1.
v2 (16 Dec, three-jack fix): BIOS pins (audio.txt): 0x18 = 0x02a19840 pink front Mic jack, 0x1A = 0x0281304f blue front
Line In jack. v1 sent the pink jack to LineIn and left the blue jack unused. v2 = the 2009 10.5.6 Acer5920GHDA layout that
ran on a 5920G: Mic group ADC 09-22-{19 internal, 18 pink jack} (jack sense switches), LineIn ADC 08-23-1A (blue jack);
pink jack VRef 80 by pin-control verb at init and wake.
v3 (23 Dec, muffled internal mic): layout 29 ran Apple's noise reduction on the raw mic signal and a nearly flat EQ after
it. The 5920G mic is quiet, so the noise reduction took consonants for noise. v3 = the order real Macs use: DspFunction0 =
EQ (+6 dB, high-pass 110 Hz, less 280 / 650 Hz, voice presence at 3.4 kHz and above), DspFunction1 = noise reduction, on
by default, own low noise profile, and the native "Use ambient noise reduction" switch published on every release.
The internal mic's pin default gets connection type 0: AppleHDA 10.8.5 looks up any type but 0 and 6 as 'ExtMic', which
layout 29 does not have, so with type 3 no mic processing ran there at all (10.9 and later only treat 1 and 0xB so).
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
    import copy                          # v2: Mic group gains the pink jack (0x18), LineIn group moves to the blue jack (0x1A)
    mic,lin=pm['PathMap'][0],pm['PathMap'][1]
    assert len(mic)==1 and mic[0][0][-1]['NodeID']==25 and mic[0][0][0]['NodeID']==9
    assert len(lin)==1 and lin[0][0][-1]['NodeID']==24 and lin[0][0][0]['NodeID']==8
    ext=copy.deepcopy(mic[0]); ext[0][-1]['NodeID']=24; mic.append(ext)
    lin[0][0][-1]['NodeID']=26
    return emit(o)
def lay(x):       # VRef-80 hack on the right pins: Mic = 0x19 (internal), LineIn = 0x18 (pink jack); no LineOut
    A,B=b'<integer>1342242841</integer>',b'<integer>1342242840</integer>'
    assert x.count(A)==1 and x.count(B)==1 and x.find(b'<key>LineIn</key>')<x.find(A)<x.find(b'<key>Mic</key>')<x.find(B)
    x=x.replace(A,b'@A@').replace(B,A).replace(b'@A@',B)
    L=b'<string>LineOut</string>'; assert x.count(L)==1
    x=x.replace(L,b''); o=parse(x); r=o['PathMapRef'][0]
    assert r['Outputs']==['Headphone','IntSpeaker','SPDIFOut'] and r['Mic']['MuteGPIO']==0x50010019 and r['LineIn']['MuteGPIO']==0x50010018
    return mic(x)
def fbits(v):     # AppleHDA layouts carry floats as the signed 32-bit integer with the same bits
    return struct.unpack('<i',struct.pack('<f',v))[0]
# (type, Hz, Q, dB): 1 = high-pass, 4 = peak, 6 = high shelf (DspFuncEQ::calculateCoefficientsForFilter, same in 10.8.5 to 10.15.7)
MIC_EQ=[(6,100.0,0.707,6.0),(1,110.0,0.707,0.0),(4,280.0,0.8,-4.0),(4,650.0,0.8,-2.0),(4,3400.0,0.7,5.0),(6,6500.0,0.707,3.0)]
MIC_NR_DEPTH=6.0  # dB, DspNoiseReduction parameter 4: higher = cuts more noise (Apple's own mic layouts: -5 to +0.9)
MIC_PROFILE=struct.pack('<129f',*[-86.0-8*(i//18) for i in range(129)])   # dB per band: a floor; louder noise is learned at every start.
# Goes with the +6 dB above (raise both together). 5 dB more starts faster but takes quiet speech for noise.
def mic(x):       # v3: only the Mic SignalProcessing changes, every other byte of the layout stays
    o=parse(x); m=o['PathMapRef'][0]['Mic']; sd=m['SignalProcessing']['SoftwareDSP']
    f0,f1=sd['DspFunction0'],sd['DspFunction1']
    assert sorted(sd)==['DspFunction0','DspFunction1'] and f0['FunctionInfo']=={'DspFuncInstance':0,'DspFuncName':'DspNoiseReduction','DspFuncProcessingIndex':0}
    assert f1['FunctionInfo']=={'DspFuncInstance':1,'DspFuncName':'DspEqualization32','DspFuncProcessingIndex':1} and f0['PatchbayInfo']=={}
    assert f0['ParameterInfo']=={'1':0,'2':0,'3':0,'4':-1111411312} and len(f1['ParameterInfo']['Filter'])==22
    em=lambda v: emit(v).replace(b'<dict></dict>',b'<dict/>')   # the layout's own spelling
    old=em(sd); assert x.count(old)==1
    eq=[{'2':ch,'3':b,'4':0,'5':t,'6':fbits(f),'7':fbits(q),'8':fbits(g)} for ch in (0,1) for b,(t,f,q,g) in enumerate(MIC_EQ)]
    new={'DspFunction0':{'FunctionInfo':{'DspFuncInstance':0,'DspFuncName':'DspEqualization32','DspFuncProcessingIndex':0},
                         'ParameterInfo':{'1':0,'Filter':eq},'PatchbayInfo':{}},
         'DspFunction1':{'FunctionInfo':{'DspFuncInstance':1,'DspFuncName':'DspNoiseReduction','DspFuncProcessingIndex':1},
                         'ParameterInfo':{'1':0,'2':1,'3':0,'4':fbits(MIC_NR_DEPTH),'5':MIC_PROFILE,'6':1},'PatchbayInfo':f1['PatchbayInfo']}}
    y=x.replace(old,em(new)); p=parse(y); assert p['PathMapRef'][0]['Mic']['SignalProcessing']['SoftwareDSP']==new
    p['PathMapRef'][0]['Mic']['SignalProcessing']['SoftwareDSP']=sd; assert p==o
    return y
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
v+=pin(0x18,0x01a19050)+[0x01870724]   # v2: pink front Mic jack (BIOS 0x02a19840), Mic group 9-22-18, VRef 80 + IN
v+=pin(0x1a,0x01811030)                # v2: blue front Line In jack (BIOS 0x0281304f), LineIn 8-23-1A
v+=pin(0x19,0x90a00140)                # internal mic (BIOS 0x99a30941; type 0, see v3), path 9-22-19
v+=pin(0x1e,0x00451130)                # S/PDIF out (BIOS 0x02451120)
v+=[0x02050007,0x02043050]             # Linux ALC883_FIXUP_ACER_EAPD for 1025:0121: COEF7=0x3050
wake=[0x01470c02,0x01570c02,0x02050007,0x02043050,0x01870724]
ent={'AFGLowPowerState':old[0].get('AFGLowPowerState',b'\x03\x00\x00\x00'),'Codec':'ALC888S Acer Aspire 5920G (1025:0121)','CodecID':0x10ec0888,
     'ConfigData':b''.join(struct.pack('>I',x) for x in v),'FuncGroup':1,'LayoutID':29,
     'WakeConfigData':b''.join(struct.pack('>I',x) for x in wake),'WakeVerbReinit':True}
pers['HDAConfigDefault']=[ent]
p['CFBundleVersion']='1.9.7'   # 19 Nov: '1.9.7-5920G' is not a valid kext version: the kernel refused the kext (Mavericks log 17:21); p['CFBundleShortVersionString']='1.9.7'
plistlib.dump(p,open(out+'/Contents/Info.plist','wb'))
print('ok', hashlib.sha256(d).hexdigest()[:16], len(v),'verbs')

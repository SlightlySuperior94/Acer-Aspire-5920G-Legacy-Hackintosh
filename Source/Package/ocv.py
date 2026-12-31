import plistlib,sys,os,subprocess,tempfile,collections
from concurrent.futures import ThreadPoolExecutor
top,ov=sys.argv[1:3]; L=[]
for r,dd,ff in os.walk(top):
    dd[:]=[x for x in dd if not x.endswith(('.kext','.app','.prefPane'))]; L+=[os.path.join(r,f) for f in ff if f.startswith('config') and f.endswith('.plist')]
T=tempfile.mkdtemp()
def one(a):
    i,p=a; c=plistlib.load(open(p,'rb')); c['PlatformInfo']['Generic'].pop('DeviceColors',None); c['UEFI']['AppleInput'].pop('SimpleTextInputEx',None)
    q='%s/%d.plist'%(T,i); plistlib.dump(c,open(q,'wb')); x=subprocess.run([ov,q],capture_output=True,text=True).stdout; os.remove(q)
    return p,[l for l in x.splitlines() if l and not l.startswith(('NOTE','Completed'))]
C=collections.Counter()
for p,l in ThreadPoolExecutor(8).map(one,enumerate(L)):
    if not l: C['ok']+=1
    for y in l: C[y]+=1
print(len(L),'configs'); [print(v,k) for k,v in C.most_common(20)]

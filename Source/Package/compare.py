import plistlib,sys,os,collections,glob
A,B=sys.argv[1:3]; d=collections.Counter(); ex={}
def walk(a,b,p,out):
    if type(a)!=type(b): out.append((p,a,b)); return
    if isinstance(a,dict):
        for k in sorted(set(a)|set(b)): walk(a.get(k),b.get(k),p+'/'+k,out)
    elif isinstance(a,list):
        if len(a)!=len(b): out.append((p+'#len',len(a),len(b))); return
        for i,(x,y) in enumerate(zip(a,b)):
            n=(x.get('BundlePath') or x.get('Path') or i) if isinstance(x,dict) else i; walk(x,y,'%s[%s]'%(p,n),out)
    elif a!=b: out.append((p,a,b))
n=0
for r,dd,ff in os.walk(B):
    dd[:]=[x for x in dd if not x.endswith(('.kext','.app','.prefPane'))]
    for f in ff:
        if f.startswith('config') and f.endswith('.plist'):
            q=os.path.join(r,f); o=[]; walk(plistlib.load(open(os.path.join(A,os.path.relpath(q,B)),'rb')),plistlib.load(open(q,'rb')),'',o); n+=1
            for p,a,b in o: d[p,str(a)[:40],str(b)[:40]]+=1
print(n,'configs')
for k,v in sorted(d.items()): print(v,k)

import struct,zlib,plistlib,re,sys
def parse(x):
    return plistlib.loads(b'<?xml version="1.0" encoding="UTF-8"?><plist version="1.0">'+x+b'</plist>')
def emit(o):
    if isinstance(o,bool): return b'<true/>' if o else b'<false/>'
    if isinstance(o,int): return b'<integer>%d</integer>'%o
    if isinstance(o,str): return b'<string>'+o.encode()+b'</string>'
    if isinstance(o,float): return b'<real>'+repr(o).encode()+b'</real>'
    if isinstance(o,bytes):
        import base64; return b'<data>'+base64.b64encode(o)+b'</data>'
    if isinstance(o,list): return b'<array>'+b''.join(emit(v) for v in o)+b'</array>'
    if isinstance(o,dict): return b'<dict>'+b''.join(b'<key>'+k.encode()+b'</key>'+emit(v) for k,v in o.items())+b'</dict>'
    raise TypeError(type(o))

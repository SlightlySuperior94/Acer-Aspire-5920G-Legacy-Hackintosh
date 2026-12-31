#!/usr/bin/env python3
"""adhocsign.py <bundle.app> <identifier>: ad-hoc code signature (what `codesign -s - --force --deep` makes) for a thin
x86_64 or arm64 app built on Linux without Apple's tools (r1529y, RC item 8).

  - Contents/_CodeSignature/CodeResources seals every file under Contents/ except the executable, Info.plist and
    PkgInfo (codesign's default rules / rules2), SHA-1 and SHA-256.
  - The executable gets LC_CODE_SIGNATURE and a superblob at the end of __LINKEDIT: a SHA-1 code directory (slot 0,
    the one 10.6 - 10.11.4 read), an empty requirement set, a SHA-256 code directory (alternate slot 0x1000, 10.11.5
    and later) and the empty CMS wrapper of an ad-hoc signature. Special slots: -1 Info.plist, -2 requirements,
    -3 CodeResources. Flags: adhoc. No entitlements, no team.
  - Any _MASReceipt folder in the bundle is removed.
The i386 build for 10.4 / 10.5 (legacy/AspireSMC.app) is not signed and never passes through here."""
import base64, hashlib, os, shutil, struct, sys

LC_SEGMENT_64, LC_CODE_SIGNATURE = 0x19, 0x1D
PAGE = 4096


def be32(*v):
    return struct.pack('>' + 'I' * len(v), *v)


def requirements():
    return be32(0xFADE0C01, 12, 0)                       # empty requirement set


def code_dir(code, ident, special, hfn, htype, text_off, text_size):
    """special: hashes for slots -1, -2, -3 (in that order)"""
    hs = len(hfn(b'').digest())
    n_code = (len(code) + PAGE - 1) // PAGE
    ident_b = ident.encode() + b'\0'
    hdr = 88                                             # version 0x20400 (exec segment fields)
    ident_off = hdr
    hash_off = ident_off + len(ident_b) + len(special) * hs
    length = hash_off + n_code * hs
    out = bytearray()
    out += be32(0xFADE0C02, length, 0x20400, 0x2, hash_off, ident_off, len(special), n_code, len(code))
    out += bytes([hs, htype, 0, 12])                     # hashSize, hashType, platform, log2(page size)
    out += be32(0, 0, 0, 0)                              # spare2, scatterOffset, teamOffset, spare3
    out += struct.pack('>Q', 0)                          # codeLimit64 (not used: under 4 GB)
    out += struct.pack('>QQQ', text_off, text_size, 1)   # execSegBase, execSegLimit, CS_EXECSEG_MAIN_BINARY
    assert len(out) == hdr
    out += ident_b
    for h in reversed(special):                          # slot -n first ... slot -1 just before slot 0
        out += h
    for i in range(n_code):
        out += hfn(code[i * PAGE:(i + 1) * PAGE]).digest()
    assert len(out) == length
    return bytes(out)


def superblob(blobs):
    count = len(blobs)
    off = 12 + 8 * count
    index, data = b'', b''
    for typ, b in blobs:
        index += be32(typ, off + len(data))
        data += b
    return be32(0xFADE0CC0, 12 + 8 * count + len(data), count) + index + data


def plist_files(contents, exe_rel):
    files = []
    for root, dirs, names in os.walk(contents):
        dirs.sort()
        for n in sorted(names):
            p = os.path.join(root, n)
            rel = os.path.relpath(p, contents).replace(os.sep, '/')
            if rel in ('Info.plist', 'PkgInfo', exe_rel) or rel.startswith('_CodeSignature/') or n == '.DS_Store':
                continue
            if '/' not in rel:
                sys.exit('adhocsign: %s directly in Contents/ would count as nested code; not handled' % rel)
            files.append(rel)
    return files


def esc(s):
    return s.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')


def code_resources(contents, exe_rel):
    f1, f2 = [], []
    for rel in plist_files(contents, exe_rel):
        d = open(os.path.join(contents, rel), 'rb').read()
        h1 = base64.b64encode(hashlib.sha1(d).digest()).decode()
        h2 = base64.b64encode(hashlib.sha256(d).digest()).decode()
        if rel.startswith('Resources/') or rel == 'version.plist':
            f1.append('\t\t<key>%s</key>\n\t\t<data>\n\t\t%s\n\t\t</data>\n' % (esc(rel), h1))
        f2.append('\t\t<key>%s</key>\n\t\t<dict>\n\t\t\t<key>hash</key>\n\t\t\t<data>\n\t\t\t%s\n\t\t\t</data>\n'
                  '\t\t\t<key>hash2</key>\n\t\t\t<data>\n\t\t\t%s\n\t\t\t</data>\n\t\t</dict>\n' % (esc(rel), h1, h2))
    rules = '''	<key>rules</key>
	<dict>
		<key>^Resources/</key>
		<true/>
		<key>^Resources/.*\\.lproj/</key>
		<dict>
			<key>optional</key>
			<true/>
			<key>weight</key>
			<real>1000</real>
		</dict>
		<key>^Resources/.*\\.lproj/locversion.plist$</key>
		<dict>
			<key>omit</key>
			<true/>
			<key>weight</key>
			<real>1100</real>
		</dict>
		<key>^Resources/Base\\.lproj/</key>
		<dict>
			<key>weight</key>
			<real>1010</real>
		</dict>
		<key>^version.plist$</key>
		<true/>
	</dict>
	<key>rules2</key>
	<dict>
		<key>.*\\.dSYM($|/)</key>
		<dict>
			<key>weight</key>
			<real>11</real>
		</dict>
		<key>^(.*/)?\\.DS_Store$</key>
		<dict>
			<key>omit</key>
			<true/>
			<key>weight</key>
			<real>2000</real>
		</dict>
		<key>^.*</key>
		<true/>
		<key>^.*\\.lproj/</key>
		<dict>
			<key>optional</key>
			<true/>
			<key>weight</key>
			<real>1000</real>
		</dict>
		<key>^.*\\.lproj/locversion.plist$</key>
		<dict>
			<key>omit</key>
			<true/>
			<key>weight</key>
			<real>1100</real>
		</dict>
		<key>^Base\\.lproj/</key>
		<dict>
			<key>weight</key>
			<real>1010</real>
		</dict>
		<key>^Info\\.plist$</key>
		<dict>
			<key>omit</key>
			<true/>
			<key>weight</key>
			<real>20</real>
		</dict>
		<key>^PkgInfo$</key>
		<dict>
			<key>omit</key>
			<true/>
			<key>weight</key>
			<real>20</real>
		</dict>
		<key>^embedded\\.provisionprofile$</key>
		<dict>
			<key>weight</key>
			<real>20</real>
		</dict>
		<key>^version\\.plist$</key>
		<dict>
			<key>weight</key>
			<real>20</real>
		</dict>
	</dict>
'''
    return ('<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" '
            '"http://www.apple.com/DTDs/PropertyList-1.0.dtd">\n<plist version="1.0">\n<dict>\n'
            '\t<key>files</key>\n\t<dict>\n' + ''.join(f1) + '\t</dict>\n'
            '\t<key>files2</key>\n\t<dict>\n' + ''.join(f2) + '\t</dict>\n' + rules + '</dict>\n</plist>\n').encode()


def sign_macho(path, ident, info_plist, resources):
    b = bytearray(open(path, 'rb').read())
    magic, cpu, sub, ftype, ncmds, size, flags, _ = struct.unpack_from('<IiiIIIII', b, 0)
    assert magic == 0xFEEDFACF, 'adhocsign: not a thin 64-bit Mach-O'
    off, link, text, first_sect = 32, None, None, None
    for _ in range(ncmds):
        cmd, cs = struct.unpack_from('<II', b, off)
        assert cmd != LC_CODE_SIGNATURE, 'adhocsign: already signed (build again from the linker output)'
        if cmd == LC_SEGMENT_64:
            seg = bytes(b[off + 8:off + 24]).rstrip(b'\0')
            vmaddr, vmsize, fileoff, filesize, _, _, nsects, _ = struct.unpack_from('<QQQQiiII', b, off + 24)
            if seg == b'__LINKEDIT':
                link = off
            if seg == b'__TEXT':
                text = (fileoff, filesize)
            for i in range(nsects):
                so = struct.unpack_from('<I', b, off + 72 + 80 * i + 48)[0]
                if so and (first_sect is None or so < first_sect):
                    first_sect = so
        off += cs
    assert link is not None and text is not None, 'adhocsign: no __LINKEDIT / __TEXT'
    assert off + 16 <= first_sect and not any(b[off:off + 16]), 'adhocsign: no room for LC_CODE_SIGNATURE'
    l_vmaddr, l_vmsize, l_off, l_size = struct.unpack_from('<QQQQ', b, link + 24)
    assert l_off + l_size == len(b), 'adhocsign: __LINKEDIT is not at the end of the file'
    code_limit = (len(b) + 15) & ~15
    b += b'\0' * (code_limit - len(b))
    req = requirements()
    n_code = (code_limit + PAGE - 1) // PAGE
    il = len(ident) + 1
    cd1_len = 88 + il + 3 * 20 + n_code * 20
    cd2_len = 88 + il + 3 * 32 + n_code * 32
    cms = be32(0xFADE0B01, 8)
    sb_len = 12 + 8 * 4 + cd1_len + len(req) + cd2_len + len(cms)
    data_size = (sb_len + 15) & ~15
    # the header first (it is in page 0, which is hashed)
    struct.pack_into('<II', b, off, LC_CODE_SIGNATURE, 16)
    struct.pack_into('<II', b, off + 8, code_limit, data_size)
    struct.pack_into('<II', b, 16, ncmds + 1, size + 16)
    new_size = code_limit + data_size - l_off
    struct.pack_into('<QQ', b, link + 24 + 8, max(l_vmsize, new_size), l_off)
    struct.pack_into('<Q', b, link + 24 + 24, new_size)
    code = bytes(b[:code_limit])
    s1 = [hashlib.sha1(x).digest() for x in (info_plist, req, resources)]
    s2 = [hashlib.sha256(x).digest() for x in (info_plist, req, resources)]
    cd1 = code_dir(code, ident, s1, hashlib.sha1, 1, text[0], text[1])
    cd2 = code_dir(code, ident, s2, hashlib.sha256, 2, text[0], text[1])
    assert len(cd1) == cd1_len and len(cd2) == cd2_len
    sb = superblob([(0, cd1), (2, req), (0x1000, cd2), (0x10000, cms)])
    assert len(sb) == sb_len
    b += sb + b'\0' * (data_size - sb_len)
    open(path, 'wb').write(b)
    return hashlib.sha256(cd2).hexdigest()[:40]


def main():
    app, ident = sys.argv[1], sys.argv[2]
    contents = os.path.join(app, 'Contents')
    shutil.rmtree(os.path.join(contents, '_MASReceipt'), ignore_errors=True)
    shutil.rmtree(os.path.join(contents, '_CodeSignature'), ignore_errors=True)
    info = open(os.path.join(contents, 'Info.plist'), 'rb').read()
    exe = None
    for line_key in info.split(b'<key>CFBundleExecutable</key>')[1:2]:
        exe = line_key.split(b'<string>')[1].split(b'</string>')[0].decode()
    assert exe, 'adhocsign: no CFBundleExecutable'
    exe_rel = 'MacOS/' + exe
    res = code_resources(contents, exe_rel)
    os.makedirs(os.path.join(contents, '_CodeSignature'))
    open(os.path.join(contents, '_CodeSignature', 'CodeResources'), 'wb').write(res)
    cdhash = sign_macho(os.path.join(contents, exe_rel), ident, info, res)
    print('signed ad-hoc: %s (%s), CDHash %s' % (app, ident, cdhash))


if __name__ == '__main__':
    main()

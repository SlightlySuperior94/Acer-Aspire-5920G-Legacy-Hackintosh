#!/usr/bin/python
# gltest.py: graphics tests for OS X 10.5 to 10.11 with the Python that comes with the system (2.5 to 2.7; no Xcode, no installs).
# Everything is drawn off the screen and read back, so a wrong pixel is a fact and not an impression.
#   gltest.py info               the renderers, versions, limits and extensions
#   gltest.py names              the names of the checks
#   gltest.py check <name>       one check:  CHECK <tab> name <tab> works|FAILS|not supported <tab> evidence
#   gltest.py bench <name>       one speed test:  BENCH <tab> name <tab> value <tab> unit
#   gltest.py load <seconds>     keeps the graphics chip busy, in short pieces so the screen stays usable
# GLT_SOFT=1 asks for Apple's software renderer (to compare). Run each check in a process of its own with a time limit.
import sys, os, time, struct
from ctypes import *

PY3 = sys.version_info[0] > 2
MAC = sys.platform == 'darwin'
FW = '/System/Library/Frameworks/'


def b(s):
    if PY3:
        return s.encode('latin-1')
    return s


def t(s):
    if s is None:
        return ''
    if PY3 and isinstance(s, bytes):
        return s.decode('latin-1')
    return s


class Unsupported(Exception):
    pass


class Wrong(Exception):
    pass


def lib(path, env=None):
    p = os.environ.get(env or '', path)
    try:
        return CDLL(p)
    except OSError:
        raise Unsupported('%s is not on this system' % os.path.basename(path))


# ---------------------------------------------------------------- OpenGL, with every argument type spelled out (64-bit safe)
T = {'i': c_int, 'u': c_uint, 'f': c_float, 'd': c_double, 'p': c_void_p, 's': c_char_p, 'z': c_long, 'b': c_ubyte, 'v': None}
SIG = '''
glGetString:s:u glGetStringi:s:uu glGetIntegerv:v:up glGetFloatv:v:up glGetError:u: glFinish:v: glFlush:v: glClear:v:u glClearColor:v:ffff
glClearDepth:v:d glClearStencil:v:i glViewport:v:iiii glMatrixMode:v:u glLoadIdentity:v: glOrtho:v:dddddd glBegin:v:u glEnd:v:
glVertex2f:v:ff glVertex3f:v:fff glColor4f:v:ffff glTexCoord2f:v:ff glEnable:v:u glDisable:v:u glBlendFunc:v:uu glDepthFunc:v:u
glStencilFunc:v:uiu glStencilOp:v:uuu glColorMask:v:bbbb glReadPixels:v:iiiiuup glPixelStorei:v:ui glGenTextures:v:ip glDeleteTextures:v:ip
glBindTexture:v:uu glTexImage2D:v:uiiiiiuup glTexSubImage2D:v:uiiiiiuup glTexParameteri:v:uui glTexEnvi:v:uui glCompressedTexImage2D:v:uiuiiiip
glGenBuffers:v:ip glBindBuffer:v:uu glBufferData:v:uzpu glMapBuffer:p:uu glUnmapBuffer:b:u glVertexPointer:v:iuip glColorPointer:v:iuip
glEnableClientState:v:u glDisableClientState:v:u glDrawElements:v:uiup glDrawArrays:v:uii glCreateShader:u:u glShaderSource:v:uipp
glCompileShader:v:u glGetShaderiv:v:uup glGetShaderInfoLog:v:uipp glCreateProgram:u: glAttachShader:v:uu glLinkProgram:v:u glGetProgramiv:v:uup
glGetProgramInfoLog:v:uipp glUseProgram:v:u glGetUniformLocation:i:us glUniform1f:v:if glUniform1i:v:ii glUniform4f:v:iffff glDrawBuffers:v:ip
glReadBuffer:v:u glGenQueries:v:ip glBeginQuery:v:uu glEndQuery:v:u glGetQueryObjectuiv:v:uup glActiveTexture:v:u
glGenFramebuffersEXT:v:ip glBindFramebufferEXT:v:uu glFramebufferTexture2DEXT:v:uuuui glCheckFramebufferStatusEXT:u:u glGenRenderbuffersEXT:v:ip
glBindRenderbufferEXT:v:uu glRenderbufferStorageEXT:v:uuii glFramebufferRenderbufferEXT:v:uuuu glGenerateMipmapEXT:v:u
glRenderbufferStorageMultisampleEXT:v:uiuii glBlitFramebufferEXT:v:iiiiiiiiuu
glGenVertexArrays:v:ip glBindVertexArray:v:u glVertexAttribPointer:v:uiubip glEnableVertexAttribArray:v:u glBindAttribLocation:v:uus
glGenFramebuffers:v:ip glBindFramebuffer:v:uu glFramebufferTexture2D:v:uuuui glCheckFramebufferStatus:u:u glDeleteProgram:v:u
'''


class GLfuncs(object):
    def __init__(self, dll):
        self._dll = dll
        self._sig = {}
        for w in SIG.split():
            n, r, a = w.split(':')
            self._sig[n] = (T[r], [T[c] for c in a])

    def __getattr__(self, n):
        try:
            f = getattr(self._dll, n)
        except AttributeError:
            raise Unsupported('this OpenGL has no %s' % n)
        f.restype, f.argtypes = self._sig[n]
        setattr(self, n, f)
        return f


# numbers from Apple's gl.h / glext.h / CGLTypes.h
COLOR_BUFFER_BIT, DEPTH_BUFFER_BIT, STENCIL_BUFFER_BIT = 0x4000, 0x100, 0x400
TRIANGLES, QUADS = 4, 7
RGBA, BGRA, RGBA8, UBYTE, UINT, USHORT, FLOAT = 0x1908, 0x80E1, 0x8058, 0x1401, 0x1405, 0x1403, 0x1406
REV8888 = 0x8367
TEX2D, TEXRECT = 0x0DE1, 0x84F5
NEAREST, LINEAR = 0x2600, 0x2601
FBO, RBO, COLOR0 = 0x8D40, 0x8D41, 0x8CE0
VERTEX_SHADER, FRAGMENT_SHADER, GEOMETRY_SHADER = 0x8B31, 0x8B30, 0x8DD9
SOFT_ID = 0x00020400


class Ctx(object):
    """an OpenGL context without a window, and a frame buffer of its own to draw in"""

    def __init__(self, w=64, h=64, core=False, internal=RGBA8, ftype=UBYTE, depth=False):
        self.dll = lib(FW + 'OpenGL.framework/OpenGL', 'GLT_OPENGL')
        self.gl = GLfuncs(self.dll)
        d = self.dll
        d.CGLErrorString.restype = c_char_p
        d.CGLChoosePixelFormat.argtypes = [c_void_p, c_void_p, c_void_p]
        d.CGLCreateContext.argtypes = [c_void_p, c_void_p, c_void_p]
        d.CGLSetCurrentContext.argtypes = [c_void_p]
        d.CGLGetParameter.argtypes = [c_void_p, c_int, c_void_p]
        at = [8, 24, 11, 8]
        if os.environ.get('GLT_SOFT') == '1':
            at += [70, SOFT_ID]
        else:
            at += [73, 72]                    # accelerated, and never the software renderer behind our back
        if core:
            at += [99, 0x3200]
        at += [0]
        self.pf, self.ctx, n = c_void_p(), c_void_p(), c_int()
        e = d.CGLChoosePixelFormat((c_int * len(at))(*at), byref(self.pf), byref(n))
        if e or not self.pf.value:
            what = 'accelerated '
            if os.environ.get('GLT_SOFT') == '1':
                what = 'software '
            if core:
                raise Unsupported('no %sOpenGL 3.2 renderer (%s)' % (what, t(d.CGLErrorString(e))))
            raise Wrong('no %sOpenGL renderer: %s' % (what, t(d.CGLErrorString(e))))
        e = d.CGLCreateContext(self.pf, None, byref(self.ctx))
        if e:
            raise Wrong('the OpenGL context could not be made: %s' % t(d.CGLErrorString(e)))
        d.CGLSetCurrentContext(self.ctx)
        self.w, self.h, self.core = w, h, core
        g = self.gl
        s = ''
        if core:
            g.glGenFramebuffersEXT, g.glBindFramebufferEXT = g.glGenFramebuffers, g.glBindFramebuffer
            g.glFramebufferTexture2DEXT, g.glCheckFramebufferStatusEXT = g.glFramebufferTexture2D, g.glCheckFramebufferStatus
        else:
            s = t(g.glGetString(0x1F03))
        self.ext = s.split()
        if not core and not self.has('GL_EXT_framebuffer_object'):
            raise Unsupported('no GL_EXT_framebuffer_object')
        g.glPixelStorei(0x0D05, 1)
        g.glPixelStorei(0x0CF5, 1)
        self.tex = self.texture(w, h, None, internal=internal, typ=ftype)
        self.fbo = self.gen(g.glGenFramebuffersEXT)
        g.glBindFramebufferEXT(FBO, self.fbo)
        g.glFramebufferTexture2DEXT(FBO, COLOR0, TEX2D, self.tex, 0)
        if depth:
            r = self.gen(g.glGenRenderbuffersEXT)
            g.glBindRenderbufferEXT(RBO, r)
            g.glRenderbufferStorageEXT(RBO, 0x88F0, w, h)        # depth 24, stencil 8
            g.glFramebufferRenderbufferEXT(FBO, 0x8D00, RBO, r)
            g.glFramebufferRenderbufferEXT(FBO, 0x8D20, RBO, r)
        self.complete()
        g.glBindTexture(TEX2D, 0)
        g.glViewport(0, 0, w, h)
        if not core:
            g.glMatrixMode(0x1701)
            g.glLoadIdentity()
            g.glOrtho(0, w, 0, h, -1, 1)
            g.glMatrixMode(0x1700)
            g.glLoadIdentity()
            g.glDisable(0x0BD0)                                  # no dithering
        self.err('setting up')

    def has(self, e):
        return e in self.ext

    def need(self, *names):
        for e in names:
            if self.has(e):
                return e
        raise Unsupported('no ' + ' / '.join(names))

    def gen(self, f):
        v = c_uint()
        f(1, byref(v))
        return v.value

    def geti(self, what, n=1):
        a = (c_int * 16)()
        self.gl.glGetIntegerv(what, a)
        if n == 1:
            return a[0]
        return list(a[:n])

    def complete(self):
        s = self.gl.glCheckFramebufferStatusEXT(FBO)
        if s != 0x8CD5:
            raise Unsupported('the frame buffer is not complete (0x%x)' % s)

    def err(self, where):
        e = self.gl.glGetError()
        if e:
            raise Wrong('OpenGL error 0x%x after %s' % (e, where))

    def texture(self, w, h, data, target=TEX2D, internal=RGBA8, fmt=RGBA, typ=UBYTE, filt=NEAREST):
        g = self.gl
        n = self.gen(g.glGenTextures)
        g.glBindTexture(target, n)
        for p in (0x2801, 0x2800):
            g.glTexParameteri(target, p, filt)
        for p in (0x2802, 0x2803):
            g.glTexParameteri(target, p, 0x812F)
        g.glTexImage2D(target, 0, internal, w, h, 0, fmt, typ, data)
        self.err('making a %d x %d texture' % (w, h))
        return n

    def clear(self, r, g, bl, a=1.0, bits=COLOR_BUFFER_BIT):
        self.gl.glClearColor(r, g, bl, a)
        self.gl.glClear(bits)

    def quad(self, x0, y0, x1, y1, col=None, z=0.0, tc=None, cols=None):
        g = self.gl
        if col:
            g.glColor4f(*col)
        u = tc or (0.0, 0.0, 1.0, 1.0)
        g.glBegin(QUADS)
        i = 0
        for x, y, s, q in ((x0, y0, u[0], u[1]), (x1, y0, u[2], u[1]), (x1, y1, u[2], u[3]), (x0, y1, u[0], u[3])):
            if cols:
                g.glColor4f(*cols[i])
            g.glTexCoord2f(s, q)
            g.glVertex3f(x, y, z)
            i += 1
        g.glEnd()

    def read(self, x=0, y=0, w=None, h=None, typ=UBYTE):
        w, h = w or self.w, h or self.h
        size = 4
        if typ == FLOAT:
            size = 16
        buf = create_string_buffer(w * h * size)
        self.gl.glReadPixels(x, y, w, h, RGBA, typ, buf)
        self.err('reading back')
        return buf.raw

    def px(self, x, y):
        return struct.unpack('4B', self.read(x, y, 1, 1))

    def want(self, x, y, rgba, tol=2, what=''):
        got = self.px(x, y)
        for i in range(len(rgba)):
            if abs(got[i] - rgba[i]) > tol:
                raise Wrong('%spixel %d,%d is %s, should be %s' % (what and what + ': ', x, y, got[:len(rgba)], tuple(rgba)))
        return got

    def shader(self, parts, attribs=()):
        g = self.gl
        prog = g.glCreateProgram()
        for kind, src in parts:
            s = g.glCreateShader(kind)
            p = c_char_p(b(src))
            g.glShaderSource(s, 1, byref(p), None)
            g.glCompileShader(s)
            ok = c_int()
            g.glGetShaderiv(s, 0x8B81, byref(ok))
            if not ok.value:
                log = create_string_buffer(2000)
                g.glGetShaderInfoLog(s, 2000, None, log)
                raise Wrong('a shader did not compile: ' + ' '.join(t(log.value).split())[:300])
            g.glAttachShader(prog, s)
        for i in range(len(attribs)):
            g.glBindAttribLocation(prog, i, b(attribs[i]))
        g.glLinkProgram(prog)
        ok = c_int()
        g.glGetProgramiv(prog, 0x8B82, byref(ok))
        if not ok.value:
            log = create_string_buffer(2000)
            g.glGetProgramInfoLog(prog, 2000, None, log)
            raise Wrong('a shader did not link: ' + ' '.join(t(log.value).split())[:300])
        g.glUseProgram(prog)
        self.err('starting a shader')
        return prog

    def uni(self, prog, name):
        return self.gl.glGetUniformLocation(prog, b(name))


def pattern(w, h, seed=0):
    r = []
    for y in range(h):
        for x in range(w):
            r.append(struct.pack('4B', (x * 7 + seed) & 255, (y * 5 + 3 * seed) & 255, (x * y + seed) & 255, 255))
    return b('').join(r)


def bad_pixels(got, want, tol=0):
    if got == want:
        return 0
    n = 0
    a, c = struct.unpack('%dB' % len(got), got), struct.unpack('%dB' % len(want), want)
    for i in range(0, len(a), 4):
        for k in range(4):
            if abs(a[i + k] - c[i + k]) > tol:
                n += 1
                break
    return n


def same(c, want, tol=0):
    n = bad_pixels(c.read(), want, tol)
    if n:
        raise Wrong('%d of %d pixels are wrong' % (n, len(want) // 4))
    return 'all %d pixels right' % (len(want) // 4)


# ---------------------------------------------------------------- the checks: each returns its evidence, or raises
def ck_clear():
    "filling the screen with one colour"
    c = Ctx()
    c.clear(64 / 255.0, 128 / 255.0, 191 / 255.0)
    return same(c, struct.pack('4B', 64, 128, 191, 255) * (64 * 64), 1)


def ck_shapes():
    "drawing shapes in the right place"
    c = Ctx()
    c.clear(0, 0, 0)
    c.quad(0, 0, 32, 64, (1, 0, 0, 1))
    c.want(31, 10, (255, 0, 0, 255))
    c.want(32, 10, (0, 0, 0, 255))
    return 'the edge is on the right pixel'


def ck_gradient():
    "smooth colour changes"
    c = Ctx()
    k, w = (0, 0, 0, 1), (1, 1, 1, 1)
    c.quad(0, 0, 64, 64, cols=(k, w, w, k))
    worst = 0
    for x in range(0, 64, 7):
        worst = max(worst, abs(c.px(x, 30)[0] - int(round((x + 0.5) / 64 * 255))))
    if worst > 2:
        raise Wrong('a grey step is off by %d of 255' % worst)
    return 'largest error %d of 255' % worst


def ck_blend():
    "see-through drawing (menus, shadows)"
    c = Ctx()
    c.clear(0, 0, 1)
    c.gl.glEnable(0x0BE2)
    c.gl.glBlendFunc(0x0302, 0x0303)
    c.quad(0, 0, 64, 64, (1, 0, 0, 0.5))
    return 'got %s' % (c.want(9, 9, (128, 0, 127), 3)[:3],)


def ck_depth():
    "3D depth (games)"
    c = Ctx(depth=True)
    c.gl.glEnable(0x0B71)
    c.gl.glDepthFunc(0x0201)
    c.gl.glClearDepth(1.0)
    c.clear(0, 0, 0, 1, COLOR_BUFFER_BIT | DEPTH_BUFFER_BIT)
    c.quad(0, 0, 64, 64, (0, 1, 0, 1), 0.5)
    c.quad(0, 0, 32, 64, (1, 0, 0, 1), -0.5)
    c.want(40, 9, (0, 255, 0))
    c.want(9, 9, (0, 255, 0))
    return 'the nearer shape hides the farther one'


def ck_stencil():
    "masks (stencil buffer)"
    c = Ctx(depth=True)
    g = c.gl
    g.glClearStencil(0)
    c.clear(0, 0, 0, 1, COLOR_BUFFER_BIT | STENCIL_BUFFER_BIT)
    g.glEnable(0x0B90)
    g.glStencilFunc(0x0207, 1, 255)
    g.glStencilOp(0x1E01, 0x1E01, 0x1E01)
    c.quad(0, 0, 32, 64, (0, 0, 0, 1))
    g.glStencilFunc(0x0202, 1, 255)
    g.glStencilOp(0x1E00, 0x1E00, 0x1E00)
    c.quad(0, 0, 64, 64, (1, 1, 1, 1))
    c.want(9, 9, (255, 255, 255))
    c.want(40, 9, (0, 0, 0))
    return 'drawn only inside the mask'


def textured(target=TEX2D, **kw):
    w, h = kw.pop('w', 64), kw.pop('h', 64)
    c = Ctx(w, h)
    if kw.get('ext'):
        c.need(*kw.pop('ext'))
    p = pattern(w, h)
    c.texture(w, h, p, target, **kw)
    c.gl.glEnable(target)
    c.gl.glTexEnvi(0x2300, 0x2200, 0x1E01)
    tc = None
    if target == TEXRECT:
        tc = (0, 0, w, h)
    c.quad(0, 0, w, h, tc=tc)
    want = p
    if kw.get('fmt') == BGRA:                  # the bytes were read as blue, green, red
        a = bytearray_(p)
        a[0::4], a[2::4] = a[2::4], a[0::4]
        want = ''.join(a)
        if PY3:
            want = b(want)
    return same(c, want)


def bytearray_(s):
    if PY3:
        return [chr(x) for x in s]
    return list(s)


def ck_texture():
    "pictures (textures)"
    return textured()


def ck_texture_bgra():
    "pictures in OS X's own pixel order"
    return textured(fmt=BGRA, typ=REV8888)


def ck_texture_npot():
    "pictures of odd sizes"
    return textured(w=61, h=37, ext=('GL_ARB_texture_non_power_of_two',))


def ck_texture_rect():
    "window pictures (rectangle textures, used by the desktop)"
    return textured(TEXRECT, w=61, h=37, ext=('GL_ARB_texture_rectangle', 'GL_EXT_texture_rectangle'))


def ck_mipmap():
    "shrinking pictures (mipmaps)"
    c = Ctx()
    k, w = struct.pack('4B', 0, 0, 0, 255), struct.pack('4B', 255, 255, 255, 255)
    c.texture(64, 64, ((k + w) * 32 + (w + k) * 32) * 32)
    c.gl.glTexParameteri(TEX2D, 0x2801, 0x2701)
    c.gl.glGenerateMipmapEXT(TEX2D)
    c.gl.glEnable(TEX2D)
    c.gl.glTexEnvi(0x2300, 0x2200, 0x1E01)
    c.quad(0, 0, 8, 8)
    return 'got %s for grey' % (c.want(4, 4, (127, 127, 127), 4)[:3],)


def ck_texture_s3tc():
    "packed pictures (S3TC, most games)"
    c = Ctx()
    c.need('GL_EXT_texture_compression_s3tc')
    g = c.gl
    blk = struct.pack('<HHI', 0xF800, 0x07E0, 0x00005555) * 4         # each block: two rows of green, two of red
    n = c.gen(g.glGenTextures)
    g.glBindTexture(TEX2D, n)
    g.glTexParameteri(TEX2D, 0x2801, NEAREST)
    g.glTexParameteri(TEX2D, 0x2800, NEAREST)
    g.glCompressedTexImage2D(TEX2D, 0, 0x83F0, 8, 8, 0, 32, blk)
    c.err('loading a packed picture')
    g.glEnable(TEX2D)
    g.glTexEnvi(0x2300, 0x2200, 0x1E01)
    c.quad(0, 0, 64, 64)
    c.want(3, 3, (0, 255, 0), 4)
    c.want(3, 28, (255, 0, 0), 4)
    return 'red and green rows where they belong'


def ck_texture_video():
    "video pictures (YCbCr 422 textures)"
    c = Ctx()
    c.need('GL_APPLE_ycbcr_422')
    c.texture(64, 64, struct.pack('4B', 128, 126, 128, 126) * (32 * 64), TEXRECT, 0x1907, 0x85B9, 0x85BB)
    c.gl.glEnable(TEXRECT)
    c.gl.glTexEnvi(0x2300, 0x2200, 0x1E01)
    c.quad(0, 0, 64, 64, tc=(0, 0, 64, 64))
    got = c.px(9, 9)
    if max(got[:3]) - min(got[:3]) > 8 or not 100 < got[0] < 156:
        raise Wrong('mid grey came out as %s' % (got[:3],))
    return 'mid grey came out as %s' % (got[:3],)


def ck_texture_big():
    "very large pictures"
    c = Ctx()
    m = c.geti(0x0D33)
    n = min(m, 4096)
    c.texture(n, n, None)
    c.gl.glTexSubImage2D(TEX2D, 0, n - 64, n - 64, 64, 64, RGBA, UBYTE, pattern(64, 64))
    c.err('filling a %d texture' % n)
    c.gl.glEnable(TEX2D)
    c.gl.glTexEnvi(0x2300, 0x2200, 0x1E01)
    s = (n - 64.0) / n
    c.quad(0, 0, 64, 64, tc=(s, s, 1, 1))
    return '%d x %d (limit %d), %s' % (n, n, m, same(c, pattern(64, 64)))


VS = 'void main() { gl_Position = ftransform(); gl_TexCoord[0] = gl_MultiTexCoord0; }'


def ck_shader():
    "shaders (GLSL)"
    c = Ctx()
    p = c.shader([(VERTEX_SHADER, VS), (FRAGMENT_SHADER, 'uniform float k; void main() { float x = gl_TexCoord[0].x;'
                  'gl_FragColor = vec4(pow(x, 2.0), 0.5 + 0.5 * sin(6.2831853 * x), sqrt(x) * k, 1.0); }')])
    c.gl.glUniform1f(c.uni(p, 'k'), 0.5)
    c.quad(0, 0, 64, 64)
    import math
    worst = 0
    for x in range(2, 64, 6):
        v, q = (x + 0.5) / 64, c.px(x, 20)
        for got, w in zip(q, (v * v, 0.5 + 0.5 * math.sin(6.2831853 * v), math.sqrt(v) * 0.5)):
            worst = max(worst, abs(got - w * 255))
    if worst > 3:
        raise Wrong('the maths is off by %d of 255' % worst)
    return 'pow, sin and sqrt are right (largest error %d of 255)' % worst


def ck_shader_loop():
    "shaders with loops, branches and pictures"
    c = Ctx()
    c.texture(64, 64, pattern(64, 64))
    p = c.shader([(VERTEX_SHADER, VS), (FRAGMENT_SHADER, 'uniform sampler2D s; void main() { float a = 0.0;'
                  'for (int i = 0; i < 16; i++) { if (i > 7) a += 1.0 / 16.0; else a += 1.0 / 32.0; }'
                  'vec4 q = texture2D(s, gl_TexCoord[0].xy); gl_FragColor = vec4(q.rg, a, 1.0); }')])
    c.gl.glUniform1i(c.uni(p, 's'), 0)
    c.quad(0, 0, 64, 64)
    c.want(10, 20, (70, 100, 191), 2)
    return 'got %s' % (c.px(10, 20)[:3],)


def ck_float():
    "high-range colour (float buffers)"
    c = Ctx(internal=0x881A, ftype=FLOAT)
    c.need('GL_ARB_texture_float', 'GL_APPLE_float_pixels', 'GL_ATI_texture_float')
    c.shader([(VERTEX_SHADER, VS), (FRAGMENT_SHADER, 'void main() { gl_FragColor = vec4(2.5, -1.25, 0.1, 1.0); }')])
    c.quad(0, 0, 64, 64)
    v = struct.unpack('4f', c.read(5, 5, 1, 1, FLOAT))
    if abs(v[0] - 2.5) > .01 or abs(v[1] + 1.25) > .01:
        raise Wrong('2.5 and -1.25 came back as %.3f and %.3f' % v[:2])
    return '2.5 and -1.25 came back as %.2f and %.2f' % v[:2]


def ck_buffers():
    "models kept on the graphics chip (VBO)"
    c = Ctx()
    g = c.gl
    c.clear(0, 0, 0)
    vb, ib = c.gen(g.glGenBuffers), c.gen(g.glGenBuffers)
    d = struct.pack('8f', 0, 0, 32, 0, 32, 64, 0, 64)
    x = struct.pack('6H', 0, 1, 2, 0, 2, 3)
    g.glBindBuffer(0x8892, vb)
    g.glBufferData(0x8892, len(d), d, 0x88E4)
    g.glBindBuffer(0x8893, ib)
    g.glBufferData(0x8893, len(x), x, 0x88E4)
    g.glEnableClientState(0x8074)
    g.glVertexPointer(2, FLOAT, 0, None)
    g.glColor4f(0, 1, 0, 1)
    g.glDrawElements(TRIANGLES, 6, USHORT, None)
    c.err('drawing from a buffer')
    c.want(9, 50, (0, 255, 0))
    c.want(40, 50, (0, 0, 0))
    return 'drawn from the buffers'


def ck_readback():
    "reading pictures back through a buffer (PBO)"
    c = Ctx()
    c.need('GL_ARB_pixel_buffer_object', 'GL_EXT_pixel_buffer_object')
    g = c.gl
    c.clear(1, 0, 1)
    n = c.gen(g.glGenBuffers)
    g.glBindBuffer(0x88EB, n)
    g.glBufferData(0x88EB, 64 * 64 * 4, None, 0x88E1)
    g.glReadPixels(0, 0, 64, 64, RGBA, UBYTE, None)
    p = g.glMapBuffer(0x88EB, 0x88B8)
    if not p:
        raise Wrong('the buffer could not be opened')
    s = string_at(p, 64 * 64 * 4)
    g.glUnmapBuffer(0x88EB)
    k = bad_pixels(s, struct.pack('4B', 255, 0, 255, 255) * 4096, 1)
    if k:
        raise Wrong('%d of 4096 pixels are wrong' % k)
    return 'all 4096 pixels right'


def ck_antialias():
    "smooth edges (multisampling)"
    c = Ctx()
    c.need('GL_EXT_framebuffer_multisample')
    c.need('GL_EXT_framebuffer_blit')
    g = c.gl
    m = c.geti(0x8D57)
    f, r = c.gen(g.glGenFramebuffersEXT), c.gen(g.glGenRenderbuffersEXT)
    g.glBindFramebufferEXT(FBO, f)
    g.glBindRenderbufferEXT(RBO, r)
    g.glRenderbufferStorageMultisampleEXT(RBO, min(4, m), RGBA8, 64, 64)
    g.glFramebufferRenderbufferEXT(FBO, COLOR0, RBO, r)
    c.complete()
    c.clear(0, 0, 0)
    g.glColor4f(1, 1, 1, 1)
    g.glBegin(TRIANGLES)
    g.glVertex2f(0, 0)
    g.glVertex2f(64, 0)
    g.glVertex2f(0, 61)
    g.glEnd()
    g.glBindFramebufferEXT(0x8CA8, f)
    g.glBindFramebufferEXT(0x8CA9, c.fbo)
    g.glBlitFramebufferEXT(0, 0, 64, 64, 0, 0, 64, 64, COLOR_BUFFER_BIT, NEAREST)
    g.glBindFramebufferEXT(FBO, c.fbo)
    d = struct.unpack('16384B', c.read())
    grey = len([1 for i in range(0, 16384, 4) if 20 < d[i] < 235])
    if not grey:
        raise Wrong('the edge has no in-between pixels')
    return '%d in-between pixels on a slanted edge, up to %d samples' % (grey, m)


def ck_two_targets():
    "drawing into two pictures at once (MRT)"
    c = Ctx()
    g = c.gl
    k = c.texture(64, 64, None)
    g.glFramebufferTexture2DEXT(FBO, COLOR0 + 1, TEX2D, k, 0)
    c.complete()
    g.glDrawBuffers(2, (c_uint * 2)(COLOR0, COLOR0 + 1))
    c.shader([(VERTEX_SHADER, VS), (FRAGMENT_SHADER, 'void main() { gl_FragData[0] = vec4(1,0,0,1); gl_FragData[1] = vec4(0,0,1,1); }')])
    c.quad(0, 0, 64, 64)
    c.want(5, 5, (255, 0, 0), 1, 'first')
    g.glReadBuffer(COLOR0 + 1)
    c.want(5, 5, (0, 0, 255), 1, 'second')
    return 'both right'


def ck_query():
    "counting visible pixels (occlusion query)"
    c = Ctx()
    g = c.gl
    q, n = c.gen(g.glGenQueries), c_uint()
    g.glBeginQuery(0x8914, q)
    c.quad(0, 0, 10, 10, (1, 1, 1, 1))
    g.glEndQuery(0x8914)
    g.glGetQueryObjectuiv(q, 0x8866, byref(n))
    if n.value != 100:
        raise Wrong('counted %d, should be 100' % n.value)
    return 'counted 100 of 100'


def ck_core32():
    "OpenGL 3.2 with a geometry shader (10.7 and later)"
    c = Ctx(core=True)
    g = c.gl
    c.clear(0, 0, 0)
    c.shader([(VERTEX_SHADER, '#version 150\nin vec2 p; void main() { gl_Position = vec4(p, 0.0, 1.0); }'),
              (GEOMETRY_SHADER, '#version 150\nlayout(triangles) in; layout(triangle_strip, max_vertices = 3) out;'
               'void main() { for (int i = 0; i < 3; i++) { gl_Position = gl_in[i].gl_Position * vec4(0.5, 0.5, 1.0, 1.0); EmitVertex(); } EndPrimitive(); }'),
              (FRAGMENT_SHADER, '#version 150\nout vec4 o; void main() { o = vec4(0.0, 1.0, 1.0, 1.0); }')], ('p',))
    g.glBindVertexArray(c.gen(g.glGenVertexArrays))
    g.glBindBuffer(0x8892, c.gen(g.glGenBuffers))
    d = struct.pack('6f', -1, -1, 3, -1, -1, 3)
    g.glBufferData(0x8892, len(d), d, 0x88E4)
    g.glEnableVertexAttribArray(0)
    g.glVertexAttribPointer(0, 2, FLOAT, 0, 0, None)
    g.glDrawArrays(TRIANGLES, 0, 3)
    c.err('drawing')
    c.want(20, 20, (0, 255, 255))
    c.want(5, 5, (0, 0, 0))
    return 'version %s, drawn right' % t(g.glGetString(0x1F02))


def ck_vram():
    "graphics memory (fills it, then checks every picture)"
    c = Ctx()
    g = c.gl
    mb = max([r.get('mb', 0) for r in renderers(c.dll)] + [64])
    n = min(int(mb * 1.2) // 4, 160)
    ids = []
    for i in range(n):
        ids.append(c.texture(1024, 1024, struct.pack('4B', i & 255, 255 - i & 255, i * 3 & 255, 255) * (1024 * 1024)))
    g.glEnable(TEX2D)
    g.glTexEnvi(0x2300, 0x2200, 0x1E01)
    bad = 0
    for k in range(2):
        for i in range(n):
            g.glBindTexture(TEX2D, ids[i])
            c.quad(0, 0, 64, 64)
            if c.read(k * 31, k * 17, 8, 8) != struct.pack('4B', i & 255, 255 - i & 255, i * 3 & 255, 255) * 64:
                bad += 1
    c.err('drawing all pictures')
    if bad:
        raise Wrong('%d of %d pictures came back wrong' % (bad, 2 * n))
    return '%d MB of pictures on a chip with %d MB, all right' % (n * 4, mb)


# ---------------------------------------------------------------- the rest of OS X's graphics
class CF(object):
    def __init__(self):
        c = self.c = lib(FW + 'CoreFoundation.framework/CoreFoundation')
        for n, r, a in (('CFStringCreateWithCString', c_void_p, [c_void_p, c_char_p, c_uint]), ('CFNumberCreate', c_void_p, [c_void_p, c_long, c_void_p]),
                        ('CFDataCreate', c_void_p, [c_void_p, c_char_p, c_long]), ('CFRelease', None, [c_void_p]),
                        ('CFDictionaryCreateMutable', c_void_p, [c_void_p, c_long, c_void_p, c_void_p]),
                        ('CFDictionarySetValue', None, [c_void_p, c_void_p, c_void_p])):
            f = getattr(c, n)
            f.restype, f.argtypes = r, a

    def num(self, v):
        return self.c.CFNumberCreate(None, 3, byref(c_int(v)))

    def data(self, s):
        return self.c.CFDataCreate(None, s, len(s))

    def dic(self, pairs):
        k, v = c_byte.in_dll(self.c, 'kCFTypeDictionaryKeyCallBacks'), c_byte.in_dll(self.c, 'kCFTypeDictionaryValueCallBacks')
        d = self.c.CFDictionaryCreateMutable(None, 0, addressof(k), addressof(v))
        for a, q in pairs:
            self.c.CFDictionarySetValue(d, a, q)
        return d


def ptr(dll, name):
    return c_void_p.in_dll(dll, name).value


def ck_quartz():
    "Quartz Extreme (the desktop drawn by the graphics chip)"
    a = lib(FW + 'ApplicationServices.framework/ApplicationServices')
    a.CGMainDisplayID.restype = c_uint
    a.CGDisplayUsesOpenGLAcceleration.argtypes = [c_uint]
    d = a.CGMainDisplayID()
    w, h = a.CGDisplayPixelsWide(d), a.CGDisplayPixelsHigh(d)
    if not a.CGDisplayUsesOpenGLAcceleration(d) & 0xff:
        raise Wrong('the desktop is drawn by the processor (%d x %d)' % (w, h))
    return 'the graphics chip draws the desktop (%d x %d)' % (w, h)


def ck_iosurface():
    "pictures shared between apps (IOSurface, 10.6 and later)"
    c = Ctx()
    s = lib(FW + 'IOSurface.framework/IOSurface')
    try:
        f = c.dll.CGLTexImageIOSurface2D
    except AttributeError:
        raise Unsupported('no CGLTexImageIOSurface2D')
    f.argtypes = [c_void_p, c_uint, c_uint, c_int, c_int, c_uint, c_uint, c_void_p, c_uint]
    cf = CF()
    s.IOSurfaceCreate.restype = s.IOSurfaceGetBaseAddress.restype = c_void_p
    s.IOSurfaceGetBytesPerRow.restype = c_size_t
    for n in ('IOSurfaceCreate', 'IOSurfaceGetBaseAddress', 'IOSurfaceGetBytesPerRow'):
        getattr(s, n).argtypes = [c_void_p]
    for n in ('IOSurfaceLock', 'IOSurfaceUnlock'):
        getattr(s, n).argtypes = [c_void_p, c_uint, c_void_p]
    io = s.IOSurfaceCreate(cf.dic([(ptr(s, 'kIOSurfaceWidth'), cf.num(64)), (ptr(s, 'kIOSurfaceHeight'), cf.num(64)),
                                   (ptr(s, 'kIOSurfaceBytesPerElement'), cf.num(4)), (ptr(s, 'kIOSurfacePixelFormat'), cf.num(0x42475241))]))
    if not io:
        raise Wrong('the shared picture could not be made')
    s.IOSurfaceLock(io, 0, None)
    memmove(s.IOSurfaceGetBaseAddress(io), struct.pack('4B', 255, 128, 0, 255) * (s.IOSurfaceGetBytesPerRow(io) // 4 * 64), s.IOSurfaceGetBytesPerRow(io) * 64)
    s.IOSurfaceUnlock(io, 0, None)
    n = c.gen(c.gl.glGenTextures)
    c.gl.glBindTexture(TEXRECT, n)
    e = f(c.ctx, TEXRECT, RGBA, 64, 64, BGRA, REV8888, io, 0)
    if e:
        raise Wrong('the graphics driver refused it: %s' % t(c.dll.CGLErrorString(e)))
    c.gl.glTexParameteri(TEXRECT, 0x2801, NEAREST)
    c.gl.glTexParameteri(TEXRECT, 0x2800, NEAREST)
    c.gl.glEnable(TEXRECT)
    c.gl.glTexEnvi(0x2300, 0x2200, 0x1E01)
    c.quad(0, 0, 64, 64, tc=(0, 0, 64, 64))
    c.want(9, 9, (0, 128, 255), 2)
    return 'the graphics chip drew it right'


def ck_coreimage():
    "Core Image (picture effects)"
    c = Ctx()
    q = lib(FW + 'QuartzCore.framework/QuartzCore')
    lib(FW + 'Foundation.framework/Foundation')
    o = lib('/usr/lib/libobjc.A.dylib')
    o.objc_getClass.restype = o.sel_registerName.restype = c_void_p
    o.objc_getClass.argtypes = o.sel_registerName.argtypes = [c_char_p]
    F = c_float
    if sizeof(c_void_p) == 8:
        F = c_double

    class Rect(Structure):
        _fields_ = [('x', F), ('y', F), ('w', F), ('h', F)]

    def send(obj, sel, *a):
        types = [x[0] for x in a]
        f = CFUNCTYPE(c_void_p, c_void_p, c_void_p, *types)(('objc_msgSend', o))
        return f(obj, o.sel_registerName(b(sel)), *[x[1] for x in a])

    def cls(n):
        k = o.objc_getClass(b(n))
        if not k:
            raise Unsupported('no ' + n)
        return k

    def P(v):
        return (c_void_p, v)

    def S(v):
        return P(send(cls('NSString'), 'stringWithUTF8String:', (c_char_p, b(v))))
    send(send(cls('NSAutoreleasePool'), 'alloc'), 'init')
    ctx = send(cls('CIContext'), 'contextWithCGLContext:pixelFormat:options:', P(c.ctx), P(c.pf), P(None))
    if not ctx:
        raise Wrong('Core Image does not start on this graphics chip')
    col = send(cls('CIColor'), 'colorWithRed:green:blue:', (F, 1.0), (F, 0.0), (F, 1.0))
    img = send(cls('CIImage'), 'imageWithColor:', P(col))
    flt = send(cls('CIFilter'), 'filterWithName:', S('CIColorInvert'))
    send(flt, 'setValue:forKey:', P(img), S('inputImage'))
    out = send(flt, 'valueForKey:', S('outputImage'))
    buf = create_string_buffer(64 * 64 * 4)
    a = lib(FW + 'ApplicationServices.framework/ApplicationServices')
    a.CGColorSpaceCreateDeviceRGB.restype = c_void_p
    send(ctx, 'render:toBitmap:rowBytes:bounds:format:colorSpace:', P(out), P(addressof(buf)), (c_long, 256),
         (Rect, Rect(0, 0, 64, 64)), (c_int, c_int.in_dll(q, 'kCIFormatARGB8').value), P(a.CGColorSpaceCreateDeviceRGB()))
    v = struct.unpack('4B', buf.raw[4 * 700:4 * 701])
    if not (v[0] > 250 and v[1] < 40 and v[2] > 215 and v[3] < 40):
        raise Wrong('pink turned round should be green, got alpha, red, green, blue %s' % (v,))
    return 'pink turned round gives green'


VDA_ERR = {-12470: 'the graphics chip or its driver does not offer it', -12471: 'this kind of video is not supported',
           -12472: 'the settings were refused', -12473: 'the decoder failed'}


def clip():
    f = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'clip.bin'), 'rb')
    d = f.read()
    f.close()
    w, h, n = struct.unpack('>HHH', d[:6])
    out, p = [], 6
    for i in range(n):
        k, = struct.unpack('>I', d[p:p + 4])
        out.append(d[p + 4:p + 4 + k])
        p += 4 + k
    return w, h, out[0], out[1:]


def ck_video():
    "video decoding by the graphics chip (H.264, 10.6.3 and later)"
    v = lib(FW + 'VideoDecodeAcceleration.framework/VideoDecodeAcceleration')
    lib(FW + 'CoreVideo.framework/CoreVideo')
    w, h, avcc, frames = clip()
    cf = CF()
    cfg = cf.dic([(ptr(v, 'kVDADecoderConfiguration_Width'), cf.num(w)), (ptr(v, 'kVDADecoderConfiguration_Height'), cf.num(h)),
                  (ptr(v, 'kVDADecoderConfiguration_SourceFormat'), cf.num(0x61766331)), (ptr(v, 'kVDADecoderConfiguration_avcCData'), cf.data(avcc))])
    got = []
    CB = CFUNCTYPE(None, c_void_p, c_void_p, c_int, c_uint, c_void_p)
    cb = CB(lambda a, i, st, fl, im: got.append((st, bool(im))))
    dec = c_void_p()
    v.VDADecoderCreate.argtypes = [c_void_p, c_void_p, CB, c_void_p, c_void_p]
    v.VDADecoderDecode.argtypes = [c_void_p, c_uint, c_void_p, c_void_p]
    v.VDADecoderFlush.argtypes = [c_void_p, c_uint]
    e = v.VDADecoderCreate(cfg, None, cb, None, byref(dec))
    if e:
        raise Unsupported('%d x %d H.264: %s (%d)' % (w, h, VDA_ERR.get(e, 'refused'), e))
    t0 = time.time()
    for s in frames:
        e = v.VDADecoderDecode(dec, 0, cf.data(s), None)
        if e:
            raise Wrong('a frame was refused: %s (%d)' % (VDA_ERR.get(e, 'error'), e))
    v.VDADecoderFlush(dec, 1)
    n = len([1 for x in got if x[0] == 0 and x[1]])
    if n < len(frames):
        raise Wrong('%d of %d frames came out' % (n, len(frames)))
    return '%d of %d frames of %d x %d H.264, %.0f a second' % (n, len(frames), w, h, n / max(time.time() - t0, 1e-3))


def ck_opencl():
    "OpenCL (computing on the graphics chip, 10.6 and later)"
    cl = lib(FW + 'OpenCL.framework/OpenCL', 'GLT_OPENCL')
    n, plat, dev, e = c_uint(), c_void_p(), c_void_p(), c_int()
    P = c_void_p
    for f, r, a in (('clGetPlatformIDs', c_int, [c_uint, P, P]), ('clGetDeviceIDs', c_int, [P, c_ulonglong, c_uint, P, P]),
                    ('clGetDeviceInfo', c_int, [P, c_uint, c_size_t, P, P]), ('clCreateContext', P, [P, c_uint, P, P, P, P]),
                    ('clCreateCommandQueue', P, [P, P, c_ulonglong, P]), ('clCreateProgramWithSource', P, [P, c_uint, P, P, P]),
                    ('clBuildProgram', c_int, [P, c_uint, P, c_char_p, P, P]), ('clCreateKernel', P, [P, c_char_p, P]),
                    ('clCreateBuffer', P, [P, c_ulonglong, c_size_t, P, P]), ('clSetKernelArg', c_int, [P, c_uint, c_size_t, P]),
                    ('clEnqueueNDRangeKernel', c_int, [P, P, c_uint, P, P, P, c_uint, P, P]),
                    ('clEnqueueReadBuffer', c_int, [P, P, c_uint, c_size_t, c_size_t, P, c_uint, P, P])):
        getattr(cl, f).restype, getattr(cl, f).argtypes = r, a

    def ok(v, w):
        if v:
            raise Wrong('%s: OpenCL error %d' % (w, v))
    ok(cl.clGetPlatformIDs(1, byref(plat), byref(n)), 'finding OpenCL')
    kind = int(os.environ.get('GLT_CLTYPE', '4'))
    if cl.clGetDeviceIDs(plat, kind, 1, byref(dev), byref(n)) or not dev.value:
        raise Unsupported('OpenCL does not offer the graphics chip')

    def info(k):
        s = create_string_buffer(300)
        cl.clGetDeviceInfo(dev, k, 300, s, None)
        return t(s.value).strip()
    who = '%s, %s, driver %s' % (info(0x102B), info(0x102F), info(0x102D))
    ctx = cl.clCreateContext(None, 1, byref(dev), None, None, byref(e))
    ok(e.value, 'starting on ' + who)
    q = cl.clCreateCommandQueue(ctx, dev, 0, byref(e))
    src = c_char_p(b('__kernel void k(__global int *o) { int i = get_global_id(0); o[i] = i * 3 + 7; }'))
    prog = cl.clCreateProgramWithSource(ctx, 1, byref(src), None, byref(e))
    ok(cl.clBuildProgram(prog, 1, byref(dev), None, None, None), 'building a program on ' + who)
    k = cl.clCreateKernel(prog, b('k'), byref(e))
    N = 65536
    mem = c_void_p(cl.clCreateBuffer(ctx, 1, N * 4, None, byref(e)))
    ok(e.value, 'memory')
    ok(cl.clSetKernelArg(k, 0, sizeof(c_void_p), byref(mem)), 'setting up')
    ok(cl.clEnqueueNDRangeKernel(q, k, 1, None, byref(c_size_t(N)), None, 0, None, None), 'running')
    r = (c_int * N)()
    ok(cl.clEnqueueReadBuffer(q, mem, 1, 0, N * 4, r, 0, None, None), 'reading')
    bad = len([1 for i in range(N) if r[i] != i * 3 + 7])
    if bad:
        raise Wrong('%d of %d results are wrong (%s)' % (bad, N, who))
    return '%d sums right on %s' % (N, who)


CHECKS = ['quartz', 'coreimage', 'clear', 'shapes', 'gradient', 'blend', 'depth', 'stencil', 'texture', 'texture_bgra', 'texture_npot',
          'texture_rect', 'mipmap', 'texture_s3tc', 'texture_video', 'texture_big', 'shader', 'shader_loop', 'float', 'buffers', 'readback',
          'antialias', 'two_targets', 'query', 'core32', 'iosurface', 'video', 'opencl', 'vram']


# ---------------------------------------------------------------- speed
def timed(c, draw, per, secs=2.0):
    """draw(n) draws n times; returns how many <per> a second, measured over about <secs> with the chip really finished"""
    n, g = 1, c.gl
    while 1:
        t0 = time.time()
        draw(n)
        c.read(0, 0, 1, 1)
        d = time.time() - t0
        if d > 0.08 or n > 60000:
            break
        n *= 2
    done, t0 = 0, time.time()
    while time.time() - t0 < secs:
        draw(n)
        c.read(0, 0, 1, 1)
        done += n
    c.err('the speed test')
    return done * per / (time.time() - t0)


def quads(c, tc=None):
    def draw(n):
        for i in range(n):
            c.quad(0, 0, c.w, c.h, (.5, .5, .5, .5), tc=tc)
    return draw


HEAVY = ('void main() { vec2 z = gl_TexCoord[0].xy; for (int i = 0; i < 32; i++) z = vec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) * 0.9 + vec2(0.3, sin(z.x));'
         ' gl_FragColor = vec4(z, 0.5, 0.5); }')


def bench(name):
    S = 1024
    if name in ('fill', 'texture', 'shader'):
        c = Ctx(S, S)
        c.gl.glEnable(0x0BE2)
        c.gl.glBlendFunc(0x0302, 0x0303)
        if name == 'texture':
            c.texture(256, 256, pattern(256, 256), filt=LINEAR)
            c.gl.glEnable(TEX2D)
        if name == 'shader':
            c.shader([(VERTEX_SHADER, VS), (FRAGMENT_SHADER, HEAVY)])
        return timed(c, quads(c), S * S / 1e6), 'million pixels a second'
    if name == 'triangles':
        c = Ctx(256, 256)
        g = c.gl
        n = 20000
        d = b('').join([struct.pack('6f', i % 250, i % 240, i % 250 + 3, i % 240, i % 250, i % 240 + 3) for i in range(n)])
        g.glBindBuffer(0x8892, c.gen(g.glGenBuffers))
        g.glBufferData(0x8892, len(d), d, 0x88E4)
        g.glEnableClientState(0x8074)
        g.glVertexPointer(2, FLOAT, 0, None)

        def draw(k):
            for i in range(k):
                g.glDrawArrays(TRIANGLES, 0, 3 * n)
        return timed(c, draw, n / 1e6), 'million triangles a second'
    if name == 'upload':
        c = Ctx()
        d = pattern(256, 256) * 16
        c.texture(S, S, d, fmt=BGRA, typ=REV8888)
        c.gl.glEnable(TEX2D)

        def draw(k):
            for i in range(k):
                c.gl.glTexSubImage2D(TEX2D, 0, 0, 0, S, S, BGRA, REV8888, d)
                c.quad(0, 0, 2, 2)
        return timed(c, draw, 4), 'MB a second to the graphics chip'
    if name == 'readback':
        c = Ctx(S, S)
        buf = create_string_buffer(S * S * 4)

        def draw(k):
            for i in range(k):
                c.gl.glReadPixels(0, 0, S, S, BGRA, REV8888, buf)
        return timed(c, draw, 4), 'MB a second back from it'
    raise Unsupported('no speed test called ' + name)


def load(secs):
    c = Ctx(1024, 1024)
    c.gl.glEnable(0x0BE2)
    c.gl.glBlendFunc(0x0302, 0x0303)
    c.shader([(VERTEX_SHADER, VS), (FRAGMENT_SHADER, HEAVY)])
    d = quads(c)
    n, frames, t0 = 1, 0, time.time()
    while time.time() - t0 < secs:
        t1 = time.time()
        d(n)
        c.read(0, 0, 1, 1)
        frames += n
        k = time.time() - t1
        if k < 0.02:
            n = min(n * 2, 4096)
        elif k > 0.05 and n > 1:
            n = n // 2
    return frames * 1.048576 / (time.time() - t0)


# ---------------------------------------------------------------- what is there
def renderers(d):
    out = []
    try:
        d.CGLQueryRendererInfo.argtypes = [c_uint, c_void_p, c_void_p]
        d.CGLDescribeRenderer.argtypes = [c_void_p, c_int, c_int, c_void_p]
    except AttributeError:
        return out
    ri, n = c_void_p(), c_int()
    if d.CGLQueryRendererInfo(0xffffffff, byref(ri), byref(n)):
        return out
    for i in range(n.value):
        r = {}
        for k, p in (('id', 70), ('accelerated', 73), ('vram', 120), ('texmem', 121), ('vertex on chip', 122), ('fragment on chip', 123), ('mb', 131)):
            v = c_int()
            if not d.CGLDescribeRenderer(ri, i, p, byref(v)):
                r[k] = v.value
        if r.get('accelerated') is None:
            continue
        if not r.get('mb'):
            r['mb'] = (r.get('vram', 0) & 0xffffffff) // 1048576
        out.append(r)
    return out


LIMITS = (('largest texture', 0x0D33, 1), ('largest 3D texture', 0x8073, 1), ('largest rectangle texture', 0x84F8, 1), ('largest cube map', 0x851C, 1),
          ('largest renderbuffer', 0x84E8, 1), ('largest viewport', 0x0D3A, 2), ('texture units in a shader', 0x8872, 1), ('fragment uniforms', 0x8B49, 1),
          ('vertex uniforms', 0x8B4A, 1), ('vertex attributes', 0x8869, 1), ('varyings', 0x8B4B, 1), ('draw buffers', 0x8824, 1),
          ('colour attachments', 0x8CDF, 1), ('samples', 0x8D57, 1))


def info():
    c = Ctx()
    g = c.gl
    for r in renderers(c.dll):
        print('renderer 0x%08x: accelerated %s, %s MB, vertex on chip %s, fragment on chip %s' % (
            r.get('id', 0) & 0xffffffff, r.get('accelerated'), r.get('mb'), r.get('vertex on chip'), r.get('fragment on chip')))
    print('vendor: ' + t(g.glGetString(0x1F00)))
    print('renderer: ' + t(g.glGetString(0x1F01)))
    print('version: ' + t(g.glGetString(0x1F02)))
    print('GLSL: ' + t(g.glGetString(0x8B8C)))
    for k, w in ((309, 'renderer in use'), (310, 'vertex work on the chip'), (311, 'fragment work on the chip')):
        v = c_int()
        if not c.dll.CGLGetParameter(c.ctx, k, byref(v)):
            print('%s: %s' % (w, (k == 309 and '0x%08x' % (v.value & 0xffffffff)) or v.value))
    for n, k, m in LIMITS:
        v = c.geti(k, m)
        if g.glGetError() == 0:
            print('%s: %s' % (n, v))
    print('extensions (%d): %s' % (len(c.ext), ' '.join(sorted(c.ext))))
    try:
        c2 = Ctx(core=True)
        print('3.2 context: %s, GLSL %s' % (t(c2.gl.glGetString(0x1F02)), t(c2.gl.glGetString(0x8B8C))))
    except (Unsupported, Wrong):
        print('3.2 context: %s' % sys.exc_info()[1])


def main(a):
    if a[:1] == ['info']:
        info()
    elif a[:1] == ['names']:
        for n in CHECKS:
            print('%s\t%s' % (n, globals()['ck_' + n].__doc__))
    elif a[:1] == ['check'] and a[1] in CHECKS:
        try:
            r, w = 'works', globals()['ck_' + a[1]]()
        except Unsupported:
            r, w = 'not supported', sys.exc_info()[1]
        except Wrong:
            r, w = 'FAILS', sys.exc_info()[1]
        except Exception:
            r, w = 'not tested', 'the test itself broke: %s: %s' % sys.exc_info()[:2]
        print('CHECK\tGraphics: %s [%s]\t%s\t%s' % (globals()['ck_' + a[1]].__doc__, a[1], r, w))
    elif a[:1] == ['bench']:
        print('BENCH\tgraphics %s\t%.0f\t%s' % ((a[1],) + bench(a[1])))
    elif a[:1] == ['load']:
        print('BENCH\tgraphics under load\t%.0f\tmillion shader pixels a second' % load(float(a[1])))
    else:
        print(__doc__ or 'gltest.py info | names | check <name> | bench <name> | load <seconds>')
        return 2
    return 0


if __name__ == '__main__':
    try:
        rc = main(sys.argv[1:])
    except (Unsupported, Wrong):
        print('stopped: %s' % sys.exc_info()[1])
        rc = 1
    sys.stdout.flush()
    os._exit(rc)          # no tidy-up in the driver: a crash there would look like a failed test

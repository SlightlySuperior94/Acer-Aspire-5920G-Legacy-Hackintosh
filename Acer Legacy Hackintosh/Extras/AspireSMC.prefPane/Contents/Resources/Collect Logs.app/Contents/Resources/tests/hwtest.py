#!/usr/bin/python
# hwtest.py: memory and disk tests with the Python that comes with OS X (2.5 to 2.7)
#   hwtest.py memory <MB>            speed of copying, then patterns written and compared
#   hwtest.py disk <folder> <MB>     writes a file, reads it back past the cache, checks it, removes it
import sys, os, time, fcntl, random
from ctypes import *

PY3 = sys.version_info[0] > 2
C = CDLL(None)
C.memcmp.argtypes = [c_void_p, c_void_p, c_size_t]
MB = 1048576


def out(kind, *a):
    print('\t'.join([kind] + [str(x) for x in a]))
    sys.stdout.flush()


def memory(mb):
    n = 32 * MB
    a, d = create_string_buffer(n), create_string_buffer(n)
    memset(a, 1, n)
    memset(d, 2, n)
    k, t0 = 0, time.time()
    while time.time() - t0 < 2:
        memmove(d, a, n)
        k += 1
    out('BENCH', 'memory copy', '%.0f' % (k * 32 / (time.time() - t0)), 'MB a second')
    bad, blocks = 0, []
    try:
        for i in range(mb // 32):
            blocks.append(create_string_buffer(n))
    except MemoryError:
        pass
    for p in (0x55, 0xAA, 0x00, 0xFF):
        for i in range(len(blocks)):
            memset(blocks[i], (p + i * 7) & 255, n)
        for i in range(len(blocks)):
            memset(a, (p + i * 7) & 255, n)
            if C.memcmp(blocks[i], a, n):
                bad += 1
    if bad:
        out('CHECK', 'Memory', 'FAILS', '%d of %d blocks came back different' % (bad, len(blocks) * 4))
    else:
        out('CHECK', 'Memory', 'works', '%d MB written and read back 4 times, all right' % (len(blocks) * 32))


def disk(folder, mb):
    p = os.path.join(folder, 'fulllogs-disk-test')
    block = os.urandom(MB)
    fd = os.open(p, os.O_RDWR | os.O_CREAT | os.O_EXCL, 384)
    try:
        os.unlink(p)                      # gone by itself, also after a power cut or a kill
        mac = sys.platform == 'darwin'
        if mac:
            fcntl.fcntl(fd, 48, 1)        # F_NOCACHE
        t0 = time.time()
        for i in range(mb):
            os.write(fd, block)
        if mac:
            fcntl.fcntl(fd, 51)           # F_FULLFSYNC
        else:
            os.fsync(fd)
        out('BENCH', 'disk write', '%.0f' % (mb / (time.time() - t0)), 'MB a second')
        os.lseek(fd, 0, 0)
        bad, t0 = 0, time.time()
        for i in range(mb):
            if os.read(fd, MB) != block:
                bad += 1
        out('BENCH', 'disk read', '%.0f' % (mb / (time.time() - t0)), 'MB a second')
        k, worst, t0 = 0, 0, time.time()
        while time.time() - t0 < 3:
            t1 = time.time()
            os.lseek(fd, random.randrange(mb * 256) * 4096, 0)
            os.read(fd, 4096)
            worst = max(worst, time.time() - t1)
            k += 1
        out('BENCH', 'disk small reads', '%.0f' % (k / (time.time() - t0)), 'a second (longest wait %.0f ms)' % (worst * 1000))
        if bad:
            out('CHECK', 'Disk', 'FAILS', '%d of %d MB came back different' % (bad, mb))
        else:
            out('CHECK', 'Disk', 'works', '%d MB written and read back the same' % mb)
    finally:
        os.close(fd)


if sys.argv[1] == 'memory':
    memory(int(sys.argv[2]))
else:
    disk(sys.argv[2], int(sys.argv[3]))

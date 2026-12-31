#!/usr/bin/env python3
"""Add the kqueue_scan_continue kernel patches to OpenCore configs.

The three Kernel > Patch entries replace the "invalid wait_result" panic in
kqueue_scan_continue with error = EBADF (9), which is what xnu-3789 (10.12)
and later return for THREAD_RESTART. MinKernel/MaxKernel pin each entry to
one Darwin build, so the entries are inert on every other OS and are safe to
add to every config (including the IA32 Tiger one).

Library use (build-unified.py):  from patch_kqueue import add_kqueue
CLI:  patch_kqueue.py EFI_TREE          add to every config.plist under it
      patch_kqueue.py --check EFI_TREE  assert exactly one of each entry
"""
import os
import plistlib
import sys

_SRC = "from Wowfunhappys KQueueScanContinuePatch"
_COMMENT = "kqueue_scan_continue: no panic on an invalid wait result (%s; " + _SRC + ")"

# (comment detail, arch, darwin, find hex, replace hex)
_TABLE = [
    ("10.9.5 xnu-2422.115.15", "x86_64", "13.4.0",
     # lea rdi,fmt; lea rsi,__func__; mov edx,r15d; xor al,al; call panic; xor r12d,r12d
     "488d3dbbf31900488d3511f419004489fa30c0e8bcb5c5ff4531e4",
     # mov r12d,9; 21 x nop
     "41bc09000000" + "90" * 21),
    ("10.7.5 xnu-1699.32.7 x86_64", "x86_64", "11.4.2",
     # lea rdi,fmt; xor al,al; mov esi,ebx; call panic; xor ebx,ebx
     "488d3d69f4190030c089dee8a04fceff31db",
     # mov rbx,9; 11 x nop
     "48c7c309000000" + "90" * 11),
    ("10.7.5 xnu-1699.32.7 i386", "i386", "11.4.2",
     # mov [esp+4],ecx; mov [esp],fmt; call panic; xor esi,esi
     "894c2404c70424a4067000e83246ccff31f6",
     # mov esi,9; 13 x nop
     "be09000000" + "90" * 13),
]


def kqueue_entries():
    out = []
    for detail, arch, darwin, find, repl in _TABLE:
        f, r = bytes.fromhex(find), bytes.fromhex(repl)
        assert len(f) == len(r), detail
        out.append({
            "Arch": arch,
            "Base": "",
            "Comment": _COMMENT % detail,
            "Count": 1,
            "Enabled": True,
            "Find": f,
            "Identifier": "kernel",
            "Limit": 0,
            "Mask": b"",
            "MaxKernel": darwin,
            "MinKernel": darwin,
            "Replace": r,
            "ReplaceMask": b"",
            "Skip": 0,
        })
    # fdexec1-a (16 Dec): Lion 10.7.5 11G63 _fdexec NULL-fileproc fix (Firefox Dynasty exec panic), x86_64 + i386,
    # MinKernel = MaxKernel = 11.4.2; placed with the kqueue entries so every config that boots 10.7.5 carries both.
    import plistlib as _pl
    out += _pl.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "lion-fdexec", "kernel-patch-fdexec.plist"), "rb"))
    return out


COMMENTS = [e["Comment"] for e in kqueue_entries()]


def add_kqueue(plist_dict):
    """Append missing kqueue entries to Kernel > Patch. Returns number added."""
    patches = plist_dict.setdefault("Kernel", {}).setdefault("Patch", [])
    have = {p.get("Comment") for p in patches if isinstance(p, dict)}
    added = 0
    for e in kqueue_entries():
        if e["Comment"] not in have:
            patches.append(e)
            added += 1
    return added


def check_kqueue(plist_dict):
    """Return a list of problems (empty when exactly one correct copy of each)."""
    patches = plist_dict.get("Kernel", {}).get("Patch", [])
    problems = []
    for want in kqueue_entries():
        hits = [p for p in patches
                if isinstance(p, dict) and p.get("Comment") == want["Comment"]]
        if len(hits) != 1:
            problems.append("%d copies of: %s" % (len(hits), want["Comment"]))
        elif hits[0] != want:
            problems.append("differs from expected: %s" % want["Comment"])
    return problems


def _configs(tree):
    for root, dirs, files in os.walk(tree):
        dirs.sort()
        if "config.plist" in files:
            yield os.path.join(root, "config.plist")


def main(argv):
    check = "--check" in argv
    args = [a for a in argv if a != "--check"]
    if len(args) != 1 or not os.path.isdir(args[0]):
        sys.stderr.write("usage: patch_kqueue.py [--check] EFI_TREE\n")
        return 2
    found = bad = 0
    for path in _configs(args[0]):
        with open(path, "rb") as fh:
            d = plistlib.load(fh)
        if not isinstance(d, dict) or "Kernel" not in d:
            print("skip (not an OpenCore config): %s" % path)
            continue
        found += 1
        if check:
            problems = check_kqueue(d)
            for p in problems:
                print("FAIL %s: %s" % (path, p))
            bad += bool(problems)
            if not problems:
                print("ok   %s" % path)
        else:
            n = add_kqueue(d)
            if n:
                with open(path, "wb") as fh:
                    plistlib.dump(d, fh, sort_keys=False)
            print("%s %s (+%d)" % ("added" if n else "had  ", path, n))
    if not found:
        print("no OpenCore config.plist under %s" % args[0])
        return 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

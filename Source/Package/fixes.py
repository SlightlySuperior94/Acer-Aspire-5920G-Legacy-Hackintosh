#!/usr/bin/env python3
"""fixes.py PACKAGE   two things only the public package needs:
1. Collect Logs starts "All Logs" as root only when it holds every file of its built-in list; tests/ was not in the app.
2. Install Acer EFI names the laptops this package is for."""
import os, sys, shutil, plistlib
J = os.path.join
APPS = 'Extras/Collect Logs.app', 'Extras/AspireSMC.prefPane/Contents/Resources/Collect Logs.app'
OLD, NEW = b'For the Aspire 5920G and 155 more laptops, Mac OS X 10.4 to macOS %d.\0', b'For the Aspire 5920G and Aspire 8730G, Mac OS X 10.4 to macOS %d.\0'
SETUP = 'Install Acer EFI.app', 'Apple Silicon/Install Acer EFI.app'


def add(C, d):
    """New files of folder d into the list of the bundle; reseal.seal fills in the hashes."""
    cr = J(C, '_CodeSignature/CodeResources'); pl = plistlib.load(open(cr, 'rb'))
    for f in sorted(os.listdir(J(C, d))): pl['files'][d + '/' + f] = b''; pl['files2'][d + '/' + f] = {'hash': b'', 'hash2': b''}
    open(cr, 'wb').write(plistlib.dumps(pl))


def run(out):
    """Before the bundles are sealed again."""
    for a in APPS:
        C = J(out, a, 'Contents')
        shutil.copytree(J(out, 'tests'), J(C, 'Resources/tests'), dirs_exist_ok=True)
        add(C, 'Resources/tests')
        if '.prefPane/' in a: add(J(out, a.split('/Contents/')[0], 'Contents'), a.split('/Contents/', 1)[1] + '/Contents/Resources/tests')   # the pane lists the files of the app inside it too
    n = 0
    for a in SETUP:
        p = J(out, a, 'Contents/MacOS/InstallAcerEFI'); d = open(p, 'rb').read(); k = d.count(OLD); assert k, a
        st = os.stat(p); open(p, 'wb').write(d.replace(OLD, NEW.ljust(len(OLD), b'\0'))); os.chmod(p, st.st_mode); n += k
    return 'tests in %d apps, name line in %d programs' % (len(APPS), n)


if __name__ == '__main__':
    import reseal
    out = sys.argv[1]; print(run(out))
    for b in SETUP + (APPS[0], 'Extras/AspireSMC.prefPane'): print('sealed', reseal.seal(J(out, b)).hex()[:12], b)
    allf = sorted(set([os.path.relpath(J(r, f), out) for r, dd, ff in os.walk(out) for f in ff] + ['PACKAGE-FILES.txt']))
    open(J(out, 'PACKAGE-FILES.txt'), 'w').write('\n'.join(allf) + '\n')

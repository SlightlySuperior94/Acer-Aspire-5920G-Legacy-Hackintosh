#!/usr/bin/env python3
"""patch_leo.py <RehabMan OS-X-Voodoo-PS2-Controller tree>: source edits for a Mac OS X 10.5 (Darwin 9, i386) build.
Each edit is guarded by LEO105 (defined only by build-leo.sh), so the tree still builds for 10.6+ unchanged."""
import sys, os
root = sys.argv[1]
def edit(rel, old, new, count=1):
    p = os.path.join(root, rel); s = open(p, encoding='latin-1').read()
    n = s.count(old)
    if n != count:
        sys.exit('%s: expected %d match(es), found %d for: %r' % (rel, count, n, old[:80]))
    open(p, 'w', encoding='latin-1').write(s.replace(old, new))
# 1. 10.5 has no IOService::addMatchingNotification (10.6+); use addNotification. The kind of notification travels in
#    refCon because publish notifications for already-registered services fire inside addNotification(), before
#    _publishNotify is assigned. addNotification consumes one reference on the matching dictionary per notifier.
edit('VoodooPS2Controller/VoodooPS2Controller.cpp',
'''  IOServiceMatchingNotificationHandler notificationHandler = OSMemberFunctionCast(IOServiceMatchingNotificationHandler, this, &ApplePS2Controller::notificationHandler);
    
  //
  // Register notifications for availability of any IOService objects wanting to consume our message events
  //
  _publishNotify = addMatchingNotification(gIOFirstPublishNotification,
                                           propertyMatch,
                                           notificationHandler,
                                           this,
                                           0, 10000);
    
   _terminateNotify = addMatchingNotification(gIOTerminatedNotification,
                                              propertyMatch,
                                              notificationHandler,
                                              this,
                                              0, 10000);
    
   propertyMatch->release();
''',
'''#ifdef LEO105
  IOServiceNotificationHandler notificationHandler = OSMemberFunctionCast(IOServiceNotificationHandler, this, &ApplePS2Controller::notificationHandler105);
  propertyMatch->retain();      // two notifiers, each consumes one reference when it is removed
  _publishNotify = addNotification(gIOFirstPublishNotification, propertyMatch, notificationHandler, this, (void *)1, 10000);
  _terminateNotify = addNotification(gIOTerminatedNotification, propertyMatch, notificationHandler, this, (void *)2, 10000);
#else
  IOServiceMatchingNotificationHandler notificationHandler = OSMemberFunctionCast(IOServiceMatchingNotificationHandler, this, &ApplePS2Controller::notificationHandler);
    
  //
  // Register notifications for availability of any IOService objects wanting to consume our message events
  //
  _publishNotify = addMatchingNotification(gIOFirstPublishNotification,
                                           propertyMatch,
                                           notificationHandler,
                                           this,
                                           0, 10000);
    
   _terminateNotify = addMatchingNotification(gIOTerminatedNotification,
                                              propertyMatch,
                                              notificationHandler,
                                              this,
                                              0, 10000);
    
   propertyMatch->release();
#endif
''')
edit('VoodooPS2Controller/VoodooPS2Controller.cpp',
'''bool ApplePS2Controller::notificationHandler(void * refCon, IOService * newService, IONotifier * notifier)''',
'''#ifdef LEO105
void ApplePS2Controller::notificationHandlerGated105(IOService * newService, void * kind)
{
    if (kind == (void *)1) {
        IOLog("%s: Notification consumer published: %s\\n", getName(), newService->getName());
        _notificationServices->setObject(newService);
    }
    if (kind == (void *)2) {
        IOLog("%s: Notification consumer terminated: %s\\n", getName(), newService->getName());
        _notificationServices->removeObject(newService);
    }
}

bool ApplePS2Controller::notificationHandler105(void * refCon, IOService * newService)
{
    _cmdGate->runAction(OSMemberFunctionCast(IOCommandGate::Action, this, &ApplePS2Controller::notificationHandlerGated105), newService, refCon);
    return true;
}
#endif

bool ApplePS2Controller::notificationHandler(void * refCon, IOService * newService, IONotifier * notifier)''')
edit('VoodooPS2Controller/VoodooPS2Controller.h',
'''  bool notificationHandler(void * refCon, IOService * newService, IONotifier * notifier);''',
'''  bool notificationHandler(void * refCon, IOService * newService, IONotifier * notifier);
#ifdef LEO105
  void notificationHandlerGated105(IOService * newService, void * kind);
  bool notificationHandler105(void * refCon, IOService * newService);
#endif''')
print('patched', root)
# 2. Keyboard Fn-mode toggle: 10.5 has no IOService::waitForMatchingService (10.6+). getMatchingServices() is in 10.5;
#    the result is retained here because the code below releases it.
edit('VoodooPS2Keyboard/VoodooPS2Keyboard.cpp',
'''                if (IOService* service = IOService::waitForMatchingService(serviceMatching(kIOHIDSystem), 0))
                {''',
'''#ifdef LEO105
                IOService* service = NULL;
                if (OSDictionary* m = serviceMatching(kIOHIDSystem))
                {
                    if (OSIterator* it = getMatchingServices(m))
                    {
                        if ((service = OSDynamicCast(IOService, it->getNextObject())))
                            service->retain();
                        it->release();
                    }
                    m->release();
                }
                if (service)
#else
                if (IOService* service = IOService::waitForMatchingService(serviceMatching(kIOHIDSystem), 0))
#endif
                {''')
# 3. "USB / Bluetooth mouse attached -> trackpad off": addMatchingNotification is 10.6+. Not available on 10.5.
for rel, cls in (('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp', 'ApplePS2SynapticsTouchPad'), ('VoodooPS2Mouse/VoodooPS2Mouse.cpp', 'ApplePS2Mouse')):
    edit(rel, 'void %s::registerHIDPointerNotifications()\n{\n' % cls,
              'void %s::registerHIDPointerNotifications()\n{\n#ifdef LEO105\n    return;    // 10.5: no addMatchingNotification; this option is not available there\n#endif\n' % cls)
for rel in ('VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp', 'VoodooPS2Mouse/VoodooPS2Mouse.cpp'):
    edit(rel, '#include "VoodooPS2Controller.h"\n',
              '#include "VoodooPS2Controller.h"\n#ifdef LEO105\n// dead code on 10.5 (registerHIDPointerNotifications returns first)\n#define addMatchingNotification(t, m, h, tg, r, p) ((IONotifier *)NULL)\n#endif\n')
# 4. Xcode dead-strip guard for the 10.6+ OSKextGetCurrent* helpers: those do not exist on 10.5 (nothing calls them).
for _f in ('VoodooPS2Controller/VoodooPS2Controller.cpp', 'VoodooPS2Keyboard/VoodooPS2Keyboard.cpp', 'VoodooPS2Trackpad/VoodooPS2SynapticsTouchPad.cpp', 'VoodooPS2Mouse/VoodooPS2Mouse.cpp'):
  edit(_f,
'''#include <libkern/OSKextLib.h>
void* _org_rehabman_dontstrip_[] =
{
    (void*)&OSKextGetCurrentIdentifier,
    (void*)&OSKextGetCurrentLoadTag,
    (void*)&OSKextGetCurrentVersionString,
};''',
'''#ifndef LEO105
#include <libkern/OSKextLib.h>
void* _org_rehabman_dontstrip_[] =
{
    (void*)&OSKextGetCurrentIdentifier,
    (void*)&OSKextGetCurrentLoadTag,
    (void*)&OSKextGetCurrentVersionString,
};
#endif''')
print('patched 2-4')

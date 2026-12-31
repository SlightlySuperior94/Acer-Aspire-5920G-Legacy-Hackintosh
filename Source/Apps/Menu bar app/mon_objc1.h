/* AspireSMC 2.8 - 32-bit (i386) builds for Mac OS X 10.4 / 10.5 only (included under __i386__).
 * 10.5's runtime has objc_allocateClassPair / class_addMethod / objc_registerClassPair (the Objective-C 2.0 API, also on
 * the 32-bit legacy runtime); 10.4's has not. There a class is made the Objective-C 1 way, as Apple's "objc_addClass"
 * example does: a class and its metaclass (struct objc_class of the legacy runtime), each with an empty, -1-terminated
 * method list array, registered with objc_addClass; methods are added one list at a time with class_addMethods.
 * The callers weak-import both APIs and use whichever this OS X has. */
#ifndef MON_OBJC1_H
#define MON_OBJC1_H
#include <stddef.h>

struct mon1_method { void *name; const char *types; void *imp; };
struct mon1_mlist { void *obsolete; int count; struct mon1_method m[1]; };
struct mon1_class {
	struct mon1_class *isa, *super_class;
	const char *name;
	long version, info, instance_size;
	void *ivars;
	void **methodLists;
	void *cache, *protocols;
};
extern void objc_addClass(void *cls) __attribute__((weak_import));
extern void class_addMethods(void *cls, void *list) __attribute__((weak_import));
extern void *calloc(size_t n, size_t size);

static void *mon_objc1_class(void *super, const char *name) {
	struct mon1_class *sup = (struct mon1_class *)super, *root = sup, *c, *m;
	if (!sup || !objc_addClass)
		return 0;
	while (root->super_class)
		root = root->super_class;
	c = (struct mon1_class *)calloc(2, sizeof(*c));
	if (!c)
		return 0;
	m = c + 1;
	c->isa = m;
	c->super_class = sup;
	c->name = name;
	c->info = 0x1;                                   /* CLS_CLASS */
	c->instance_size = sup->instance_size;
	m->isa = root->isa;
	m->super_class = sup->isa;
	m->name = name;
	m->info = 0x2;                                   /* CLS_META */
	m->instance_size = sup->isa->instance_size;
	c->methodLists = (void **)calloc(1, sizeof(void *));
	m->methodLists = (void **)calloc(1, sizeof(void *));
	if (!c->methodLists || !m->methodLists)
		return 0;
	c->methodLists[0] = (void *)-1;                  /* END_OF_METHODS_LIST */
	m->methodLists[0] = (void *)-1;
	objc_addClass(c);
	return c;
}
static void mon_objc1_method(void *cls, void *sel, void *imp, const char *types) {
	struct mon1_mlist *l;
	if (!cls || !class_addMethods)
		return;
	l = (struct mon1_mlist *)calloc(1, sizeof(*l));
	if (!l)
		return;
	l->count = 1;
	l->m[0].name = sel;
	l->m[0].types = types;
	l->m[0].imp = imp;
	class_addMethods(cls, l);
}
#endif

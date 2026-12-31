/* flavour7j.h (ui7j): release or debug copy of an app, chosen when it is compiled. tools/flavour/build_debug.sh builds
   the debug copies with -DACER_DEBUG=1 (a clang wrapper) into each app's Debug/ folder; a plain build is the release.
   Debug copies: Debug View and the made-up previews (pane), "Debug build" in the footer / About box, verbose logs
   (EFI5920G_VERBOSE=1 to the scripts). tools/flavour/check_flavour.py checks both. No headers: the pane is freestanding. */
#ifndef FLAVOUR7J_H
#define FLAVOUR7J_H
#if defined(ACER_DEBUG) && ACER_DEBUG
#define ACER_DBG 1
#define ACER_FLAVOUR "debug"
#define ACER_DBG_LABEL "Debug build"
#define ACER_VERBOSE_ENV " EFI5920G_VERBOSE=1"
__attribute__((used)) static const char kAcerFlavour7j[] = "AcerBuildFlavour=debug";
#else
#define ACER_DBG 0
#define ACER_FLAVOUR "release"
#define ACER_DBG_LABEL ""
#define ACER_VERBOSE_ENV ""
__attribute__((used)) static const char kAcerFlavour7j[] = "AcerBuildFlavour=release";
#endif
#endif

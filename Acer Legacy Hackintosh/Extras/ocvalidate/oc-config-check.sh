#!/bin/sh
# oc-config-check.sh (brcm-1e, 17 Dec; 1530l: the one OCV helper, install-efi's ocv_check runs it too) - OpenCore's own
# ocvalidate on a config.plist before or after an installer writes it. Prints exactly one line first:
#   OCV<TAB>rc<TAB>version<TAB>first error, or "ok"
#   rc 0  valid -> exit 0
#   rc 1  errors -> "@@ASK OCV_FORCE OpenCore's checker (ocvalidate) found errors in this config: <err>. Install it anyway?"
#         and the answer is No unless EFI5920G_OCV_FORCE=1 or EFI5920G_ANSWER_OCV_FORCE=yes: No = put <backup> back
#         (when given) and exit 1; forced = exit 0. OCV_LINE_ONLY=1: the line on stdout, ocvalidate's report on stderr, exit 1
#         (the caller asks); EFI5920G_PLAN_ONLY: the line only, exit 0.
#   rc 2  ocvalidate can't run here (no checker for that OpenCore, OS X older than 10.9, 32-bit CPU, wrong arch)
#         -> exit 2, the install carries on.
# usage: oc-config-check.sh <config.plist> [<backup.plist>] [<OpenCore version, default 1.0.9>]
# Binary: <this folder>/<version>/ocvalidate (also Extras/ocvalidate/<version> above or beside it; OCV_BIN overrides).
# POSIX sh, BSD tools only (Tiger's /bin/sh is fine).
C=$1; B=${2:-}; ver=${3:-1.0.9}
T='	'
H=`cd "\`dirname "$0"\`" && pwd`
OV=${OCV_BIN:-}
if [ -z "$OV" ]; then
	for d in "$H/$ver" "$H/ocvalidate/$ver" "$H/Extras/ocvalidate/$ver" "$H/../Extras/ocvalidate/$ver" "$H/../ocvalidate/$ver"; do
		[ -x "$d/ocvalidate" ] && { OV=$d/ocvalidate; break; }
	done
fi
if [ ! -f "$C" ]; then echo "OCV${T}1${T}$ver${T}no config at $C"; exit 1; fi
if [ -z "$OV" ]; then echo "OCV${T}2${T}$ver${T}no ocvalidate for OpenCore $ver here"; exit 2; fi
dar=`uname -r 2>/dev/null | cut -d. -f1`
if [ -n "$dar" ] && [ "$dar" -lt 13 ] 2>/dev/null; then echo "OCV${T}2${T}$ver${T}ocvalidate needs OS X 10.9 or later"; exit 2; fi
out=`"$OV" "$C" 2>&1`; r=$?
if [ $r = 0 ]; then echo "OCV${T}0${T}$ver${T}ok"; exit 0; fi
# rev1: ocvalidate exits -1 (255) on "Failed to read" / "Invalid config" (an unreadable or truncated plist): that is a
# config error (rc 1), not "can't run"; 126/127, other signals and the rest of >= 126 stay rc 2
bad=`printf '%s\n' "$out" | grep -E 'Invalid config|Failed to read' | head -n 1 | tr '\t' ' ' | cut -c1-200`
if [ -z "$bad" ] && [ $r -ge 126 ]; then echo "OCV${T}2${T}$ver${T}ocvalidate can't run on this Mac (code $r)"; exit 2; fi
first=$bad
[ -n "$first" ] || first=`printf '%s\n' "$out" | grep -v -E '^(NOTE|Serialisation returns|Check[A-Za-z]* returns|Completed|Done)|^[[:space:]]*$' | head -n 1 | tr '\t' ' ' | cut -c1-200`
[ -n "$first" ] || first="ocvalidate returned $r"
echo "OCV${T}1${T}$ver${T}$first"
[ -n "${EFI5920G_PLAN_ONLY:-}" ] && exit 0
[ "${OCV_LINE_ONLY:-}" = 1 ] && { printf '%s\n' "$out" | head -n 40 >&2; exit 1; }
printf '%s\n' "$out" | head -n 40
if [ "${EFI5920G_OCV_FORCE:-}" = 1 ] || [ "${EFI5920G_ANSWER_OCV_FORCE:-}" = yes ]; then exit 0; fi
echo "@@ASK OCV_FORCE OpenCore's checker (ocvalidate) found errors in this config: $first. Install it anyway?"
if [ -n "$B" ] && [ -f "$B" ]; then cp -p "$B" "$C"; fi
exit 1

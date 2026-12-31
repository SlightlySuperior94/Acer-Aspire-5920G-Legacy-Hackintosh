#!/bin/sh
# tiger-1011-undo.command 1.3 (tiger1011-cmd-1, 31 Dec 2026)
#
# A way back for the Mac OS X 10.4.11 Combo Update on an Intel Tiger.
#
#   make             In the running Tiger (10.4.4 - 10.4.10), as root, BEFORE the update: copies every file the update is
#                    going to replace into "/Tiger-1 backup/update-10.4.11" and notes which files the update will add.
#   undo <volume>    From ANOTHER system on the same computer, as root, after the update: takes the added files out and
#                    puts the copied files back, so the volume is the Tiger it was before the update.
#   list [<volume>]  No root: says what is there. Lines for other tools start with "@@".
#
# Exit 0 done, 1 failed (make: no backup was kept; undo: read the message), 3 can't be done here.
# The list of paths beside this script holds only the names of the update's files; nothing of Apple's is in here.
# It never deletes a backup: an older one is moved aside. undo removes only the files named in the backup's own
# added.txt and Tiger's driver cache, and moves the update's receipt and the files the update left for its first
# start into the backup folder. If more was installed after the update, undo refuses ("undo <volume> force" goes on).
# 1.1: Apple locks boot.efi (the uchg flag), and neither rm nor ditto replaces a locked file: 1.0 stopped there with
# the added files already out (test machine, 31 Dec 2026). The undo now takes the lock off every locked file or
# folder it is going to replace or take out before it changes anything, and locks again what it put back. An undo
# that was stopped half way can be run again and finishes.
# 1.2: make frees its own room. It first clears what an earlier make that failed or was stopped left behind (never a
# finished backup). If the disk is still too full, it deletes Tiger's sleep image (/private/var/vm/sleepimage, as big
# as the memory), which the owner allowed on 31 Dec 2026. Sleep still works without it: 10.4's kernel (xnu-792,
# IOPolledFileOpen) opens the file with O_CREAT, finds it under 1 MB and sleeps without writing an image. Mac OS X
# sets the full file up again by itself when the Energy Saver settings are next applied (a restart does that).
# 1.3: undo also deletes the kernel cache. The one 10.4.11 made made OpenCore take the disk for 10.4.11, so its patch
# for the T9300 was missing in the 10.4.10 kernel, which then restarted again and again (seen in the test machine).
# Bash 2.05 (Tiger) and later: no [[ ]], no +=, no arrays.

PATH=/bin:/usr/bin:/sbin:/usr/sbin; export PATH
HERE="$(cd "$(dirname "$0")" && pwd)"
PATHS="$HERE/combo-10.4.11-paths.txt.gz"
NAME="Tiger-1 backup/update-10.4.11"
RECEIPT="Library/Receipts/MacOSXUpdCombo10.4.11Intel.pkg"
SLEEPIMAGE=/private/var/vm/sleepimage
NEED_KB=2500000        # about 1 GB for the copy and 1 GB for the update itself, with room to spare

say() { echo "$*"; }
die() { code="$1"; shift; echo "@@FAIL $*"; echo "$*" >&2; exit "$code"; }
vers() { defaults read "$1/System/Library/CoreServices/SystemVersion" "$2" 2>/dev/null; }
is_root() { [ "$(id -u)" = 0 ]; }
free_kb() { df -k / | awk 'NR==2 {print $4}'; }

state() {   # state <backup folder>: none | partial | ready | undone
	if [ ! -d "$1" ]; then echo none
	elif [ -f "$1/undone" ]; then echo undone
	elif [ -f "$1/complete" ]; then echo ready
	else echo partial; fi
}

do_list() {
	v="${1:-/}"
	b="$v/$NAME"
	s="$(state "$b")"
	say "@@STATE $s"
	say "@@VOLUME $(vers "$v" ProductVersion) $(vers "$v" ProductBuildVersion)"
	case "$s" in
	none) say "No backup for the 10.4.11 update on this volume." ;;
	partial) say "A backup was started but not finished. It can't be used." ;;
	ready) say "Backup made from $(sed -n 's/^from: //p' "$b/info.txt") on $(sed -n 's/^date: //p' "$b/info.txt"). The update can be undone from another system." ;;
	undone) say "The 10.4.11 update was undone with this backup." ;;
	esac
	return 0
}

do_make() {
	is_root || die 3 "The backup needs an administrator's rights (run it with sudo)."
	[ -f "$PATHS" ] || die 1 "The list of the update's files is missing beside this script."
	pv="$(vers "" ProductVersion)"; bv="$(vers "" ProductBuildVersion)"
	case "$pv" in
	10.4.4|10.4.5|10.4.6|10.4.7|10.4.8|10.4.9|10.4.10) ;;
	10.4.11) die 3 "This Tiger is already 10.4.11: there is nothing left to back up." ;;
	*) die 3 "This is not Mac OS X 10.4.4 - 10.4.10 (it is '$pv'): no backup made." ;;
	esac
	[ "$(uname -m)" = i386 ] || die 3 "This is not an Intel Tiger: no backup made."
	b="/$NAME"
	if [ "$(state "$b")" = ready ] && [ "$(sed -n 's/^from: //p' "$b/info.txt")" = "$pv $bv" ]; then
		say "@@DONE already"; say "The backup of $pv ($bv) is already there."; return 0
	fi
	for old in "$b".making.*; do
		[ -d "$old" ] || continue
		case "$old" in *.failed) ;; *) kill -0 "${old##*.}" 2>/dev/null && continue ;; esac
		say "Clearing what an unfinished backup left behind ..."
		rm -rf "$old"
	done
	free="$(free_kb)"
	case "$free" in ''|*[!0-9]*) die 1 "Could not read the free space of the start-up disk." ;; esac
	if [ "$free" -lt "$NEED_KB" ] && [ -f "$SLEEPIMAGE" ] && [ ! -h "$SLEEPIMAGE" ]; then
		say "The disk is too full ($((free / 1024)) MB free). Deleting the sleep image ($(du -k "$SLEEPIMAGE" | awk '{print int($1 / 1024)}') MB); Mac OS X makes a new one by itself ..."
		rm -f "$SLEEPIMAGE"; sync
		n=0; while free="$(free_kb)"; [ "$free" -lt "$NEED_KB" ] && [ "$n" -lt 24 ]; do sleep 5; n=$((n + 1)); done	# the space can come back a minute late
		case "$free" in ''|*[!0-9]*) die 1 "Could not read the free space of the start-up disk." ;; esac
	fi
	[ "$free" -ge "$NEED_KB" ] || die 1 "Not enough free space for the backup and the update: $((free / 1024)) MB free, $((NEED_KB / 1024)) MB needed."
	mkdir -p "/Tiger-1 backup" || die 1 "Could not make the folder 'Tiger-1 backup'."
	t="$b.making.$$"
	mkdir "$t" "$t/root" || die 1 "Could not make the backup folder."
	gzip -dc "$PATHS" > "$t/all.txt" || { mv "$t" "$t.failed"; die 1 "Could not read the list of the update's files."; }
	[ "$(wc -l < "$t/all.txt")" -gt 30000 ] || { mv "$t" "$t.failed"; die 1 "The list of the update's files is cut short."; }
	say "Looking at the $(wc -l < "$t/all.txt" | tr -d ' ') files of the update ..."
	(cd / && while IFS= read -r p; do
		if [ -e "$p" ] || [ -h "$p" ]; then echo "$p" >&3; else echo "$p" >&4; fi
	done < "$t/all.txt" 3> "$t/have.txt" 4> "$t/added.txt")
	say "Copying the $(wc -l < "$t/have.txt" | tr -d ' ') that are on this disk now (a few minutes) ..."
	(cd / && tar -c -f - --no-recursion -T "$t/have.txt" 2> "$t/tar-read.txt") | (cd "$t/root" && tar -x -p -f - 2> "$t/tar-write.txt")
	miss=0
	[ ! -s "$t/tar-write.txt" ] || { miss=1; echo "(tar could not write: $(head -1 "$t/tar-write.txt"))" >> "$t/missing.txt"; }
	while IFS= read -r p; do
		if [ ! -e "$t/root/$p" ] && [ ! -h "$t/root/$p" ]; then miss=$((miss + 1)); echo "$p" >> "$t/missing.txt"; fi
	done < "$t/have.txt"
	for f in mach_kernel System/Library/CoreServices/SystemVersion.plist System/Library/CoreServices/boot.efi; do
		[ -f "/$f" ] || continue
		cmp -s "/$f" "$t/root/$f" || { miss=$((miss + 1)); echo "./$f (differs)" >> "$t/missing.txt"; }
	done
	if [ "$miss" -ne 0 ]; then
		mv "$t" "$t.failed"
		die 1 "The backup is not complete ($miss files could not be copied). Do not update yet."
	fi
	{
		echo "from: $pv $bv"
		echo "date: $(date '+%Y-%m-%d %H:%M:%S')"
		echo "kept: $(wc -l < "$t/have.txt" | tr -d ' ')"
		echo "added-by-update: $(wc -l < "$t/added.txt" | tr -d ' ')"
		if [ -e "/$RECEIPT" ]; then echo "receipt: was there"; else echo "receipt: was not there"; fi
		echo "tool: tiger-1011-undo.command 1.3"
	} > "$t/info.txt"
	[ ! -e "$b" ] || mv "$b" "$b.older.$$" || { mv "$t" "$t.failed"; die 1 "Could not move the older backup aside."; }
	mv "$t" "$b" || die 1 "Could not put the backup in place."
	touch "$b/complete"
	sync
	say "@@DONE made"
	say "Backup of $pv ($bv) made in '$b' ($(du -sk "$b/root" | awk '{print int($1 / 1024)}') MB). The 10.4.11 update can be undone from another system."
	return 0
}

# unlock <flag>: takes the flag off every file or folder of the volume that the undo replaces (it is in the backup) or
# takes out (it is in added.txt). Only the top folders the backup holds are looked through. The names are kept in
# undo-locked-<flag>.txt, also over a second run, for locking them again. Needs v and b.
unlock() {
	for top in "$b/root"/* "$b/root"/.[!.]*; do
		[ -e "$top" ] || [ -h "$top" ] || continue
		[ -e "$v/${top##*/}" ] || continue
		find "$v/${top##*/}" -xdev -flags "+$1" -print 2>/dev/null
	done > "$b/undo-flagged.tmp"
	bad=0
	while IFS= read -r f; do
		rel="${f#$v/}"
		[ -h "$f" ] && continue
		if [ -e "$b/root/$rel" ] || [ -h "$b/root/$rel" ] || grep -q -x -F "./$rel" "$b/added.txt"; then
			if chflags "no$1" "$f"; then echo "$rel" >> "$b/undo-locked-$1.txt"; else say "Still locked: $f"; bad=1; fi
		fi
	done < "$b/undo-flagged.tmp"
	rm -f "$b/undo-flagged.tmp"
	return $bad
}

do_undo() {
	v="$1"
	[ -n "$v" ] || die 3 "Say which volume: undo <volume>"
	is_root || die 3 "Undoing the update needs an administrator's rights (run it with sudo)."
	[ -d "$v/System/Library/CoreServices" ] || die 3 "'$v' holds no Mac OS X."
	v="$(cd "$v" && pwd -P)"
	[ "$v" != "/" ] || die 3 "The update can't be undone from the Tiger it was installed on. Start another system first."
	b="$v/$NAME"
	case "$(state "$b")" in
	ready) ;;
	undone) die 3 "The update on this volume was already undone." ;;
	*) die 3 "There is no complete backup on this volume: nothing was changed." ;;
	esac
	from="$(sed -n 's/^from: //p' "$b/info.txt")"
	now="$(vers "$v" ProductVersion)"
	# an undo that stopped half way may already have put the old version file back: it goes on all the same
	[ "$now" = 10.4.11 ] || [ -f "$b/undo-started" ] || die 3 "This volume is '$now', not 10.4.11: the update is not on it, nothing was changed."
	later="$(find "$v/Library/Receipts" -maxdepth 1 -name '*.pkg' -newer "$b/complete" ! -name 'MacOSXUpdCombo10.4.11Intel.pkg' 2>/dev/null | head -5)"
	if [ -n "$later" ] && [ "$2" != force ]; then
		say "$later"
		die 3 "More was installed after the 10.4.11 update (see above). Undoing only the update would mix old and new files: nothing was changed."
	fi
	[ -f "$b/root/mach_kernel" ] && [ -f "$b/added.txt" ] || die 1 "The backup is damaged: nothing was changed."
	vsdbutil -a "$v" >/dev/null 2>&1      # owners must count on this volume, or the files come back with the wrong owner
	say "Looking for locked files ..."
	for fl in uchg schg; do
		unlock "$fl" || die 1 "A locked file could not be unlocked ($fl, see above). Nothing else was changed by this run."
	done
	touch "$b/undo-started"
	say "Taking out the files the update added ..."
	: > "$b/undo-dirs.txt"
	n=0
	while IFS= read -r p; do
		case "$p" in ./*) ;; *) continue ;; esac
		case "$p/" in */../*) continue ;; esac
		f="$v/${p#./}"
		if [ -h "$f" ] || [ -f "$f" ]; then rm -f "$f" && n=$((n + 1))
		elif [ -d "$f" ]; then echo "$f" >> "$b/undo-dirs.txt"; fi
	done < "$b/added.txt"
	sort -r "$b/undo-dirs.txt" | while IFS= read -r d; do rmdir "$d" 2>/dev/null; done
	say "Putting back the files from before the update (a few minutes) ..."
	ditto "$b/root" "$v" || die 1 "Not every file could be put back. Run the undo again before starting this Tiger."
	for fl in uchg schg; do      # lock again what was locked and came back (boot.efi)
		[ -s "$b/undo-locked-$fl.txt" ] || continue
		while IFS= read -r rel; do
			[ -h "$v/$rel" ] && continue
			[ -e "$v/$rel" ] && [ -e "$b/root/$rel" ] && chflags "$fl" "$v/$rel"
		done < "$b/undo-locked-$fl.txt"
	done
	if grep -q '^receipt: was not there' "$b/info.txt" && [ -e "$v/$RECEIPT" ]; then
		mv "$v/$RECEIPT" "$b/receipt-of-the-update.pkg"
	fi
	# The update leaves some files (dyld, libSystem, loginwindow, /sbin) in /System/InstallAtStartup and moves them into
	# place at its first start. If that start never got that far they would go into the old system now: set them aside.
	if [ -e "$v/System/InstallAtStartup" ]; then
		mv "$v/System/InstallAtStartup" "$b/InstallAtStartup-of-the-update" || die 1 "Files the update left for its first start could not be set aside. Run the undo again before starting this Tiger."
	fi
	rm -f "$v/System/Library/Extensions.mkext" "$v/System/Library/Extensions.kextcache" "$v"/System/Library/Caches/com.apple.kernelcaches/kernelcache.*
	touch "$v/System/Library/Extensions"
	back="$(vers "$v" ProductVersion) $(vers "$v" ProductBuildVersion)"
	[ "$back" = "$from" ] || die 1 "The volume says '$back' after the undo, not '$from'. Run the undo again before starting this Tiger."
	cmp -s "$b/root/mach_kernel" "$v/mach_kernel" || die 1 "The kernel did not come back. Run the undo again before starting this Tiger."
	rm -f "$b/undo-started"
	touch "$b/undone"
	sync
	say "@@DONE undone"
	say "This volume is Mac OS X $from again ($n added files taken out). Its first start takes longer: Tiger builds its driver cache again."
	return 0
}

case "$1" in
make) do_make ;;
undo) do_undo "$2" "$3" ;;
list|'') do_list "$2" ;;
*) echo "usage: $0 make | undo <volume> | list [<volume>]" >&2; exit 3 ;;
esac

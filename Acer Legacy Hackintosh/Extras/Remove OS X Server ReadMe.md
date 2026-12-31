# Remove OS X Server.command — notes

Removes OS X Server (Server.app 3.x for 10.9 Mavericks) from the Mavericks
volume of the Acer Aspire 5920G so collabd stops keeping it awake. Everything
is moved (never deleted) into
`<target>/Library/Application Support/Acer5920G/removed-os-x-server-<YYYYmmdd-HHMMSS>/`
with a generated `restore.command`. Log: `<target>/Library/Logs/Acer5920G/remove-os-x-server.log`.

## What it moves, and where each item comes from

| Item | Status | Source |
|---|---|---|
| `/Applications/Server.app` (any app in /Applications that has `Contents/ServerRoot`) | Verified | Apple, "Remove OS X Server" (Advanced Administration 4.0) https://help.apple.com/advancedserveradmin/mac/4.0/en.lproj/apd9567D317-D492-405A-B118-1F9EE2CD78FA.html ; ServerRoot layout: krypted, https://krypted.com/tag/mavserver |
| `/Library/Server` | Verified | Apple page above; Eclectic Light https://eclecticlight.co/2016/06/22/how-to-uninstall-os-x-server-5/ ; MacRumors https://forums.macrumors.com/threads/uninstall-os-x-mavericks-server.1660203/ |
| `/Library/Preferences/com.apple.serverd.plist`, `com.apple.servermgrd.plist` | Verified | Apple page above |
| `/Library/Preferences/com.apple.servermgr_*.plist` | Inferred (Eclectic Light says "com.apple items containing server or servermgr"; the script narrows that to `servermgr_*` so OS files such as `com.apple.smb.server.plist` and `com.apple.AppleFileServer.plist` are never caught) | Eclectic Light |
| `/private/var/servermgrd` | Verified | Eclectic Light |
| `/private/var/db/.ServerSetupDone` | Verified | Eclectic Light |
| `/private/var/db/receipts/com.apple.pkg.Server*` | Inferred (standard receipt location; moved only if present) | — |
| `/Library/LaunchDaemons`, `/Library/LaunchAgents` plists whose text contains `/Server.app/` | Inferred, found by content not by name | — |
| `/private/etc/paths.d`, `/private/etc/manpaths.d` files containing `/Server.app/` | Inferred, found by content | — |
| launchd `overrides.plist` (`/private/var/db/launchd.db/com.apple.launchd/`) keys whose names match Server job names (`com.apple.collabd`, `com.apple.servermgrd`, `com.apple.xcsd`, `org.postgresql.postgres_server`, … taken from the plist file names in `ServerRoot/System/Library/LaunchDaemons|LaunchAgents` and from the outside plists above) | Inferred. The file is copied to the backup whole, then only those keys are deleted with PlistBuddy. restore.command copies the original back | — |

The script doesn't hard-code the job names. It reads them from the Server.app on the disk, so a 3.0, 3.1 or 3.2 layout all work. A name that OS X itself also ships (a `<name>.plist` in the target's `/System/Library/LaunchDaemons` or `/System/Library/LaunchAgents`, for example `org.openldap.slapd`) is skipped: it is not stopped, not unloaded, and its overrides key is kept. The skipped names are listed to the user. Whether real Server 3 ships such names is not verified (no listing of ServerRoot's jobs was found).

Not touched, and named to the user in the "Left alone on purpose" text:
- Open Directory master data (`/private/var/db/openldap`, `/private/var/db/krb5kdc`, `/Library/Preferences/OpenDirectory`). Server creates it, but OS X parts use those places, so the script leaves it. (Inferred.)
- Service data that the owner moved to another disk with Server's "Storage" setting. The script never touches another volume.
- AFP/SMB file-sharing settings that `serveradmin stop` changes. restore.command doesn't switch them back; the owner uses System Preferences > Sharing.

Also not touched: the `_` service users and groups Server made (e.g. `_devicemgr`, `_xcsbuildagent`, `_teamsserver`; these names are inferred). The script mentions them and leaves them in place. It doesn't touch user home folders either, because no source shows a Server-only path in a home folder, and it never touches `/System` or any other volume.

Services on the running 10.9 system are stopped first: `serveradmin list`, then `serveradmin stop <each>` (Server's own serveradmin in ServerRoot/usr/sbin), then `launchctl unload <plist>` and `launchctl remove <label>` for every Server job. `bootout` is a 10.10+ command, so the script doesn't use it on 10.9.

Couldn't be reached: Apple Discussions threads (they redirect to support.apple.com), so nothing comes from them.

## Test hooks (kept in the script)
- `--dry-run` or `REMOVE_SERVER_DRY_RUN=1`: lists the items and changes nothing. It doesn't need sudo.
- `REMOVE_SERVER_TEST_ROOT=<folder>`: treats `<folder>` as `/`. The "running OS" is read from its SystemVersion.plist, and other disks are listed from `<folder>/Volumes`. In this mode the script skips sudo and never calls launchctl or serveradmin (it prints "(test) would stop …"). restore.command skips sudo when this variable is set.

Safety rules added after review (v1.1):
- A chosen disk whose path contains `|`, `*`, `?`, `[`, `]`, a tab or a line break is refused (exit 2). The user is told to rename it in Disk Utility.
- The item list uses a TAB separator, and the script skips any item whose name holds a tab or line break.
- The relative path is cut off by length (awk `substr`), not by pattern. Before each move the script checks again that the item lies under the chosen disk, that `disk + rel` equals the item, and that rel starts with `/`.
- In a dry run without root, if the launchd overrides file can't be read, the script says so ("the real run may list a few more").
- The awk fallback for overrides keeps the original file and counts an error if its output has no `</plist>`. restore.command reads its list with `IFS= read -r`, so a trailing space in a name survives.

Exit codes: 0 done / nothing found / dry run, 1 error, 2 refused (no 10.9 volume or a bad choice), 3 cancelled.

## What was tested (v1.1): `tests/run-all.sh`, 36 checks, all pass
`tests/run-all.sh` rebuilds fresh fake disks under `tests/w/` on every run. It covers the earlier sandbox cases and every case the reviewer used:
- bash -n, and no bash-3-only syntax.
- Running 10.9 (`root109`): the dry run lists 12 items plus the overrides file and changes nothing, and the decoys are not listed. "no" gives exit 3. "yes" gives exit 0, removes only Server's override keys and writes the log. restore.command gives back an identical tree (names and md5), including a receipt whose name ends in a space.
- Running 10.11 with volumes: picking 7 gives exit 2. Picking 1 + yes cleans only Mavericks and leaves "El Capitan Spare" identical. A second run says nothing to do (exit 0). With no 10.9 volume the script refuses (exit 2).
- Reviewer's cases: the name "Maverick HD" works and restores identically (t_sp). With two 10.9 volumes and the second picked, "Mav A" is untouched; when `/Library/Server` is a link to a Data volume, only the link moves and the data stays put (t_two). The names "Mac|HD", "Mav*", "Mav [old]" and "Mav?" are each refused with exit 2, nothing changes, and no sibling folder (`Volumes/Mac`, `Mav**`) is touched or created (t_pipe, t_st, t_br). When ServerRoot ships `org.openldap.slapd` and OS X has the same job, the name is listed as left alone, isn't stopped, and its override stays (t_lbl).
- A one-line `<dict>` in overrides.plist (awk fallback): the file is kept byte-identical, the error is reported, exit 1.
- Dry run as user `nobody`, with the launchd.db folder closed: the script warns that the start-up switch list couldn't be read (test disk bind-mounted at /mnt in a private mount namespace).
- Running 10.9 with TP empty (the owner's real case): the fake disk is the `/` of a chroot in a private mount namespace, with no test variable set. The script picks "/", runs the real stop path (launchctl and the fake serveradmin; launchctl is missing on Linux, so it fails quietly), moves everything, and its restore.command gives back an identical tree. The real host stays untouched.

## Earlier tests (v1.0, Linux bash 5.2, sandbox built by `sandbox/make-sandbox.sh`)
- `bash -n` passes, and a grep finds no `[[`, `+=`, `mapfile`, `local -n`, `$'..'`, `<<<` or brace ranges. I haven't run it on a real bash 2.05 or a real Mac.
- `root109` (fake running 10.9.5): the dry run listed 11 items plus 2 override keys and the file tree didn't change. It left alone the decoys `com.apple.smb.server.plist`, `com.apple.AppleFileServer.plist`, the Safari receipt, a non-Server LaunchDaemon, `paths.d/other` and the `com.apple.screensharing` override.
- Typing "no" exits with code 3 and changes nothing.
- Typing "yes" moved everything into the backup with the same relative paths, removed only the Server override keys, wrote the log and restore.command, and exited with 0.
- restore.command: after "yes", the file list was identical to before and overrides.plist was byte-identical.
- `root1011` (fake running 10.11.6 with Volumes/Mavericks 10.9.5, a Volumes/"El Capitan Spare" 10.11.6 that also holds Server files, and a "Macintosh HD" symlink): only Mavericks was offered. Pick 7 exits with code 2. Pick 1 + yes cleaned only Mavericks, said nothing needed stopping, and left the other volume and the running root unchanged. A second run reported "not found" and exited with 0.
- A fake 10.11 with no 10.9 volume is refused with exit code 2.
- Still not tested (v1.1 too): real bash 2.05; a real Mac's launchctl/serveradmin/PlistBuddy behaviour, a binary-format overrides.plist (PlistBuddy handles that on a real Mac; the awk fallback is only for the XML test files), and sudo.

## v1.2 (10 Dec 2026)
- An item that Server deletes itself while it stops (seen: `/private/var/db/.ServerSetupDone` on 10.9.5) is reported as "already gone" instead of an error. Tested on a fake disk (`REMOVE_SERVER_TEST_ROOT`) with the marker removed after step 1: rc 0, "already gone", no ERROR. The other v1.1 checks (`tests/run-all.sh`) live in the cloud sandbox and were not rerun here.

# legacypatchd (engine `auto` verb, from bin/legacypatch 0.4.0 a5afc7df)

Install (Extras step: macOS 11+ when root patches are wanted, and 10.9 when mf-wanted.txt is written; root:wheel 644): `/Library/LaunchDaemons/org.aspire5920g.legacypatchd.plist`. Engine + lpdata.txt + payload DMG go in `/Library/Application Support/LegacyPatch/`.

Runs once per start-up (RunAtLoad, no KeepAlive, no timers, no polling), so it never holds the Mac awake. A macOS update always needs a restart, and that start-up runs it.

`legacypatch auto`:
1. Pref `AutoRepatch` in /Library/Preferences/org.aspire5920g.legacypatch.plist: 0 = Off (stop), 1 = Automatically, 2 = Ask (the default when the key is missing, since 0.4.0, after kgp OCLP-CustoMac 3.0.2).
2. No `/Library/Application Support/LegacyPatch/wanted.txt` (written by `patch`, deleted by `unpatch`): stop. So a Mac the user reverted is never re-patched.
3. Marker present (patched for this build): if `RemoveUnusedKDKs` is not 0, delete the KDKs in /Library/Developer/KDKs other than the one this build uses. Stop.
4. Otherwise `repatch-after-update` with the same --only/--skip/--add/--launchpad the user chose. In Ask mode it stops before patching and prints `LP:needs_patch=1` + `LP:result=waiting for the user (AutoRepatch = Ask)`; the menu app then shows "Root patches are missing after the update" with Patch Now… (opens the pane's Patches page). A `firstboot=1` line in wanted.txt (written by the EFI installers when the user ticked root patches at install time) skips the question once; the next `patch` rewrites wanted.txt without it. If requirements fail (e.g. KDK for the new build missing), nothing changes and the reason is in the check_ lines.

Output (LP: lines) goes to `/Library/Application Support/LegacyPatch/last-auto.txt`. The menu app reads it for its notice: `LP:result=patched - restart to finish` → "Root patches re-applied. Restart to finish."; `LP:result=not ready: …` → "Root patches need attention" + a button that opens the pane section. Full log: /Library/Logs/LegacyPatch.log.

`legacypatch status` also prints `LP:needs_patch=1` whenever wanted.txt exists and this build has no marker, so the menu app and pane can show the notice at any time.

Since 0.4.1, `auto` first runs `mf wanted` when /Library/Application Support/LegacyPatch/mf-wanted.txt exists: the queued root-scope Mavericks Forever items are applied once (already-applied ones skipped). User-scope items are applied by the menu app running `legacypatch mf wanted` as the user at log-in.

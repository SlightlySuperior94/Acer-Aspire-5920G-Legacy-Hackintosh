/* made by build/legacypatch/stage/make_lp_put.py: do not edit. LP_PUT defines the list and lp_put() for the root shell. */
#define LP_PUT "LP_LIST='" \
	"8d074e0a2d1f8bfab74ff05d9fb7e622ae2a6678d2ed9a04c54b2da4929487d3:legacypatch/legacypatch " \
	"a41e62a597ec2f99440a6a0e293f0892febe310caee620e5a8851a82365453ea:legacypatch/legacypatch.x86_64 " \
	"7ea4e5ed13df51c9fe03b78533fb66aff325cea95da757e28b41e015c9bae2a7:legacypatch/kdk-local.command " \
	"c0c419da0a8c6ca9368fa4769663a2e104187a3bef87d3aa688e722f8c97d556:OCLP/lpdata.txt " \
	"603ea0d447336452089ff5ec312a6c973b927aeb064d3902bae1a4ce2ef1682c:MF/mfdata.txt " \
	"2dc762089c27ada0c3acab6c5f4b63f5cf4c9fb3b39dac4b0ed3ea9a2ee1f8aa:OCLP/LegacyPatch-Payloads.dmg" \
	"'; " \
	"lp_put() { " \
	"_d=${2:-/Library/Application Support/LegacyPatch}; while [ \"$_d\" != \"${_d%/}\" ]; do _d=${_d%/}; done; _b=${_d%/*}; _say='  root patches:'; " \
	"case \"$LP_LIST\" in *:legacypatch/legacypatch.x86_64*) ;; *) echo \"$_say this installer has no list of its patch files\"; return 1;; esac; " \
	"for _x in \"$_b\"/.legacypatch.??????; do if [ -d \"$_x\" ] && [ ! -L \"$_x\" ] && [ -O \"$_x\" ] && [ -n \"$(/usr/bin/find \"$_x\" -prune -mmin +60 2>/dev/null)\" ]; then /bin/rm -rf \"${_x:?}\"; fi; done; " \
	"if [ -L \"$_d\" ]; then echo \"$_say $_d is a link, so nothing was put there\"; return 1; fi; " \
	"/bin/mkdir -p \"$_d\" || { echo \"$_say cannot make $_d\"; return 1; }; " \
	"/usr/bin/chflags nouchg,noschg \"$_d\" 2>/dev/null; " \
	"/usr/sbin/chown root:wheel \"$_d\" && /bin/chmod 755 \"$_d\" || { echo \"$_say cannot take over $_d; it may be locked\"; return 1; }; " \
	"/bin/chmod -N \"$_d\" 2>/dev/null; " \
	"if [ \"$(/bin/ls -lde \"$_d\" | /usr/bin/awk 'END { print NR }')\" != 1 ]; then echo \"$_say cannot clear the access list of $_d, so others could change it\"; return 1; fi; " \
	"for _n in wanted.txt mf-wanted.txt last-auto.txt; do " \
	"_x=$_d/$_n; if [ ! -e \"$_x\" ] && [ ! -L \"$_x\" ]; then continue; fi; " \
	"if [ -d \"$_x\" ] && [ ! -L \"$_x\" ]; then echo \"$_say $_x is a folder where a file belongs. Move it away and try again.\"; return 1; fi; " \
	"if [ -f \"$_x\" ] && [ ! -L \"$_x\" ] && [ \"$(/bin/ls -ldn \"$_x\" | /usr/bin/awk '{ print $2 \":\" $3 }')\" = 1:0 ]; then " \
	"/bin/chmod -N \"$_x\" 2>/dev/null; /bin/chmod 644 \"$_x\"; " \
	"else " \
	"/usr/bin/chflags -h nouchg,noschg \"$_x\" 2>/dev/null; " \
	"/bin/rm -f \"${_x:?}\" || { echo \"$_say cannot remove the old $_x\"; return 1; }; " \
	"fi; " \
	"done; " \
	"_t=$(/usr/bin/mktemp -d \"$_b/.legacypatch.XXXXXX\") && [ -d \"$_t\" ] || { echo \"$_say cannot make a work folder in $_b\"; return 1; }; " \
	"/bin/chmod 700 \"$_t\"; /bin/chmod -N \"$_t\" 2>/dev/null; _ok=1; " \
	"for _p in $LP_LIST; do " \
	"_h=${_p%%:*}; _f=${_p#*:}; _n=${_f##*/}; " \
	"if [ ! -f \"$1/$_f\" ]; then echo \"$_say $_f is missing\"; _ok=0; break; fi; " \
	"/bin/cp \"$1/$_f\" \"$_t/$_n\" || { echo \"$_say copying $_f failed\"; _ok=0; break; }; " \
	"_g=$(/usr/bin/env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin /usr/bin/shasum -a 256 < \"$_t/$_n\"); " \
	"if [ \"${_g%% *}\" != \"$_h\" ]; then echo \"$_say $_f is not the file this installer came with, so nothing was installed. Download it again and try again.\"; _ok=0; break; fi; " \
	"case \"$_n\" in *.dmg) echo \"$_h  $_n\" > \"$_t/${_n%.dmg}.SHA256SUMS\";; esac; " \
	"done; " \
	"if [ $_ok = 1 ]; then " \
	"/bin/chmod -N \"$_t\"/* 2>/dev/null; /usr/bin/env -i PATH=/usr/bin:/bin:/usr/sbin:/sbin /usr/bin/xattr -c \"$_t\"/* 2>/dev/null; " \
	"/usr/sbin/chown root:wheel \"$_t\"/* && /bin/chmod 644 \"$_t\"/* && /bin/chmod 755 \"$_t/legacypatch\" \"$_t/legacypatch.x86_64\" \"$_t/kdk-local.command\" || { echo \"$_say cannot set the owner of the new files\"; _ok=0; }; " \
	"fi; " \
	"if [ $_ok = 1 ]; then for _x in \"$_t\"/*; do " \
	"_n=${_x##*/}; if [ -d \"$_d/$_n\" ] && [ ! -L \"$_d/$_n\" ]; then echo \"$_say $_d/$_n is a folder where a file belongs, so nothing was installed. Move it away and try again.\"; _ok=0; break; fi; " \
	"done; fi; " \
	"if [ $_ok = 1 ]; then for _x in \"$_t\"/*.* \"$_t/legacypatch\"; do " \
	"_n=${_x##*/}; /usr/bin/chflags -h nouchg,noschg \"$_d/$_n\" 2>/dev/null; " \
	"if [ -L \"$_d/$_n\" ]; then /bin/rm -f \"${_d:?}/${_n:?}\"; fi; " \
	"/bin/mv -f \"$_x\" \"$_d/$_n\" || { echo \"$_say putting $_n into $_d failed; an older copy may be locked\"; _ok=0; break; }; " \
	"done; fi; " \
	"/bin/rm -rf \"${_t:?}\"; [ $_ok = 1 ]; " \
	"}; "

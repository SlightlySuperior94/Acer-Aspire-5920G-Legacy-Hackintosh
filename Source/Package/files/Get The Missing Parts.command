#!/bin/bash
# Get The Missing Parts.command - Acer Legacy Hackintosh
# Some drivers and pictures may not be handed on in this download (Apple's own drivers, or no licence that allows it).
# This gets the ones with a public source from that source, checks each one (SHA-256), puts them where they belong and
# switches them on in every set-up that uses them. Then it does the same with whatever you put in "Missing Parts/My Own
# Parts". Nothing outside this folder is changed. Run it as often as you like. Works on Mac OS X 10.4 to macOS 26.
#   options: --own-only (download nothing)
cd "`dirname "$0"`" || exit 1
TOP=`pwd`; MP="$TOP/Missing Parts"; OWN="$MP/My Own Parts"
say() { echo "$@"; }
stop() { echo; echo "$@"; echo; [ -t 0 ] && { printf "Press Return to close. "; read x; }; exit 1; }
[ -f "$MP/homes.tsv" ] && [ -d "$TOP/SIERRA-TAHOE" ] || stop "Keep this file in the Acer Legacy Hackintosh folder and open it there."
touch "$MP/.t" 2>/dev/null || stop "This folder can't be written to. Copy the whole Acer Legacy Hackintosh folder to your disk first, then open this again there."
rm -f "$MP/.t"
if [ -f "$TOP/net/netfetch.sh" ]; then . "$TOP/net/netfetch.sh"; nf_init "$TOP/net" || :; fi
W=`mktemp -d /tmp/missing-parts.XXXXXX` || stop "No temporary folder."
trap 'rm -rf "$W"' 0
T="`printf '\t'`"
sum() { shasum -a 256 "$1" 2>/dev/null | awk '{ print $1; exit }'; }

place() {   # place <part> <file or folder>: into every folder that needs it
    while IFS="$T" read part home; do
        [ "$part" = "$1" ] || continue
        [ -d "$TOP/$home" ] || continue
        rm -rf "$TOP/$home/$1.new"
        cp -R "$2" "$TOP/$home/$1.new" || return 1
        rm -rf "$TOP/$home/$1"
        mv "$TOP/$home/$1.new" "$TOP/$home/$1" || return 1
    done < "$MP/homes.tsv"
}

BAD=""
if [ "$1" != "--own-only" ]; then
    say "Getting the parts with a public source. This is about 30 MB."
    # kind <tab> name <tab> sha-256 <tab> address
    while IFS="$T" read kind name want url; do
        case "$kind" in kext|efi|pictures) ;; *) continue ;; esac
        if [ "$kind" = pictures ]; then f="$W/$name.zip"; else f="$W/`basename "$url"`"; fi
        printf "  %s ... " "$name"
        if ! curl -fsSL --retry 3 -o "$f" "$url"; then say "not reached"; BAD="$BAD
  $name  $url"; continue; fi
        if [ "$want" != - ] && [ "`sum "$f"`" != "$want" ]; then say "not the expected file, left out"; BAD="$BAD
  $name  $url"; continue; fi
        case "$kind" in
            efi) place "$name" "$f" && say ok ;;
            kext)
                rm -rf "$W/x"; mkdir "$W/x"
                unzip -qq -o "$f" -d "$W/x" >/dev/null 2>&1
                find "$W/x" -name .DS_Store -exec rm -f {} \; 2>/dev/null
                if [ -d "$W/x/$name" ]; then place "$name" "$W/x/$name" && say ok; else say "not in the archive"; BAD="$BAD
  $name  $url"; fi ;;
            pictures)
                rm -rf "$W/p"; mkdir "$W/p"
                unzip -qq -o "$f" "*/Resources/*" -d "$W/p" >/dev/null 2>&1
                R=`echo "$W"/p/*/Resources`; n=0; miss=0
                rm -rf "$W/Resources"
                while read h r; do
                    case "$h" in ""|\#*) continue ;; esac
                    if [ -f "$R/$r" ] && [ "`sum "$R/$r"`" = "$h" ]; then
                        mkdir -p "$W/Resources/`dirname "$r"`"; cp "$R/$r" "$W/Resources/$r"; n=$((n + 1))
                    else miss=$((miss + 1)); fi
                done < "$MP/pictures.txt"
                if [ "$miss" = 0 ] && [ "$n" -gt 0 ]; then
                    for t in . TIGER LEOPARD MOUNTAINLION-ELCAPITAN SIERRA-TAHOE; do
                        [ -d "$TOP/$t/EFI/OC" ] || continue
                        rm -rf "$TOP/$t/EFI/OC/Resources"; cp -R "$W/Resources" "$TOP/$t/EFI/OC/Resources"
                    done; say ok
                else say "$miss files are not the expected ones, left out"; BAD="$BAD
  $name  $url"; fi ;;
        esac
    done < "$MP/sources.tsv"
fi

for p in "$OWN"/*.kext "$OWN"/*.efi; do
    [ -e "$p" ] || continue
    n=`basename "$p"`
    if grep "^$n$T" "$MP/homes.tsv" >/dev/null; then place "$n" "$p" && say "  $n (yours) ... ok"
    else say "  $n (yours) ... no set-up uses a part with this name; see the list in Missing Parts/READ ME.txt"; fi
done

say "Switching on what is here in the set-ups..."
: > "$W/here"
sed '/^#/d' "$MP/homes.tsv" | cut -f1 | sort -u | while read part; do
    ok=1
    while IFS="$T" read a home; do
        [ "$a" = "$part" ] && [ -d "$TOP/$home" ] && [ ! -e "$TOP/$home/$part" ] && ok=0
    done < "$MP/homes.tsv"
    [ "$ok" = 1 ] && echo "$part" >> "$W/here"
done
sed '/^#/d' "$MP/parts.tsv" | cut -f1 | sort -u > "$W/configs"
N=0
while read c; do
    [ -f "$TOP/$c" ] || continue
    # every innermost <dict> is held back until its end; one that names a listed part gets Enabled by whether the part is here
    awk -F "$T" -v C="$c" '
        FILENAME == ARGV[1] { here[$1] = 1; next }
        FILENAME == ARGV[2] { if ($1 == C) want[$2] = 1; next }
        function flush(  i) { for (i = 1; i <= n; i++) print b[i]; n = 0 }
        function val(s) { sub(/^[ \t]*<string>/, "", s); sub(/<\/string>.*$/, "", s); return s }
        /<key>EnableJumpstart<\/key>/ { flush(); print; js = 1; next }
        js { js = 0; if ("apfs_aligned.efi" in want) sub(/<(true|false)\/>/, ("apfs_aligned.efi" in here) ? "<false/>" : "<true/>"); print; next }
        /<dict>/ { flush(); b[++n] = $0; hold = 1; next }
        !hold { print; next }
        { b[++n] = $0 }
        /<\/dict>/ {
            name = ""; e = 0
            for (i = 1; i < n; i++) {
                if (b[i] ~ /<key>(BundlePath|Path)<\/key>/) name = val(b[i + 1])
                if (b[i] ~ /<key>Enabled<\/key>/) e = i + 1
            }
            if (name in want && e) {
                p = name; sub(/\.kext\/.*$/, ".kext", p)
                sub(/<(true|false)\/>/, (p in here) ? "<true/>" : "<false/>", b[e])
            }
            if (name == "OpenHfsPlus.efi" && e && ("HfsPlusLegacy.efi" in want))      # one of the two, never both
                sub(/<(true|false)\/>/, ("HfsPlusLegacy.efi" in here) ? "<false/>" : "<true/>", b[e])
            flush(); hold = 0
        }
        END { flush() }' "$W/here" "$MP/parts.tsv" "$TOP/$c" > "$W/c" || continue
    [ -s "$W/c" ] || continue
    if ! cmp -s "$W/c" "$TOP/$c"; then cat "$W/c" > "$TOP/$c"; N=$((N + 1)); fi
done < "$W/configs"
say "  $N set-ups changed."
say
say "Still missing (see Missing Parts/READ ME.txt for each):"
sed '/^#/d' "$MP/homes.tsv" | cut -f1 | sort -u | while read part; do grep -x "$part" "$W/here" >/dev/null || say "  $part"; done
if [ -n "$BAD" ]; then stop "These could not be fetched. Open this again later, or get them by hand:$BAD"; fi
say
say "Done. Now open USB Installer Maker or Install Acer EFI."
[ -t 0 ] && { printf "Press Return to close. "; read x; }
exit 0

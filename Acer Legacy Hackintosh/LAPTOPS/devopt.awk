# devopt.awk - switch a config.plist to the picked device options (10 Dec 2026). POSIX awk: runs on the awk of
# every Mac OS X from 10.4. The config must be as build-unified.py wrote it (plistlib, sorted keys, tab indents),
# so run this BEFORE PlistBuddy touches the copy.
#   LC_ALL=C awk -v picks="wifi=bcm4311 bt=none" -f devopt.awk pass=1 config.plist pass=2 config.plist > new.plist
# What it changes (tools/devopts/devopts.py apply() is the same thing in Python; the gate compares the two):
#   - an entry whose Comment ends in " [opt <slot>=<a>,<b>]": Enabled = (the pick for <slot> is a or b);
#   - DeviceProperties > Add: "#opt <slot>=<a>,<b> <path>" keys hold each option's properties for <path>; the
#     plain <path> entry becomes the picked option's (or goes away when that option has none);
#   - NVRAM acer5920g-devices: the picks;
#   - NVRAM > Add > 7C436110: a "#opt-arg <slot>=<a>,<b> <argument>" key puts <argument> at the end of boot-args when the
#     pick for <slot> is a or b, and takes it out when not (devopts-4).
# A slot that is not in picks is left exactly as it is. Only tags the build wrote count (at the very end of a Comment).
# Exit 3, and the output must not be used: the file is not in the expected form (not XML, CR line ends, a tagged
# Comment that no Enabled follows, a tag outside a Comment, an odd Enabled or acer5920g-devices value, or no
# acer5920g-devices value at all), so nothing can claim picks that were not set.
BEGIN {
    n = split(picks, a, " ")
    for (i = 1; i <= n; i++) {
        j = index(a[i], "=")
        if (j > 1) pick[substr(a[i], 1, j - 1)] = substr(a[i], j + 1)
    }
    T3 = "\t\t\t"
    TB = "\t\t\t\t\t\t\t\t"; TB = TB TB TB TB
}
# Patterns are slow to set up in the awk of a Mac, so what can be compared is compared (formfast1). at: where the text begins
function whole(at, w) { return at && substr($0, at) == w && substr($0, 1, at - 1) == substr(TB, 1, at - 1) }     # tabs, then w, no more
function ends(w) { return substr($0, length($0) - length(w) + 1) == w }
function isstring(    i) {                     # tabs, <string>, anything, </string>: sets lead (the tabs) and body
    i = index($0, "<string>")
    if (!i || length($0) < i + 16 || !ends("</string>") || (lead = substr($0, 1, i - 1)) != substr(TB, 1, i - 1)) return 0
    body = substr($0, i + 8, length($0) - i - 16)
    return 1
}
function inlist(list, o,    k, m, b) {
    m = split(list, b, ",")
    for (k = 1; k <= m; k++) if (b[k] == o) return 1
    return 0
}
# the "[opt slot=list]" tag at the end of a Comment string line: sets tslot / tlist, returns 1
function tagged(line) { return index(line, " [opt ") && line ~ / \[opt [a-z0-9]+=[a-z0-9,.-]+\]<\/string>$/ }
function tag(line,    i, s, j) {
    if (!tagged(line)) return 0
    i = 0
    s = line
    while ((j = index(s, " [opt ")) > 0) { i += j; s = substr(s, j + 1) }
    s = substr(line, i + 6)                    # "slot=list]</string>"
    j = index(s, "=")
    tslot = substr(s, 1, j - 1)
    s = substr(s, j + 1)
    tlist = substr(s, 1, index(s, "]") - 1)
    return 1
}
function section(line) {
    if (index(line, "\t<key>") == 1) { inDP = (line == "\t<key>DeviceProperties</key>"); inAdd = 0 }
    else if (inDP && index(line, "\t\t<key>") == 1) inAdd = (line == "\t\t<key>Add</key>")
}
function keyname(line) { return substr(line, 9, length(line) - 14) }       # \t\t\t<key>NAME</key>
function flush(upto,    best, p) {             # print the picked entries whose path sorts before upto ("" = all)
    while (1) {
        best = ""
        for (p in chosen) if (!done[p] && (upto == "" || p < upto || p == upto) && (best == "" || p < best)) best = p
        if (best == "") return
        printf "%s<key>%s</key>\n%s", T3, best, chosen[best]
        done[best] = 1
    }
}
FNR == 1 && index($0, "<?xml") != 1 { bad = 1; exit }
index($0, "\r") && /\r$/ { bad = 1; exit }
{ kp = index($0, "<key>") }                   # where a key starts: 2 and 3 are the levels section() looks at, 0 is a value
# most lines are of no interest: neither a level section() looks at, nor in DeviceProperties > Add, nor inside something a rule
# below began (open). They leave here, before all the other tests.
!open && !inAdd && kp != 2 && kp != 3 {
    if (pass == 1) { if (!index($0, "opt")) next }
    else if (pass == 2 && !(kp && (index($0, "<key>Comment</key>") || index($0, "<key>boot-args</key>") || index($0, "<key>acer5920g-devices</key>")))) { print; next }
}
pass == 1 && kp && index($0, "#opt-arg ") && $0 ~ /^\t\t\t\t<key>#opt-arg [a-z0-9]+=[a-z0-9,.-]+ [^ <>&]+<\/key>$/ {     # a boot-argument switch
    s = substr($0, 19, length($0) - 24)       # what is between "<key>#opt-arg " and </key>
    j = index(s, "=")
    sl = substr(s, 1, j - 1)
    s = substr(s, j + 1)
    j = index(s, " ")
    if (sl in pick) { na++; aname[na] = substr(s, j + 1); awant[na] = inlist(substr(s, 1, j - 1), pick[sl]) }
}
pass == 1 {
    if (tagged($0)) ntag1++
    if (kp == 2 || kp == 3) section($0)
    if (!inAdd) next
    if (inAdd && index($0, "\t\t\t<key>") == 1) {
        k = keyname($0)
        cur = ""
        if (index(k, "#opt ") == 1 && k ~ /^#opt [a-z0-9]+=[a-z0-9,.-]+ /) {
            s = substr(k, 6)
            j = index(s, "=")
            sl = substr(s, 1, j - 1)
            s = substr(s, j + 1)
            j = index(s, " ")
            li = substr(s, 1, j - 1)
            pa = substr(s, j + 1)
            if (sl in pick) {
                own[pa] = 1
                if (inlist(li, pick[sl])) { cur = pa; chosen[pa] = "" }
            }
        }
        next
    }
    if (inAdd && cur != "" && index($0, T3) == 1) chosen[cur] = chosen[cur] $0 "\n"
    next
}
pass == 2 {
    if (kp == 2 || kp == 3) section($0)       # (the Add dict's own closing line is handled below)
    if (inAdd) {
        if (index($0, "\t\t\t<key>") == 1) {
            k = keyname($0)
            skip = 0
            if (substr(k, 1, 1) != "#") {
                flush(k)
                if (k in own) skip = 1
            }
            if (!skip) print
            next
        }
        if ($0 == "\t\t</dict>" || $0 == "\t\t<dict/>") {
            if ($0 == "\t\t<dict/>") { print; inAdd = 0; next }
            flush("")
            inAdd = 0
            print
            next
        }
        if (index($0, T3) == 1) { if (!skip) print; next }
        print
        next
    }
    if (whole(kp, "<key>Comment</key>")) { inC = open = 1; pend = ""; print; next }
    if (inC) {
        if (ends("</string>") || ends("<string/>")) {
            inC = 0
            if (tag($0)) { ntag2++; if (tslot in pick) pend = inlist(tlist, pick[tslot]) ? "true" : "false" }
            open = setE || ba || nv || pend != ""
        }
        print
        next
    }
    if (pend != "" && whole(kp, "<key>Enabled</key>")) { setE = 1; print; next }
    if (setE) {
        setE = 0
        i = index($0, "<")
        if (!whole(i, "<true/>") && !whole(i, "<false/>")) { bad = 1; exit }
        print substr($0, 1, i - 1) "<" pend "/>"
        pend = ""
        open = ba || nv
        next
    }
    if (pend != "" && whole(index($0, "</dict>"), "</dict>")) { bad = 1; exit }
    if (na && $0 == "\t\t\t\t<key>boot-args</key>") { ba = open = 1; print; next }
    if (ba) {                                  # boot-args: the switched-off arguments out, the picked ones at the end
        ba = 0
        open = nv || pend != ""
        if (!isstring()) { bad = 1; exit }
        m = split(body, b, " ")
        nk = 0
        ch = 0
        for (i = 1; i <= m; i++) {
            drop = 0
            for (k = 1; k <= na; k++) if (b[i] == aname[k] && !awant[k]) drop = 1
            if (drop) ch = 1
            else { nk++; kept[nk] = b[i] }
        }
        for (k = 1; k <= na; k++) if (awant[k]) {
            f = 0
            for (i = 1; i <= nk; i++) if (kept[i] == aname[k]) f = 1
            if (!f) { nk++; kept[nk] = aname[k]; ch = 1 }
        }
        if (!ch) { print; next }
        o = ""
        for (i = 1; i <= nk; i++) o = o (i > 1 ? " " : "") kept[i]
        print lead "<string>" o "</string>"
        next
    }
    if (whole(kp, "<key>acer5920g-devices</key>")) { nv = open = 1; print; next }
    if (nv) {
        nv = 0
        open = pend != ""
        if (!isstring()) { bad = 1; exit }
        m = split(body, b, " ")
        o = ""
        for (i = 1; i <= m; i++) {
            j = index(b[i], "=")
            sl = substr(b[i], 1, j - 1)
            if (j > 1 && (sl in pick)) b[i] = sl "=" pick[sl]
            o = o (i > 1 ? " " : "") b[i]
        }
        print lead "<string>" o "</string>"
        nvdone = 1
        next
    }
    print
}
END { if (bad || pass != 2 || !nvdone || ntag1 != ntag2) exit 3 }

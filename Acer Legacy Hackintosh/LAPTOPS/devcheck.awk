# devcheck.awk (devopts-5g, on request). Read-only check of a config after devopt.awk switched it:
#   awk -v picks="wifi=bcm4311 bt=none" -f devcheck.awk config.plist
# exit 0 = good; 4 = an entry tagged " [opt slot=a,b]" is on for another card or off for the chosen one, or two enabled
# Kernel / ACPI entries of one section share a BundlePath / Path; 5 = the file does not end in </plist>.
# POSIX awk only (10.4 awk, mawk, BSD awk). One problem per line on stdout.
BEGIN {
    n = split(picks, w, " ")
    for (i = 1; i <= n; i++) { j = index(w[i], "="); if (j > 1) pk[substr(w[i], 1, j - 1)] = substr(w[i], j + 1) }
    d = 0; bad = 0; last = ""
    wanted["Comment"]; wanted["Enabled"]; wanted["BundlePath"]; wanted["Path"]
    TB = "\t\t\t\t\t\t\t\t"; TB = TB TB TB TB
}
# formfast1: what the build writes (tabs, <string>text</string>) is cut out by its place, patterns are slow in the awk of a Mac
function val(s,    i, n) {
    i = index(s, "<string>"); n = length(s)
    if (i && n >= i + 16 && substr(s, n - 8) == "</string>" && substr(s, 1, i - 1) == substr(TB, 1, i - 1)) return substr(s, i + 8, n - i - 16)
    sub(/^[ \t]*<[a-z]+>/, "", s); sub(/<\/[a-z]+>[ \t]*$/, "", s); return s
}
{
    line = $0
    if (index(line, "<key>") && ((line in known) || line ~ /^[ \t]*<key>/)) { if (!(line in known)) known[line] = val(line); k = known[line]; if (d >= 1) { lk[d] = k; asec[d] = "" } pend = k; next }
    if (index(line, "<array>") && ((line in arr) || line ~ /^[ \t]*<array>/)) { arr[line]; asec[d] = pend; next }
    if (index(line, "<dict>") && ((line in dic) || line ~ /^[ \t]*<dict>/)) { dic[line]; d++; top[d] = (d >= 2 ? lk[1] : ""); sec[d] = asec[d - 1]; cm = ""; en = ""; bp = ""; pa = ""; pend = ""; next }
    if (index(line, "</dict>") && ((line in dend) || line ~ /^[ \t]*<\/dict>/)) {
        dend[line]
        if (d == 3 && (top[d] == "Kernel" || top[d] == "ACPI") && sec[d] != "") {
            if (index(cm, " [opt ") && cm ~ / \[opt [a-z0-9]+=[a-z0-9,.-]+\]$/) {
                t = cm; sub(/.* \[opt /, "", t); sub(/\]$/, "", t); j = index(t, "=")
                s = substr(t, 1, j - 1); l = "," substr(t, j + 1) ","
                if (s in pk) {
                    want = (index(l, "," pk[s] ",") > 0) ? "true" : "false"
                    if (en != want) { print "devcheck: " top[d] " " sec[d] " " (bp != "" ? bp : pa) (en == "true" ? " is on for another card" : " is off for the chosen card"); bad = 1 }
                }
            }
            id = top[d] SUBSEP sec[d] SUBSEP (bp != "" ? bp : pa)
            if (en == "true" && (bp != "" || pa != "") && sec[d] != "Patch" && sec[d] != "Block") {
                if (id in seen) { print "devcheck: two enabled " top[d] " " sec[d] " entries for " (bp != "" ? bp : pa); bad = 1 }
                seen[id] = 1
            }
        }
        d--; next
    }
    if (pend != "" && d >= 1) {
        if (pend in wanted) {
            if (pend == "Comment" && index(line, "<string>")) cm = index(line, " [opt ") ? val(line) : ""
            else if (pend == "Enabled") en = index(line, "<true/>") ? "true" : "false"
            else if (pend == "BundlePath" && index(line, "<string>")) bp = val(line)
            else if (pend == "Path" && index(line, "<string>")) pa = val(line)
        }
        pend = ""
    }
    last = line
}
END { if (!index(last, "</plist>")) { print "devcheck: the config does not end in </plist>"; exit 5 } exit bad ? 4 : 0 }

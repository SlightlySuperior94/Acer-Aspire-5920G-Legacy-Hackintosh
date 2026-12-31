# laptop.sh (acer-everything-3): which laptop this is, from the board's own PCI numbers as OS X read them from the chips. The model name in
# OpenCore's SMBIOS plays no part: the 8730G calls itself a 17-inch MacBook Pro, and that can change. Prints 5920G or 8730G, else nothing.
#   5920G: Acer board 1025:0121 with an ICH8M (8086:28xx).    8730G: Acer board 1025:017e with an ICH9M (8086:29xx).
which_laptop() {
    ioreg -lw0 2>/dev/null | awk '/"compatible" = </ {
            if (/"pci1025,121"/ && /"pci8086,28[0-9a-f][0-9a-f]"/) a = 1
            if (/"pci1025,17e"/ && /"pci8086,29[0-9a-f][0-9a-f]"/) b = 1 }
        END { if (a && !b) print "5920G"; if (b && !a) print "8730G" }'
}

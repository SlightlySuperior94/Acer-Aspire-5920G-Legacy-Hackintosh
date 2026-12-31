#!/bin/sh
# Acer 5920G display colour profiles (19 Nov): copies the profiles next to this script into
# ~/Library/ColorSync/Profiles. Then: System Preferences > Displays > Color, untick "Show profiles for this display
# only", and pick one:
#   Acer 5920G - MacBook-like (6500K)   the white of a MacBook / MacBook Pro of 2008-2010 (start here)
#   Acer 5920G - Warm (5800K)           warmer
#   Acer 5920G - D50 (5000K)            print-viewing white, clearly yellow next to the others
#   Acer 5920G - Panel as it is         no white correction: colours go out exactly as Windows sends them
# 21 Nov: all four describe the panel with the sRGB colorants, so ColorSync no longer shifts colours (the 19 Nov
# versions used the EDID's primaries, whose blue made every blue purple, on screen, in screenshots and over screen
# sharing). Only their video-card table moves the white, from an assumed native white of 7000 K (the panel has not
# been measured): make-profiles.py <kelvin> rebuilds them for another native white.  Remove: delete the four files.
# The copies replace the old ones in place: a profile picked before stays picked and is the fixed one after a re-login.
HERE=$(cd "$(dirname "$0")" && pwd)
# a8730g color2 (22 Dec): the model id picks the set; the Aspire 8730G has its own (same recipe, its own screen)
case "$1" in a8730g|a8730g-ati) SET=Acer8730G; SHOWN="Acer 8730G" ;; *) SET=Acer5920G; SHOWN="Acer 5920G" ;; esac
DEST="$HOME/Library/ColorSync/Profiles"
mkdir -p "$DEST" || exit 1
n=0
for f in "$HERE"/$SET-*.icc; do
	[ -f "$f" ] || continue
	cp "$f" "$DEST/" || exit 1
	n=$((n + 1))
done
if [ $SET = Acer8730G ] && [ $n -eq 4 ]; then     # the 5920G set an earlier run put here: only our own files
	for f in "$HERE"/Acer5920G-*.icc; do
		b=$(basename "$f")
		[ -f "$DEST/$b" ] && [ ! -L "$DEST/$b" ] && cmp -s "$f" "$DEST/$b" && rm -f "$DEST/$b" && echo "removed $b (made for the 5920G)"
	done
fi
[ $n -gt 0 ] || { echo "no $SET-*.icc next to this script"; exit 1; }
echo "$n profiles copied to $DEST."
echo "Pick one in System Preferences > Displays > Color (start with \"$SHOWN - MacBook-like (6500K)\"); log out and"
echo "back in if one of them was already picked."

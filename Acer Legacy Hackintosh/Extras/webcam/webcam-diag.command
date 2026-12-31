#!/bin/sh
# Acer Aspire 5920G - Crystal Eye webcam diagnostics for Mac OS X 10.6 / 10.7.
#
#   sh webcam-diag.command              snapshot -> ~/Desktop/webcam-diag-<time>/
#   sh webcam-diag.command watch        live PROBE/COMMIT log; do the 3 steps below while it runs
#
# The watch run is the important one. Start it, then:
#   1. open Photo Booth (black picture)        -> wait 10 s
#   2. open CamTwist, select "Webcam", tick/untick "Force camera resolution" (picture appears in Photo Booth)
#                                               -> wait 10 s
#   3. quit Photo Booth and CamTwist, press Ctrl-C here
# The log then holds what Apple's driver committed while the picture was black and what changed when it
# started working. Nothing here writes to the camera: only USB GET requests are sent.
HERE=$(cd "$(dirname "$0")" && pwd)
{ [ -x /usr/bin/python ] && /usr/bin/python -c 'import ctypes' 2>/dev/null; } || { echo "The webcam test needs Mac OS X 10.5 to macOS 12.2 (it uses Apple's Python). Nothing was collected."; exit 1; }
OUT="$HOME/Desktop/webcam-diag-$(date +%Y%m%d-%H%M%S)"
mkdir -p "$OUT" || exit 1
PY=/usr/bin/python

if [ "$1" = "watch" ]; then
  echo "Logging to $OUT/watch.txt  (Ctrl-C to stop)"
  "$PY" "$HERE/uvc-probe.py" --watch 2>&1 | tee "$OUT/watch.txt"
  echo; echo "Done. Send the folder $OUT"
  exit 0
fi

sw_vers > "$OUT/sw_vers.txt" 2>&1
uname -a >> "$OUT/sw_vers.txt"
# 1. what the OS sees on USB (speed matters: 12 Mb/s cannot carry 640x480 YUY2)
system_profiler SPUSBDataType > "$OUT/usb.txt" 2>&1
system_profiler SPCameraDataType > "$OUT/camera.txt" 2>&1
ioreg -p IOUSB -l -w0 > "$OUT/ioreg-usb.txt" 2>&1
ioreg -c IOUSBDevice -r -l -w0 > "$OUT/ioreg-usbdevices.txt" 2>&1
# 2. negotiation state as the camera reports it
"$PY" "$HERE/uvc-probe.py" > "$OUT/uvc-probe.txt" 2>&1
"$PY" -c "import platform; print(platform.architecture())" >> "$OUT/uvc-probe.txt" 2>&1
# 3. which capture components are installed (two UVC paths exist: the QuickTime VDIG used by 32-bit
#    Sequence Grabber apps such as CamTwist, and the CoreMediaIO DAL VDC plugin used by QTKit apps)
{
  for p in /System/Library/QuickTime/QuickTimeUSBVDCDigitizer.component \
           /System/Library/Frameworks/CoreMediaIO.framework/Versions/A/Resources/VDC.plugin \
           /System/Library/PrivateFrameworks/CoreMediaIOServicesPrivate.framework/Versions/A/Resources/VDC.plugin \
           /System/Library/PrivateFrameworks/CoreMediaIOServices.framework/Versions/A/Resources/VDC.plugin; do
    if [ -e "$p" ]; then
      echo "== $p"; defaults read "$p/Contents/Info" CFBundleVersion 2>/dev/null; ls -la "$p/Contents/MacOS" 2>/dev/null
      file "$p"/Contents/MacOS/* 2>/dev/null
      ls -la "$p/Contents/Resources" 2>/dev/null | grep -i -E 'assistant|\.plist'
    fi
  done
  echo "== VDC / CMIO plug-ins anywhere under /System (search)"
  find /System/Library -maxdepth 6 \( -name 'VDC*.plugin' -o -name 'VDCAssistant' -o -name '*USBVDC*' \) 2>/dev/null
  echo "== third-party video components (can take over or confuse capture)"
  ls -la /Library/QuickTime "$HOME/Library/QuickTime" /Library/CoreMediaIO/Plug-Ins/DAL 2>/dev/null
} > "$OUT/components.txt" 2>&1
# 4. 32/64-bit of the apps that show black
for a in "/Applications/Photo Booth.app" "/Applications/iChat.app" "/Applications/FaceTime.app" \
         "/Applications/QuickTime Player.app" "/Applications/CamTwist.app" "/Applications/Skype.app"; do
  [ -d "$a" ] && { echo "== $a"; file "$a/Contents/MacOS/"* ; }
done > "$OUT/apps.txt" 2>&1
# 5. driver / log messages
kextstat | grep -i -E 'usb|video|camera|vdc' > "$OUT/kextstat.txt" 2>&1
grep -i -E 'VDC|UVC|camera|iSight|USBVDC|Photo Booth|iChat|FaceTime|isochron|EHCI|UHCI|CoreMediaIO' \
  /var/log/system.log /var/log/kernel.log 2>/dev/null | tail -400 > "$OUT/logs.txt"
dmesg 2>/dev/null | grep -i -E 'usb|ehci|uhci|isoch' | tail -100 >> "$OUT/logs.txt"
echo "Wrote $OUT. Now run:  sh \"$0\" watch   (see the steps at the top of this script)"

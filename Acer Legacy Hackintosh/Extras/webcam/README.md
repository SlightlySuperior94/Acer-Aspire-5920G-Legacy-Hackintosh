# Crystal Eye webcam on Mac OS X 10.6 / 10.7: black in Photo Booth, iChat and FaceTime, works in CamTwist

Your symptom: the camera shows in System Profiler → USB, the green LED comes on, Photo Booth / iChat / FaceTime / QuickTime X stay black, and CamTwist shows a picture.

## What is going on

- **Mac OS X has two separate UVC drivers, both in user space.**
  - 32-bit QuickTime Sequence Grabber apps (CamTwist, Skype of that era) use the QuickTime video digitizer, `QuickTimeUSBVDCDigitizer.component`.
  - QTKit apps (Photo Booth, iChat, FaceTime, QuickTime X) go through CoreMediaIO's VDC plug-in.
  - CamTwist working proves the camera, cable, USB controller and power are fine. Only the QTKit/CoreMediaIO path fails.
- **What the camera is.** The Crystal Eye is a Suyin module with a Sonix bridge: 064e:a101 in 32 of 38 surveyed 5920G units, 064e:a103 in 6.
- **Its descriptors are clean UVC 1.0** (read from a real 5920G `lsusb -v` on GitHub, linuxhw/LsUSB):
  - YUY2 only, 640×480 / 352×288 / 320×240 / 176×144 / 160×120, 30 to 1 fps.
  - Six isochronous alt settings: 128, 256, 800, 1600, 2400, 3000 bytes per microframe.
  - No MJPEG, nothing malformed.
- **So the failure is in the PROBE/COMMIT negotiation**, the step where host and camera agree on frame size and bandwidth before streaming.
  - Sonix/Suyin firmwares are known to answer it with values a strict host rejects; Linux's uvcvideo clamps them.
  - A 2026 InsanelyMac fix for the same black-screen symptom on Tahoe (UVCProbeFix) found the cause in exactly this exchange.
- **Why CamTwist "repairs" Photo Booth.** It only helps when started *after* Photo Booth, and the picture survives quitting CamTwist.
  - While Photo Booth holds the streaming interface, CamTwist can only reach the camera with control requests, i.e. a second PROBE/COMMIT.
  - So a correct re-commit is enough to start the stream. That is what the tools here do, without CamTwist.

## Files
- `webcam-diag.command`: snapshot to `~/Desktop/webcam-diag-*`: USB speed and controller, descriptors, PROBE/COMMIT values, installed capture components, which apps are 64-bit, logs. `watch` mode logs every change live.
- `uvc-probe.py`: the tool behind it (system Python 2.6/2.7 + ctypes, nothing to install). It reads the camera with USB GET requests and never opens or resets the device. `--kick` / `--autokick` re-send PROBE/COMMIT on endpoint 0; they never touch the alt setting or the iso pipe the app uses.
- `install-webcam-autokick.command`: LaunchAgent that kicks automatically every time an app starts the camera.
  Since 21 Nov it follows the camera across sleep: the wake attaches the camera anew, and the auto-kick lets go of the
  old handle after 2 s without an answer and finds the camera again (before, it was gone until the next login).

## Do this, in order
1. `sh webcam-diag.command`, then open `uvc-probe.txt`.
   - The speed must say **high (480 Mb/s)** on an EHCI controller. FULL (12 Mb/s) means the camera is on a UHCI companion, and 640×480 YUY2 cannot fit there. Report that; it's a USB fix, not a camera fix.
   - Any line other than `looks sane` names the bad field.
2. **Kick test.** Open Photo Booth (black). In Terminal run:

   `python uvc-probe.py --kick --variant=A`

   Watch Photo Booth for 5 s. If it's still black, repeat with `--variant=B`, then `--variant=C`, then `--variant=D`.
   - A re-commits what Apple committed.
   - B also clamps frame size / payload to the descriptors.
   - C bounces through another resolution, like CamTwist's "Force camera resolution".
   - D is UVCProbeFix's recovery (InsanelyMac 363309, Tahoe): when the committed frame index / frame size / payload is garbage (their log: frame 4, size 184549376, payload 16842753), negotiate frame 1 (640×480) instead, payload clamped to the alt setting the app picked. UVCProbeFix itself is a Tahoe-only Lilu plugin that patches the user-space UVC driver; it cannot load on 10.6/10.7, so D does the same thing over EP0.
3. The variant that brings the picture back is the fix: `sh install-webcam-autokick.command B` (your letter, A-D). Log: `~/Library/Logs/uvc-autokick.log` (it keeps itself under 200 KB: past that it is cut back to its last 60 KB). Remove with `sh install-webcam-autokick.command remove`.
4. If no variant works, run `sh webcam-diag.command watch` and do the three steps printed at the top of the script (Photo Booth, then the CamTwist trick, then quit). Send the folder. It shows exactly what Apple committed while the picture was black, and what changed when it started working. That is the data a kernel-side fix needs (hooking `IOUSBDevice::DeviceRequest` to rewrite the PROBE answer, as UVCProbeFix does on Tahoe).
5. Quick extra test: Get Info on Photo Booth / iChat → tick "Open in 32-bit mode", relaunch, and check the Camera menu. In 32-bit QTKit can also reach VDIG components; untested on this camera.

## Fallback that works today
CamTwist as a bridge:
- Start CamTwist, choose Webcam, Save Setup.
- In Photo Booth / iChat / FaceTime / Skype, pick **CamTwist** as the camera.
- Or use the order trick: open the app first, then CamTwist → Webcam → Select; after that CamTwist can be quit.

## 21 Nov: UVC5920G - every application gets the size that plays (10.6 - 10.10)
The 640x480 stream never shows a picture here (committed at 30 fps on alt 6, 18.4 MB/s), while the smaller sizes play
(QuickTime's Medium). Photo Booth and FaceTime always ask for the largest size the camera lists. UVC5920G.kext (in the
EFI, Darwin 10 - 14) edits the host's copy of the camera's descriptors at boot, before any driver or application reads
them (1.0.1 default vga15: 640x480 at 15 fps at most; cif: 640x480 not listed). The camera itself is not changed.
- Check: `ioreg -l -w0 -r -c IOUSBDevice | grep uvc5920g` (also in collect-boot-logs' webcam.txt), and
  `python uvc-probe.py` lists frames 2 - 5 only.
- Boot-arg `uvc5920g=qvga`: also hide 352x288 (largest 320x240, the size QuickTime's Medium played).
  `uvc5920g=vga15`: keep 640x480 but only at 15 fps or slower. `uvc5920g=off`: no change.
- The auto-kick agent primes / kicks the largest listed size (no longer frame 1).
- 1.0.1 (21 Nov 06:30, owner's photos and the 06:15 logs): with 640x480 removed (cif), Photo Booth 10.9.5 quit at open
  with "The activeFormat passed is not supported by the device" - even with the camera already on frame 2 (the agent
  had committed it 3 minutes before). The frames were left numbered 2 - 5, and UVC numbers them 1..N: Apple's VDC
  addresses them by position. 1.0.1's default is vga15: every frame stays, 640x480 only at 15 fps or slower (9.2 MB/s,
  half of what never played). cif / qvga remain as boot-args for tests. 1.0.0 also left its class registered when the
  kernel unloaded it (a few minutes after start-up, since it never attaches): ioreg / System Information / Collect Logs
  then panicked in OSMetaClass::serializeClassDictionary. 1.0.1 unregisters it on unload.
- The agent also primes whenever the committed frame is not one the descriptors list (cif / qvga).

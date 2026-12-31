#!/bin/bash
# test-hibernation.command (acer-hib6, 30 Dec 2026): one hibernate and come-back on the 5920G or the 8730G, started by a double click.
# It runs the installed job's own test ("daily.sh now"): the laptop powers off, you press the power button, and it says how it came back.
# On 10.6.8, 10.7.5, 10.8.5, 10.10.5 and 10.11.6 this test is what switches everyday hibernation on: until it has come back once, that
# system keeps plain sleep. Save your work first: a come-back that fails starts the system afresh.
for m in 5920G 8730G; do
    d="/Library/Application Support/$m-hibernate"
    if [ -f "/Library/LaunchDaemons/org.acer$(echo $m | tr G g).daily-hibernate.plist" ] && [ -f "$d/daily.sh" ]; then
        echo "Save your work first. Your administrator password is needed to hibernate this laptop."
        /bin/bash "$d/daily.sh" now; r=$?
        echo; /bin/bash "$d/daily.sh" status
        exit $r
    fi
done
echo "Everyday hibernation is not set up on this system. It is for the Acer 5920G and 8730G on Mac OS X 10.6.8, 10.7.5, 10.8.5, 10.9.5, 10.10.5"
echo "and 10.11.6: install the Acer EFI with its extras first, restart once, and try again."
exit 1

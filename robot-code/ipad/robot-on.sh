#!/bin/bash
# On Windows (Git Bash): puts the robot's program into the iPad's memory and starts it.
# Linux must already run on the iPad. Afterwards the cable can move from the PC to the robot.
# An old copy may need 15 seconds to let go of the cable, so the script waits for it.
# To get the desktop back: plug the iPad into the PC again and press Close.
. "$USERPROFILE/ipad-linux-vm/start-files/ios.sh"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
lx 'P=$(pidof brain); [ -z "$P" ] || kill $P; n=0; while pidof brain >/dev/null && [ $n -lt 20 ]; do sleep 1; n=$((n+1)); done; cat > /root/brain && chmod +x /root/brain && sha256sum /root/brain | cut -c1-16' < "$HERE/brain" || { echo "The iPad's Linux doesn't answer."; exit 1; }
sha256sum "$HERE/brain" | cut -c1-16
tar -C "$HERE" -cf - clothes | lx 'cd /root && { [ ! -d clothes ] || mv clothes "/tmp/clothes-old-$$"; } && tar -xf - && rm -rf "/tmp/clothes-old-$$" && echo "$(ls clothes | wc -l) outfits, $(du -sm clothes | cut -f1) MB"'
lx 'cd /; setsid /root/brain >/tmp/brain.log 2>&1 </dev/null & sleep 1.5; pidof brain >/dev/null && echo "The robot program runs on the iPad." || { echo "It did not start:"; cat /tmp/brain.log; }'

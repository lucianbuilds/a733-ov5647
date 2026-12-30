#!/bin/sh
# sudo sh install.sh : load the camera driver at every start. Undo: uninstall.sh
[ "$(id -u)" = 0 ] || { echo "Run with sudo"; exit 1; }
set -e
cd "$(dirname "$0")"; [ -f ../ov5647_mipi.ko ] || { echo "Run ./build.sh first."; exit 1; }
H=$(pwd); K=$H/../ov5647_mipi.ko; L=/usr/local/lib/ov5647-camera
[ "$(modinfo -F vermagic "$K" | cut -d' ' -f1)" = "$(uname -r)" ] || { echo "The driver was built for another kernel; nothing installed."; exit 1; }
install -d -m 755 $L
rm -f $L/*.ko
install -m 644 "$K" $L/ov5647_mipi.ko
if [ -d ../framework ]; then install -m 644 ../framework/*.ko $L/; fi
install -m 755 "$H/ov5647-camera-load" $L/
install -m 644 "$H/ov5647-camera.service" /etc/systemd/system/
rm -f /var/lib/ov5647-camera/attempts
systemctl daemon-reload
systemctl enable ov5647-camera.service
sync
echo "Installed. The camera driver will load at the next restart."

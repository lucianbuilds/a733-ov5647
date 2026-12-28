#!/bin/sh
# sudo sh uninstall.sh : removes everything install.sh added.
[ "$(id -u)" = 0 ] || { echo "Run with sudo"; exit 1; }
systemctl disable --now ov5647-camera.service
rm -f /etc/systemd/system/ov5647-camera.service
rm -f /usr/local/lib/ov5647-camera/ov5647_mipi.ko /usr/local/lib/ov5647-camera/ov5647-camera-load /var/lib/ov5647-camera/attempts
rmdir /usr/local/lib/ov5647-camera /var/lib/ov5647-camera 2>/dev/null
systemctl daemon-reload
sync
echo "Removed. The camera driver will no longer load at startup (it stays loaded until the next restart)."

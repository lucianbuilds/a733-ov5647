#!/bin/sh
# Loads the camera driver until the next restart. Usage: sudo ./load.sh
# Close every program that uses the camera first.
[ "$(id -u)" = 0 ] || { echo "Run with sudo"; exit 1; }
set -e
K=$(cd "$(dirname "$0")" && pwd)/ov5647_mipi.ko
[ -f "$K" ] || { echo "Run ./build.sh first."; exit 1; }
[ "$(modinfo -F vermagic "$K" | cut -d' ' -f1)" = "$(uname -r)" ] || { echo "The driver was built for another kernel. Run ./build.sh again."; exit 1; }
# Until the next restart: a driver fault stops only the program that hit it
# where possible, and a full kernel panic restarts the board after 10 s.
sysctl -q -w kernel.panic_on_oops=0 kernel.panic=10
if lsmod | grep -q '^vin_v4l2 '; then modprobe -r vin_v4l2; fi
for m in imx219 ov13850_mipi ov5647_mipi; do
	if lsmod | grep -q "^$m "; then rmmod $m; fi
done
modprobe vin_io
modprobe videobuf2-dma-contig
insmod "$K"
# ccm0 replaces the device tree's sensor name for the first camera, and 0x6c is
# the OV5647's 8-bit I2C address, so the device tree stays as it is.
modprobe vin_v4l2 ccm0=ov5647_mipi i2c0_addr=0x6c
sleep 1
ls /dev/video* 2>/dev/null || echo "Drivers loaded, but no camera was found."

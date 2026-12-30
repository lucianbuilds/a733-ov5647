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
F=$(dirname "$K")/framework	# only there if build.sh had to add the camera framework
if lsmod | grep -q '^vin_v4l2 '; then
	if [ -d "$F" ]; then rmmod vin_v4l2 || true; else modprobe -r vin_v4l2; fi
fi
if lsmod | grep -q '^vin_v4l2 '; then echo "The camera is in use. Close the program that uses it, or restart the board."; exit 1; fi
for m in imx219 ov13850_mipi ov5647_mipi; do
	if lsmod | grep -q "^$m "; then rmmod $m; fi
done
# ccm0 replaces the device tree's sensor name for the first camera, and 0x6c is
# the OV5647's 8-bit I2C address, so the boot files stay as they are.
if [ -d "$F" ]; then
	modprobe videobuf2-dma-contig
	modprobe videobuf2-v4l2
	if lsmod | grep -q '^vin_io '; then rmmod vin_io; fi
	lsmod | grep -q '^a733_cam0_dt ' || insmod "$F/a733_cam0_dt.ko"
	insmod "$F/vin_io.ko"
	insmod "$K"
	insmod "$F/vin_v4l2.ko" ccm0=ov5647_mipi i2c0_addr=0x6c
else
	modprobe vin_io
	modprobe videobuf2-dma-contig
	insmod "$K"
	modprobe vin_v4l2 ccm0=ov5647_mipi i2c0_addr=0x6c
fi
sleep 1
ls /dev/video* 2>/dev/null || echo "Drivers loaded, but no camera was found."

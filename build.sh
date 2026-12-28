#!/bin/sh
# Builds ov5647_mipi.ko for the running kernel. Run it on the board, without sudo.
#
# Optional settings:
#   HEADERS_DEB=file.deb  kernel headers package (default: the one in /opt)
#   VIN_SRC=dir           an existing linux-orangepi checkout (default: download)
set -e
cd "$(dirname "$0")"
TOP=$(pwd)
REL=$(uname -r)
REPO=https://github.com/orangepi-xunlong/linux-orangepi.git
COMMIT=2ac08e8c7cdc28abbdc5c9a9dd812f887ae9c79f	# branch orange-pi-6.6-sun60iw2
die() { echo "$*" >&2; exit 1; }

case $TOP in *[[:space:]]*) die "The folder path must not contain spaces." ;; esac
for c in make gcc dpkg-deb; do command -v $c >/dev/null || die "Missing: $c. Try: sudo apt install build-essential"; done

if [ -z "$HEADERS_DEB" ]; then
	for f in /opt/linux-headers-*.deb; do [ -f "$f" ] && HEADERS_DEB=$f; done
fi
[ -f "$HEADERS_DEB" ] || die "No kernel headers package in /opt. Set HEADERS_DEB=/path/to/linux-headers-....deb"

rm -rf build
mkdir -p build/headers
echo "Unpacking $HEADERS_DEB"
dpkg-deb -x "$HEADERS_DEB" build/headers
K=$TOP/build/headers/usr/src/linux-headers-$REL
[ -f "$K/Module.symvers" ] || die "$HEADERS_DEB is not for the running kernel, $REL."

if [ -z "$VIN_SRC" ]; then
	command -v git >/dev/null || die "Missing: git. Try: sudo apt install git"
	VIN_SRC=$TOP/build/linux-orangepi
	echo "Downloading the Allwinner camera framework source"
	git init -q "$VIN_SRC"
	git -C "$VIN_SRC" remote add origin $REPO
	git -C "$VIN_SRC" config remote.origin.promisor true
	git -C "$VIN_SRC" config remote.origin.partialclonefilter blob:none
	git -C "$VIN_SRC" sparse-checkout set bsp/include bsp/drivers/vin
	git -C "$VIN_SRC" fetch -q --depth 1 --filter=blob:none origin $COMMIT
	git -C "$VIN_SRC" checkout -q FETCH_HEAD
fi
[ -f "$VIN_SRC/bsp/drivers/vin/modules/sensor/sensor_helper.h" ] || die "No camera framework source in $VIN_SRC"

# The headers package leaves out bsp/include, which the framework needs.
cp -r "$VIN_SRC/bsp/include" "$K/bsp/"
cp -r "$VIN_SRC/bsp/drivers/vin" build/vin
M=$TOP/build/vin/modules/sensor
cp ov5647_mipi.c "$M/"
echo "obj-m := ov5647_mipi.o" > "$M/Makefile"	# build only this driver

# The package's helper tools are x86 programs, so build the two we need here.
echo "Building the kernel's helper tools"
(cd "$K/scripts/basic" && gcc -O2 -o fixdep fixdep.c)
(cd "$K/scripts/mod" && gcc -O2 -o modpost modpost.c file2alias.c sumversion.c symsearch.c)

make -C "$K" M="$M" modules
cp "$M/ov5647_mipi.ko" .
sync	# a power cut must not lose the new file
echo "Built $TOP/ov5647_mipi.ko for $(modinfo -F vermagic ov5647_mipi.ko)"

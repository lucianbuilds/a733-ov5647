#!/bin/sh
# Builds ov5647_mipi.ko for the running kernel. Run it on the board, without sudo.
#
# Optional settings:
#   HEADERS_DEB=file.deb  kernel headers package (default: the one in /opt)
#   VIN_SRC=dir           an existing checkout of the camera framework source (default: download)
#
# Kernel 6.6 images include Allwinner's camera framework, so only the sensor
# driver is built. The 6.18 image leaves the framework out, so it is built too.
set -e
PATH=$PATH:/usr/sbin:/sbin	# modinfo is there on Debian
cd "$(dirname "$0")"
TOP=$(pwd)
REL=$(uname -r)
if modinfo vin_v4l2 >/dev/null 2>&1; then
	FRAMEWORK=; B=bsp/
	REPO=https://github.com/orangepi-xunlong/linux-orangepi.git
	COMMIT=2ac08e8c7cdc28abbdc5c9a9dd812f887ae9c79f	# branch orange-pi-6.6-sun60iw2
else
	FRAMEWORK=1; B=
	REPO=https://github.com/radxa/allwinner-bsp.git
	COMMIT=d68b72bc8b97ade764df912e7665c59a021f895d	# branch cubie-aiot-v1.5.0
fi
die() { echo "$*" >&2; exit 1; }

case $TOP in *[[:space:]]*) die "The folder path must not contain spaces." ;; esac
for c in make gcc dpkg-deb; do command -v $c >/dev/null || die "Missing: $c. Try: sudo apt install build-essential"; done

if [ -n "$FRAMEWORK" ]; then
	case $REL in 6.18.*) ;; *) die "Kernel $REL has no camera framework (vin_v4l2), and this can only add it to 6.18." ;; esac
	for c in dtc patch; do command -v $c >/dev/null || die "Missing: $c. Try: sudo apt install device-tree-compiler patch"; done
fi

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
	git -C "$VIN_SRC" sparse-checkout set ${B}include ${B}drivers/vin
	git -C "$VIN_SRC" fetch -q --depth 1 --filter=blob:none origin $COMMIT
	git -C "$VIN_SRC" checkout -q FETCH_HEAD
fi
[ -f "$VIN_SRC/${B}drivers/vin/modules/sensor/sensor_helper.h" ] || die "No camera framework source in $VIN_SRC"

# The headers package leaves out bsp/include, which the framework needs.
cp -r "$VIN_SRC/${B}include" "$K/bsp/"
cp -r "$VIN_SRC/${B}drivers/vin" build/vin
M=$TOP/build/vin/modules/sensor
cp ov5647_mipi.c "$M/"
echo "obj-m := ov5647_mipi.o" > "$M/Makefile"	# build only this driver

# The package's helper tools are x86 programs, so build the two we need here.
echo "Building the kernel's helper tools"
(cd "$K/scripts/basic" && gcc -O2 -I../include -o fixdep fixdep.c)
(cd "$K/scripts/mod" && gcc -O2 -I../include -o modpost modpost.c file2alias.c sumversion.c symsearch.c)

rm -rf framework
if [ -n "$FRAMEWORK" ]; then
	V=$TOP/build/vin
	patch -s -p3 -d "$V" < kernel-6.18/vin-6.18.patch
	# The framework's options, as Orange Pi sets them in its 6.6 kernel.
	OPTS=; DEFS=
	for o in AW_VIDEO_SUNXI_VIN=m CSI_VIN=m FLASH=m SENSOR_LIST=m VIN_LOG=y VIPP_YUV2RGB=y VIN_IOMMU=y SAME_I2C=y SUPPORT_ISP_TDM=y; do
		OPTS="$OPTS CONFIG_$o"
		case $o in *=m) DEFS="$DEFS -DCONFIG_${o%=m}_MODULE=1" ;; *) DEFS="$DEFS -DCONFIG_${o%=y}=1" ;; esac
	done
	make -j"$(nproc)" -C "$K" M="$V" $OPTS KCPPFLAGS="-I$K/bsp/include -I$K/bsp/include/uapi $DEFS" modules

	mkdir build/dt framework
	cp kernel-6.18/a733_cam0_dt.c build/dt/
	dtc -q -I dts -O dtb -o build/dt/a733-cam0.dtbo kernel-6.18/a733-cam0.dtso
	{
		echo "static const unsigned char a733_cam0_dtbo[] __aligned(8) = {"
		od -An -v -tu1 build/dt/a733-cam0.dtbo | sed 's/ *\([0-9][0-9]*\)/\1,/g'
		echo "};"
	} > build/dt/a733-cam0.h
	echo "obj-m := a733_cam0_dt.o" > build/dt/Makefile
	make -C "$K" M="$TOP/build/dt" modules
	cp "$V/vin_io.ko" "$V/vin_v4l2.ko" build/dt/a733_cam0_dt.ko framework/
else
	make -C "$K" M="$M" modules
fi
cp "$M/ov5647_mipi.ko" .
sync	# a power cut must not lose the new file
echo "Built $TOP/ov5647_mipi.ko for $(modinfo -F vermagic ov5647_mipi.ko)"

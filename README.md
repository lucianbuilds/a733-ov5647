# OV5647 camera driver for the Allwinner A733

A Linux driver for the OV5647 image sensor on Allwinner A733 boards. The OV5647 is the 5 MP sensor in the original Raspberry Pi Camera Module (V1) and in compatible cameras, such as the Arducam 5MP OV5647 and day/night cameras with an IR-cut filter.

Orange Pi's A733 system images have no driver for this sensor. This one plugs into VIN, Allwinner's camera framework, so you don't have to replace the kernel or edit the boot files. The 6.6 image already includes VIN. The 6.18 image doesn't, so there `build.sh` builds VIN as well.

## What it was tested on

| | Kernel 6.6 | Kernel 6.18 |
|---|---|---|
| Board | Orange Pi 4 Pro (Allwinner A733) | Orange Pi 4 Pro (Allwinner A733) |
| System | Orange Pi's Ubuntu image, version 1.1.0 | Orange Pi's Debian 13 (trixie) image, version 1.2.0 |
| Kernel | `6.6.98-sun60iw2` | `6.18.67-sun60iw2-sun60iw2` |
| Camera | Arducam 5MP OV5647 Camera Module V1 | Dorhea 5MP OV5647 with automatic IR-cut filter |
| Picture mode | 1296x972, up to 30 frames per second | 1296x972, 30 frames per second |

The build and load scripts changed when 6.18 support was added, and haven't been run again on 6.6 since. The sensor driver itself is the same.

Other A733 boards and kernels are untested. Read [Known limits](#known-limits) before you load it.

> **Save your work first.** This is a kernel driver, and the board froze once during early testing. If that happens, turn it off and on again.

## Install

Shut the board down before you connect the camera's ribbon cable. Then run everything below on the board.

**1. Get the code and build it.** The build takes the kernel headers from the package the image keeps in `/opt`, and downloads the source of the camera framework, about 30 MB on 6.6.

```sh
sudo apt install git build-essential device-tree-compiler
git clone https://github.com/lucianbuilds/a733-ov5647.git
cd a733-ov5647
./build.sh
```

**2. Load the driver.** Close any program that is using a camera first.

```sh
sudo ./load.sh
```

It prints `/dev/video0` when the camera is found. The driver stays loaded until the next restart.

**3. Take a test picture.**

The 6.18 image doesn't include Allwinner's image library. Install it first from [Orange Pi's packages](https://github.com/orangepi-xunlong/rk-rootfs-build/tree/sun60iw2_packages/libAWIspApi): download the `libAWIspApi_602` file and run `sudo apt install ./` followed by its name.

```sh
gcc -O2 -DWITH_ISP -o capture tools/capture.c -lAWIspApi
sudo ./capture /dev/video0 1296 972 90 out.nv12
ffmpeg -f rawvideo -pix_fmt nv12 -s 1296x972 -i out.nv12 out.png
```

`capture` saves the 90th frame, which gives auto exposure time to settle. `ffmpeg` turns it into a normal picture. If you don't have it, run `sudo apt install ffmpeg`.

## Load it at every start (optional)

```sh
sudo sh service/install.sh
```

The camera then loads at each start, beginning with the next one. To undo it:

```sh
sudo sh service/uninstall.sh
```

To see what the service did, run `systemctl status ov5647-camera`.

The service is written so that a faulty driver can't keep the board restarting. It counts each attempt before it loads the driver. After two attempts in a row that end in a crash, it leaves the driver alone until you run `install.sh` again. This logic passes its tests with simulated crashes (`bash service/test.sh`). The service has also loaded the camera after one real restart of the test board. It hasn't been through a real driver crash.

## Day/night (IR-cut) cameras

These have a filter that blocks infrared by day and moves away in the dark. On the tested camera a light sensor on the board moves the filter by itself, so the driver has nothing to control.

- **A dark room needs an infrared lamp.** Moving the filter lets the camera see infrared, but something still has to light the room with it. Without a lamp the picture stays black. Some cameras come with lamps and some don't.
- **Many of these lenses focus by hand.** If the picture is blurred, turn the lens slowly until it is sharp.
- **Plain walls can look purple at the edges and greenish in the middle.** The colour settings were measured with the Arducam lens, and these cameras have a different one.
- **Cameras with built-in infrared lamps are untested.**

## Use the camera in your own program

- **Select the input first.** Call `VIDIOC_S_INPUT` with input 0 right after you open the device. Don't run `v4l2-ctl --all` on it. See [Known limits](#known-limits).
- **Use the multi-planar API.** The buffer type is `V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE`, and NV12 at 1296x972 is the tested format.
- **Run Allwinner's image library.** Auto exposure and white balance come from `libAWIspApi`, not from the driver. Without it, exposure and gain stay at fixed starting values.
- **Give the library this sensor's settings.** Include [`tools/ov5647_isp.h`](tools/ov5647_isp.h). See [Dark pictures or wrong colours](#dark-pictures-or-wrong-colours).

[`tools/capture.c`](tools/capture.c) is a small example of all of these.

## Known limits

- **Possible freeze.** The board froze once, at about the time `v4l2-ctl --all` was run. The suspected cause is the VIN framework being asked for settings before an input is selected. This isn't confirmed.
- **Programs need extra settings for good pictures.** Without them, dim rooms look dark and colours are patchy. See [Dark pictures or wrong colours](#dark-pictures-or-wrong-colours).
- **1920x1080 is untested.** The mode is in the driver, but only 1296x972 has been used.
- **One camera, on the first camera interface.** `load.sh` sets up only the interface the device tree calls `sensor0`. The other camera connectors are untested.
- **Kernel 6.18: a camera connector is skipped if its pin is taken.** For example, a HAT on SPI can use a pin of the third connector. The other connectors keep working.
- **Kernel 6.18: a driver fault can leave the camera stuck.** Restart the board to use it again. That restart can take a few minutes.
- **Kernel 6.18: loading at every start hasn't been through a real restart.** The service has only been started by hand there.
- **Built for one kernel version.** After a kernel update, run `./build.sh` again. If the new kernel changes the VIN framework, update `COMMIT` in `build.sh` to the matching source.

## Dark pictures or wrong colours

**Purple or blue pictures: update the driver.** Early versions left the sensor's own white balance on, so colours were corrected twice. Get the current code, run `./build.sh`, then load or install the driver again.

**Your program also needs settings for this sensor.** Allwinner's image library controls exposure, gain and colour. It has no settings for the OV5647, so it borrows those of another sensor, the OV13850. That has two effects:

- **Dim rooms look dark and movement blurs.** The borrowed settings stop at 1/10 s exposure and 15.6x gain. In the tested room, the frame rate also fell to about 11 per second.
- **Coloured patches and tints.** The borrowed lens correction and colour values don't fit this camera.

[`tools/ov5647_isp.h`](tools/ov5647_isp.h) replaces them in your program's memory. The library's files don't change. Include it in your C or C++ program, and call this after `VIDIOC_S_FMT` and before `CreateAWIspApi()`:

```c
ov5647_isp_settings(1296, 972);	/* your picture size */
```

The colour values are converted from Raspberry Pi's published OV5647 calibration. Exposure can go up to 1/20 s and 62.5x gain, so dim pictures get brighter but grainier.

- **It depends on the library version** in the tested image. The function prints what it replaced, and leaves alone anything it doesn't recognise. `colour sets 0` means the colours weren't changed.
- **The colours were tuned in one room, under one lamp, with one camera.** Daylight is untested. A slight tint can remain in very dark areas.

## Troubleshooting

| What you see | What to do |
|---|---|
| `Drivers loaded, but no camera was found.` | Shut down, reseat the ribbon cable at both ends, and try the other camera connector. Then run `sudo dmesg \| grep -i ov5647`. |
| `unexpected chip id` in `dmesg` | Something answered, but it isn't an OV5647. Check the camera model. |
| `The driver was built for another kernel.` | Run `./build.sh` again. |
| `No kernel headers package in /opt.` | Get the `linux-headers` package that matches `uname -r`, then run `HEADERS_DEB=/path/to/file.deb ./build.sh`. |
| `The camera is in use.` or `modprobe: FATAL: Module vin_v4l2 is in use` | Close the program that is using the camera, then run `sudo ./load.sh` again. |
| The picture is dark, or the colours are wrong | See [Dark pictures or wrong colours](#dark-pictures-or-wrong-colours). |
| `ISP_ERR` and `ISP_WARN` lines while capturing | Several of these appear in a working capture too. They matter only if no picture is saved. |

## How it works

VIN normally reads the sensor's name from the device tree. `load.sh` replaces that name with two options when it loads the framework: `ccm0=ov5647_mipi` for the driver and `i2c0_addr=0x6c` for the sensor's address. That is why the device tree's camera entries don't change.

On kernel 6.18, `build.sh` takes VIN from [Radxa's copy of Allwinner's source](https://github.com/radxa/allwinner-bsp) and applies `kernel-6.18/vin-6.18.patch`. That image also has three hardware blocks for the first camera connector turned off. The small `a733_cam0_dt` module turns them on in memory when the camera loads, so the boot files stay as they are.

`load.sh` and the service also set `kernel.panic_on_oops=0` until the next restart. The image normally freezes the whole board on any kernel fault. With this setting, a fault stops only the affected program where possible.

| File | Purpose |
|---|---|
| `ov5647_mipi.c` | The driver |
| `build.sh` | Builds the driver for the running kernel |
| `load.sh` | Loads the driver until the next restart |
| `kernel-6.18/` | What the 6.18 image is missing: the framework patch and the connector module |
| `service/` | Loads the driver at every start |
| `tools/capture.c` | Saves a test picture |
| `tools/ov5647_isp.h` | Exposure and colour settings for your own program |

## Licence and credits

GPL-2.0-only. See [LICENSE](LICENSE).

The driver is based on GPL-licensed work, and the original copyright notices are kept in `ov5647_mipi.c`:

- The structure follows Allwinner's `imx219.c` and `ov5648_mipi.c`, from [Orange Pi's kernel source](https://github.com/orangepi-xunlong/linux-orangepi/tree/orange-pi-6.6-sun60iw2/bsp/drivers/vin/modules/sensor).
- The camera framework for kernel 6.18 comes from [Radxa's allwinner-bsp](https://github.com/radxa/allwinner-bsp). It is downloaded when you build. Only the patch is in this repository.
- The sensor's register tables come from the mainline Linux driver [`ov5647.c`](https://github.com/torvalds/linux/blob/v6.6/drivers/media/i2c/ov5647.c).

The colour values in `tools/ov5647_isp.h` come from [libcamera](https://git.libcamera.org/libcamera/libcamera.git/tree/src/ipa/rpi/vc4/data/ov5647.json). They are copyright Raspberry Pi Ltd, under the BSD 2-Clause licence included in that file.

This project isn't affiliated with Allwinner, Orange Pi, Raspberry Pi, OmniVision or Arducam.
Thank you for reading!

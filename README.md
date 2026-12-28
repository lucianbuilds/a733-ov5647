# OV5647 camera driver for the Allwinner A733

A Linux driver for the OV5647 image sensor on Allwinner A733 boards. The OV5647 is the 5 MP sensor in the original Raspberry Pi Camera Module (V1) and in compatible cameras, such as the Arducam 5MP OV5647.

Orange Pi's A733 system image has no driver for this sensor. This one plugs into VIN, the camera framework already in that image, so you don't have to replace the kernel or edit the device tree.

## What it was tested on

| | |
|---|---|
| Board | Orange Pi 4 Pro (Allwinner A733) |
| System | Orange Pi's Ubuntu image, version 1.1.0 |
| Kernel | `6.6.98-sun60iw2` |
| Camera | Arducam 5MP OV5647 Camera Module V1 |
| Picture mode | 1296x972, up to 30 frames per second |

Other A733 boards and kernels are untested. Read [Known limits](#known-limits) before you load it.

> **Save your work first.** This is a kernel driver, and the board froze once during early testing. If that happens, turn it off and on again.

## Install

Shut the board down before you connect the camera's ribbon cable. Then run everything below on the board.

**1. Get the code and build it.** The build takes the kernel headers from the package the image keeps in `/opt`, and downloads about 30 MB of Orange Pi's camera source.

```sh
sudo apt install git build-essential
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

```sh
gcc -O2 -DWITH_ISP -o capture tools/capture.c -lAWIspApi
./capture /dev/video0 1296 972 90 out.nv12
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

## Use the camera in your own program

- **Select the input first.** Call `VIDIOC_S_INPUT` with input 0 right after you open the device. Don't run `v4l2-ctl --all` on it. See [Known limits](#known-limits).
- **Use the multi-planar API.** The buffer type is `V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE`, and NV12 at 1296x972 is the tested format.
- **Run Allwinner's image library.** Auto exposure and white balance come from `libAWIspApi`, not from the driver. Without it, exposure and gain stay at fixed starting values.

[`tools/capture.c`](tools/capture.c) is a small example of all three.

## Known limits

- **Possible freeze.** The board froze once, at about the time `v4l2-ctl --all` was run. The suspected cause is the VIN framework being asked for settings before an input is selected. This isn't confirmed.
- **Dim rooms look dark, and colours have a pink cast.** This doesn't come from the driver. See [Dark or pink pictures](#dark-or-pink-pictures).
- **1920x1080 is untested.** The mode is in the driver, but only 1296x972 has been used.
- **One camera, on the first camera interface.** `load.sh` sets up only the interface the device tree calls `sensor0`. The other camera connectors are untested.
- **Built for one kernel version.** After a kernel update, run `./build.sh` again. If the new kernel changes the VIN framework, update `COMMIT` in `build.sh` to the matching source.

## Dark or pink pictures

Allwinner's image library controls exposure, gain and colour. It has no settings for the OV5647, so it borrows those of another sensor, the OV13850. That has two effects:

- **Dim rooms look dark and movement blurs.** The borrowed settings stop at 1/10 s exposure and 15.6x gain. In the tested room, the frame rate also fell to about 11 per second.
- **Colours have a pink cast.** The borrowed colour correction doesn't fit this sensor.

The driver itself accepts longer exposures, and gain up to 63.9x.

You can work around the dark picture in your own program. `allow_dim_light()` in [`tools/capture.c`](tools/capture.c) replaces the borrowed exposure table in the program's memory, with limits of 1/20 s and 62.5x. Call it before you start the library. Dim pictures get brighter but grainier. It depends on how the library version in the tested image stores its settings, so `capture` prints how many tables it replaced. If that is 0, the workaround had no effect.

There is no fix for the pink cast here. Your program can correct the colour balance after it reads each frame. The proper solution for both is a set of OV5647 settings for the library, and contributions are welcome.

## Troubleshooting

| What you see | What to do |
|---|---|
| `Drivers loaded, but no camera was found.` | Shut down, reseat the ribbon cable at both ends, and try the other camera connector. Then run `sudo dmesg \| grep -i ov5647`. |
| `unexpected chip id` in `dmesg` | Something answered, but it isn't an OV5647. Check the camera model. |
| `The driver was built for another kernel.` | Run `./build.sh` again. |
| `No kernel headers package in /opt.` | Get the `linux-headers` package that matches `uname -r`, then run `HEADERS_DEB=/path/to/file.deb ./build.sh`. |
| `modprobe: FATAL: Module vin_v4l2 is in use` | Close the program that is using the camera, then run `sudo ./load.sh` again. |
| The picture is dark or pink | See [Dark or pink pictures](#dark-or-pink-pictures). |
| `ISP_ERR` and `ISP_WARN` lines while capturing | Several of these appear in a working capture too. They matter only if no picture is saved. |

## How it works

VIN normally reads the sensor's name from the device tree. `load.sh` replaces that name with two options when it loads the framework: `ccm0=ov5647_mipi` for the driver and `i2c0_addr=0x6c` for the sensor's address. That is why the device tree doesn't change.

`load.sh` and the service also set `kernel.panic_on_oops=0` until the next restart. The image normally freezes the whole board on any kernel fault. With this setting, a fault stops only the affected program where possible.

| File | Purpose |
|---|---|
| `ov5647_mipi.c` | The driver |
| `build.sh` | Builds the driver for the running kernel |
| `load.sh` | Loads the driver until the next restart |
| `service/` | Loads the driver at every start |
| `tools/capture.c` | Saves a test picture |

## Licence and credits

GPL-2.0-only. See [LICENSE](LICENSE).

The driver is based on GPL-licensed work, and the original copyright notices are kept in `ov5647_mipi.c`:

- The structure follows Allwinner's `imx219.c` and `ov5648_mipi.c`, from [Orange Pi's kernel source](https://github.com/orangepi-xunlong/linux-orangepi/tree/orange-pi-6.6-sun60iw2/bsp/drivers/vin/modules/sensor).
- The sensor's register tables come from the mainline Linux driver [`ov5647.c`](https://github.com/torvalds/linux/blob/v6.6/drivers/media/i2c/ov5647.c).

This project isn't affiliated with Allwinner, Orange Pi, Raspberry Pi, OmniVision or Arducam.
Thank you for reading!

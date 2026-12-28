// SPDX-License-Identifier: GPL-2.0-only
/*
 * OV5647 (Raspberry Pi Camera Module V1 / Arducam 5MP) driver for the
 * Allwinner VIN camera framework, as used on the A733 (sun60iw2).
 *
 * Structure based on the Allwinner VIN drivers imx219.c and ov5648_mipi.c:
 *   Copyright(c) 2020 - 2023 Allwinner Technology Co.,Ltd. All rights reserved.
 *   Copyright (c) 2017, 2018 by Allwinnertech Co., Ltd.
 *   http://www.allwinnertech.com
 *   Authors: Zhao Wei <zhaowei@allwinnertech.com>
 *            Yang Feng <yangfeng@allwinnertech.com>
 *            Zheng ZeQun <zequnzheng@allwinnertech.com>
 *            Liang WeiJie <liangweijie@allwinnertech.com>
 *
 * Register tables from the mainline Linux driver drivers/media/i2c/ov5647.c:
 *   Copyright (C) 2016, Synopsys, Inc.
 *   Based on Samsung S5K6AAFX SXGA 1/6" 1.3M CMOS Image Sensor driver
 *   Copyright (C) 2011 Sylwester Nawrocki <s.nawrocki@samsung.com>
 *   Based on Omnivision OV7670 Camera Driver
 *   Copyright (C) 2006-7 Jonathan Corbet <corbet@lwn.net>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 */
#include "../../utility/vin_log.h"
#include <linux/init.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/i2c.h>
#include <linux/delay.h>
#include <linux/videodev2.h>
#include <linux/clk.h>
#include <media/v4l2-device.h>
#include <media/v4l2-mediabus.h>
#include <linux/io.h>
#include "camera.h"
#include "sensor_helper.h"

MODULE_DESCRIPTION("OV5647 sensor driver for Allwinner VIN");
MODULE_LICENSE("GPL");

#define MCLK		(24 * 1000 * 1000)	/* the camera board has its own 25 MHz clock */
#define I2C_ADDR	0x6c
#define SENSOR_NAME	"ov5647_mipi"
#define SENSOR_NUM	3

static struct regval_list sensor_binned_regs[] = {
	{0x0100, 0x00},
	{0x0103, 0x01},
	{REG_DLY, 0x0a},
	{0x3034, 0x1a},
	{0x3035, 0x21},
	{0x3036, 0x62},
	{0x303c, 0x11},
	{0x3106, 0xf5},
	{0x3827, 0xec},
	{0x370c, 0x03},
	{0x3612, 0x59},
	{0x3618, 0x00},
	{0x5000, 0x06},
	{0x5001, 0x00},	/* sensor's own white balance off: the ISP does it */
	{0x5002, 0x41},
	{0x5003, 0x08},
	{0x5a00, 0x08},
	{0x3000, 0x00},
	{0x3001, 0x00},
	{0x3002, 0x00},
	{0x3016, 0x08},
	{0x3017, 0xe0},
	{0x3018, 0x44},
	{0x301c, 0xf8},
	{0x301d, 0xf0},
	{0x3a18, 0x00},
	{0x3a19, 0xf8},
	{0x3c01, 0x80},
	{0x3b07, 0x0c},
	{0x3800, 0x00},
	{0x3801, 0x00},
	{0x3802, 0x00},
	{0x3803, 0x00},
	{0x3804, 0x0a},
	{0x3805, 0x3f},
	{0x3806, 0x07},
	{0x3807, 0xa3},
	{0x3808, 0x05},
	{0x3809, 0x10},
	{0x380a, 0x03},
	{0x380b, 0xcc},
	{0x380c, 0x07},
	{0x380d, 0x68},
	{0x3811, 0x0c},
	{0x3813, 0x06},
	{0x3814, 0x31},
	{0x3815, 0x31},
	{0x3630, 0x2e},
	{0x3632, 0xe2},
	{0x3633, 0x23},
	{0x3634, 0x44},
	{0x3636, 0x06},
	{0x3620, 0x64},
	{0x3621, 0xe0},
	{0x3600, 0x37},
	{0x3704, 0xa0},
	{0x3703, 0x5a},
	{0x3715, 0x78},
	{0x3717, 0x01},
	{0x3731, 0x02},
	{0x370b, 0x60},
	{0x3705, 0x1a},
	{0x3f05, 0x02},
	{0x3f06, 0x10},
	{0x3f01, 0x0a},
	{0x3a08, 0x01},
	{0x3a09, 0x28},
	{0x3a0a, 0x00},
	{0x3a0b, 0xf6},
	{0x3a0d, 0x08},
	{0x3a0e, 0x06},
	{0x3a0f, 0x58},
	{0x3a10, 0x50},
	{0x3a1b, 0x58},
	{0x3a1e, 0x50},
	{0x3a11, 0x60},
	{0x3a1f, 0x28},
	{0x4001, 0x02},
	{0x4004, 0x04},
	{0x4000, 0x09},
	{0x4837, 0x16},
	{0x4800, 0x24},
	{0x3503, 0x03},
	{0x3820, 0x41},
	{0x3821, 0x07},
	{0x350a, 0x00},
	{0x350b, 0x10},
	{0x3500, 0x00},
	{0x3501, 0x1a},
	{0x3502, 0xf0},
	{0x3212, 0xa0},
};

static struct regval_list sensor_1080p_regs[] = {
	{0x0100, 0x00},
	{0x0103, 0x01},
	{REG_DLY, 0x0a},
	{0x3034, 0x1a},
	{0x3035, 0x21},
	{0x3036, 0x62},
	{0x303c, 0x11},
	{0x3106, 0xf5},
	{0x3821, 0x06},
	{0x3820, 0x00},
	{0x3827, 0xec},
	{0x370c, 0x03},
	{0x3612, 0x5b},
	{0x3618, 0x04},
	{0x5000, 0x06},
	{0x5001, 0x00},	/* sensor's own white balance off: the ISP does it */
	{0x5002, 0x41},
	{0x5003, 0x08},
	{0x5a00, 0x08},
	{0x3000, 0x00},
	{0x3001, 0x00},
	{0x3002, 0x00},
	{0x3016, 0x08},
	{0x3017, 0xe0},
	{0x3018, 0x44},
	{0x301c, 0xf8},
	{0x301d, 0xf0},
	{0x3a18, 0x00},
	{0x3a19, 0xf8},
	{0x3c01, 0x80},
	{0x3b07, 0x0c},
	{0x380c, 0x09},
	{0x380d, 0x70},
	{0x3814, 0x11},
	{0x3815, 0x11},
	{0x3708, 0x64},
	{0x3709, 0x12},
	{0x3808, 0x07},
	{0x3809, 0x80},
	{0x380a, 0x04},
	{0x380b, 0x38},
	{0x3800, 0x01},
	{0x3801, 0x5c},
	{0x3802, 0x01},
	{0x3803, 0xb2},
	{0x3804, 0x08},
	{0x3805, 0xe3},
	{0x3806, 0x05},
	{0x3807, 0xf1},
	{0x3811, 0x04},
	{0x3813, 0x02},
	{0x3630, 0x2e},
	{0x3632, 0xe2},
	{0x3633, 0x23},
	{0x3634, 0x44},
	{0x3636, 0x06},
	{0x3620, 0x64},
	{0x3621, 0xe0},
	{0x3600, 0x37},
	{0x3704, 0xa0},
	{0x3703, 0x5a},
	{0x3715, 0x78},
	{0x3717, 0x01},
	{0x3731, 0x02},
	{0x370b, 0x60},
	{0x3705, 0x1a},
	{0x3f05, 0x02},
	{0x3f06, 0x10},
	{0x3f01, 0x0a},
	{0x3a08, 0x01},
	{0x3a09, 0x4b},
	{0x3a0a, 0x01},
	{0x3a0b, 0x13},
	{0x3a0d, 0x04},
	{0x3a0e, 0x03},
	{0x3a0f, 0x58},
	{0x3a10, 0x50},
	{0x3a1b, 0x58},
	{0x3a1e, 0x50},
	{0x3a11, 0x60},
	{0x3a1f, 0x28},
	{0x4001, 0x02},
	{0x4004, 0x04},
	{0x4000, 0x09},
	{0x4837, 0x19},
	{0x4800, 0x34},
	{0x3503, 0x03},
};

static struct regval_list sensor_fmt_raw[] = {
};

static int sensor_g_exp(struct v4l2_subdev *sd, __s32 *value)
{
	*value = to_state(sd)->exp;
	return 0;
}

static int sensor_g_gain(struct v4l2_subdev *sd, __s32 *value)
{
	*value = to_state(sd)->gain;
	return 0;
}

/* exp_val is in 1/16 lines, as are registers 0x3500-0x3502 */
static int sensor_s_exp(struct v4l2_subdev *sd, unsigned int exp_val)
{
	struct sensor_info *info = to_state(sd);
	unsigned int vts = info->current_wins ? info->current_wins->vts : 1435;
	unsigned int lines;

	exp_val = clamp_t(unsigned int, exp_val, 4 << 4, 0xfffff);
	lines = exp_val >> 4;
	if (lines > vts - 4)
		vts = min_t(unsigned int, lines + 4, 32767);

	sensor_write(sd, 0x380f, vts & 0xff);
	sensor_write(sd, 0x380e, vts >> 8);
	sensor_write(sd, 0x3502, exp_val & 0xff);
	sensor_write(sd, 0x3501, (exp_val >> 8) & 0xff);
	sensor_write(sd, 0x3500, (exp_val >> 16) & 0x0f);
	info->exp = exp_val;
	return 0;
}

static int sensor_s_gain(struct v4l2_subdev *sd, int gain_val)
{
	struct sensor_info *info = to_state(sd);

	gain_val = clamp(gain_val, 16, 0x3ff);
	sensor_write(sd, 0x350b, gain_val & 0xff);
	sensor_write(sd, 0x350a, (gain_val >> 8) & 0x3);
	info->gain = gain_val;
	return 0;
}

static int sensor_s_exp_gain(struct v4l2_subdev *sd, struct sensor_exp_gain *eg)
{
	sensor_s_exp(sd, eg->exp_val);
	sensor_s_gain(sd, eg->gain_val);
	return 0;
}

static int sensor_power(struct v4l2_subdev *sd, int on)
{
	switch (on) {
	case STBY_ON:
		sensor_write(sd, 0x0100, 0x00);
		break;
	case STBY_OFF:
		sensor_write(sd, 0x0100, 0x01);
		break;
	case PWR_ON:
		cci_lock(sd);
		vin_gpio_set_status(sd, PWDN, 1);
		vin_gpio_set_status(sd, RESET, 1);
		vin_gpio_write(sd, PWDN, CSI_GPIO_LOW);
		vin_gpio_write(sd, RESET, CSI_GPIO_LOW);
		usleep_range(1000, 1200);
		vin_set_mclk_freq(sd, MCLK);
		vin_set_mclk(sd, ON);
		vin_gpio_write(sd, POWER_EN, CSI_GPIO_HIGH);
		vin_set_pmu_channel(sd, IOVDD, ON);
		vin_set_pmu_channel(sd, AVDD, ON);
		vin_set_pmu_channel(sd, DVDD, ON);
		usleep_range(10000, 12000);
		/* high = camera board powered */
		vin_gpio_write(sd, PWDN, CSI_GPIO_HIGH);
		vin_gpio_write(sd, RESET, CSI_GPIO_HIGH);
		msleep(50);
		cci_unlock(sd);
		break;
	case PWR_OFF:
		cci_lock(sd);
		vin_set_mclk(sd, OFF);
		vin_gpio_write(sd, POWER_EN, CSI_GPIO_LOW);
		vin_set_pmu_channel(sd, DVDD, OFF);
		vin_set_pmu_channel(sd, AVDD, OFF);
		vin_set_pmu_channel(sd, IOVDD, OFF);
		vin_gpio_write(sd, PWDN, CSI_GPIO_LOW);
		vin_gpio_write(sd, RESET, CSI_GPIO_LOW);
		vin_gpio_set_status(sd, RESET, 0);
		vin_gpio_set_status(sd, PWDN, 0);
		cci_unlock(sd);
		break;
	default:
		return -EINVAL;
	}
	return 0;
}

static int sensor_reset(struct v4l2_subdev *sd, u32 val)
{
	if (val > 1)
		return -EINVAL;
	vin_gpio_write(sd, RESET, val ? CSI_GPIO_LOW : CSI_GPIO_HIGH);
	usleep_range(10000, 12000);
	return 0;
}

static int sensor_detect(struct v4l2_subdev *sd)
{
	data_type hi = 0, lo = 0;
	int ret;

	ret = sensor_read(sd, 0x300a, &hi);
	if (ret < 0)
		return -ENODEV;
	ret = sensor_read(sd, 0x300b, &lo);
	if (ret < 0 || hi != 0x56 || lo != 0x47) {
		sensor_err("unexpected chip id 0x%02x%02x\n", hi, lo);
		return -ENODEV;
	}
	sensor_print("found OV5647\n");
	return 0;
}

static int sensor_init(struct v4l2_subdev *sd, u32 val)
{
	struct sensor_info *info = to_state(sd);
	int ret = sensor_detect(sd);

	if (ret) {
		sensor_err("chip found is not an target chip.\n");
		return ret;
	}
	info->focus_status = 0;
	info->low_speed = 0;
	info->width = 1296;
	info->height = 972;
	info->hflip = 0;
	info->vflip = 0;
	info->exp = 800 << 4;
	info->gain = 32;
	info->tpf.numerator = 1;
	info->tpf.denominator = 30;
	info->preview_first_flag = 1;
	return 0;
}

static long sensor_ioctl(struct v4l2_subdev *sd, unsigned int cmd, void *arg)
{
	struct sensor_info *info = to_state(sd);

	switch (cmd) {
	case GET_CURRENT_WIN_CFG:
		if (!info->current_wins)
			return -1;
		memcpy(arg, info->current_wins, sizeof(*info->current_wins));
		return 0;
	case SET_FPS:
		return 0;
	case VIDIOC_VIN_SENSOR_EXP_GAIN:
		return sensor_s_exp_gain(sd, arg);
	case VIDIOC_VIN_SENSOR_CFG_REQ:
		sensor_cfg_req(sd, arg);
		return 0;
	default:
		return -EINVAL;
	}
}

static struct sensor_format_struct sensor_formats[] = {
	{
		.desc = "Raw RGB Bayer",
		.mbus_code = MEDIA_BUS_FMT_SBGGR10_1X10,
		.regs = sensor_fmt_raw,
		.regs_size = ARRAY_SIZE(sensor_fmt_raw),
		.bpp = 1
	},
};

static struct sensor_win_size sensor_win_sizes[] = {
	{	/* 1080p, centre crop */
		.width = 1920, .height = 1080,
		.hts = 2416, .vts = 1104,
		.pclk = 81666700,
		.mipi_bps = 408 * 1000 * 1000,
		.fps_fixed = 30,
		.bin_factor = 1,
		.intg_min = 4 << 4, .intg_max = (1104 - 4) << 4,
		.gain_min = 1 << 4, .gain_max = 32 << 4,
		.regs = sensor_1080p_regs,
		.regs_size = ARRAY_SIZE(sensor_1080p_regs),
	},
	{	/* 2x2 binned, full field of view */
		.width = 1296, .height = 972,
		.hts = 1896, .vts = 1435,
		.pclk = 81666700,
		.mipi_bps = 408 * 1000 * 1000,
		.fps_fixed = 30,
		.bin_factor = 2,
		.intg_min = 4 << 4, .intg_max = (1435 - 4) << 4,
		.gain_min = 1 << 4, .gain_max = 32 << 4,
		.regs = sensor_binned_regs,
		.regs_size = ARRAY_SIZE(sensor_binned_regs),
	},
};

static int sensor_s_stream(struct v4l2_subdev *sd, int enable)
{
	struct sensor_info *info = to_state(sd);
	struct sensor_win_size *w = info->current_wins;
	int ret;

	if (!w)
		return -EINVAL;
	sensor_print("%s on = %d, %d*%d %x\n", __func__, enable,
		     w->width, w->height, info->fmt->mbus_code);

	if (!enable) {
		sensor_write(sd, 0x4800, 0x25);
		sensor_write(sd, 0x4202, 0x0f);
		sensor_write(sd, 0x300d, 0x01);
		return 0;
	}

	ret = sensor_write_array(sd, w->regs, w->regs_size);
	if (ret < 0) {
		sensor_err("writing mode registers failed\n");
		return ret;
	}
	info->width = w->width;
	info->height = w->height;
	sensor_s_exp(sd, info->exp);
	sensor_s_gain(sd, info->gain);
	sensor_write(sd, 0x4814, 0x2a);	/* virtual channel 0 */
	sensor_write(sd, 0x4800, 0x04);	/* continuous clock */
	sensor_write(sd, 0x4202, 0x00);
	sensor_write(sd, 0x300d, 0x00);
	return sensor_write(sd, 0x0100, 0x01);
}

static int sensor_g_mbus_config(struct v4l2_subdev *sd, unsigned int pad,
				struct v4l2_mbus_config *cfg)
{
	cfg->type = V4L2_MBUS_CSI2_DPHY;
	cfg->bus.mipi_csi2.num_data_lanes = 0 | V4L2_MBUS_CSI2_2_LANE | V4L2_MBUS_CSI2_CHANNEL_0;
	return 0;
}

static int sensor_g_ctrl(struct v4l2_ctrl *ctrl)
{
	struct sensor_info *info = container_of(ctrl->handler, struct sensor_info, handler);

	switch (ctrl->id) {
	case V4L2_CID_GAIN:
		return sensor_g_gain(&info->sd, &ctrl->val);
	case V4L2_CID_EXPOSURE:
		return sensor_g_exp(&info->sd, &ctrl->val);
	}
	return -EINVAL;
}

static int sensor_s_ctrl(struct v4l2_ctrl *ctrl)
{
	struct sensor_info *info = container_of(ctrl->handler, struct sensor_info, handler);

	switch (ctrl->id) {
	case V4L2_CID_GAIN:
		return sensor_s_gain(&info->sd, ctrl->val);
	case V4L2_CID_EXPOSURE:
		return sensor_s_exp(&info->sd, ctrl->val);
	}
	return -EINVAL;
}

static const struct v4l2_ctrl_ops sensor_ctrl_ops = {
	.g_volatile_ctrl = sensor_g_ctrl,
	.s_ctrl = sensor_s_ctrl,
};

static const struct v4l2_subdev_core_ops sensor_core_ops = {
	.reset = sensor_reset,
	.init = sensor_init,
	.s_power = sensor_power,
	.ioctl = sensor_ioctl,
#if IS_ENABLED(CONFIG_COMPAT)
	.compat_ioctl32 = sensor_compat_ioctl32,
#endif
};

static const struct v4l2_subdev_video_ops sensor_video_ops = {
	.s_stream = sensor_s_stream,
};

static const struct v4l2_subdev_pad_ops sensor_pad_ops = {
	.enum_mbus_code = sensor_enum_mbus_code,
	.enum_frame_size = sensor_enum_frame_size,
	.get_fmt = sensor_get_fmt,
	.set_fmt = sensor_set_fmt,
	.get_mbus_config = sensor_g_mbus_config,
};

static const struct v4l2_subdev_ops sensor_ops = {
	.core = &sensor_core_ops,
	.video = &sensor_video_ops,
	.pad = &sensor_pad_ops,
};

/* one per camera connector; the same driver name may be probed on each */
static struct cci_driver cci_drv[SENSOR_NUM] = {
	{ .name = SENSOR_NAME, .addr_width = CCI_BITS_16, .data_width = CCI_BITS_8 },
	{ .name = SENSOR_NAME "_2", .addr_width = CCI_BITS_16, .data_width = CCI_BITS_8 },
	{ .name = SENSOR_NAME "_3", .addr_width = CCI_BITS_16, .data_width = CCI_BITS_8 },
};
static unsigned long cci_used;

static int sensor_init_controls(struct v4l2_subdev *sd)
{
	struct sensor_info *info = to_state(sd);
	struct v4l2_ctrl_handler *h = &info->handler;
	struct v4l2_ctrl *ctrl;

	v4l2_ctrl_handler_init(h, 2);
	ctrl = v4l2_ctrl_new_std(h, &sensor_ctrl_ops, V4L2_CID_EXPOSURE, 0, 65536 * 16, 1, 0);
	if (ctrl)
		ctrl->flags |= V4L2_CTRL_FLAG_VOLATILE;
	v4l2_ctrl_new_std(h, &sensor_ctrl_ops, V4L2_CID_GAIN, 1 * 1600, 256 * 1600, 1, 1 * 1600);
	if (h->error) {
		int ret = h->error;

		v4l2_ctrl_handler_free(h);
		return ret;
	}
	sd->ctrl_handler = h;
	return 0;
}

static int sensor_probe(struct i2c_client *client)
{
	struct sensor_info *info;
	int i;

	if (!client)
		return -ENODEV;
	for (i = 0; i < SENSOR_NUM; i++)
		if (!test_and_set_bit(i, &cci_used))
			break;
	if (i == SENSOR_NUM)
		return -EBUSY;

	info = kzalloc(sizeof(*info), GFP_KERNEL);
	if (!info) {
		clear_bit(i, &cci_used);
		return -ENOMEM;
	}
	mutex_init(&info->lock);
	cci_dev_probe_helper(&info->sd, client, &sensor_ops, &cci_drv[i]);
	sensor_init_controls(&info->sd);
#if IS_ENABLED(CONFIG_SAME_I2C)
	info->sensor_i2c_addr = I2C_ADDR >> 1;
#endif
	info->fmt = &sensor_formats[0];
	info->fmt_pt = &sensor_formats[0];
	info->win_pt = &sensor_win_sizes[0];
	info->fmt_num = ARRAY_SIZE(sensor_formats);
	info->win_size_num = ARRAY_SIZE(sensor_win_sizes);
	info->sensor_field = V4L2_FIELD_NONE;
	info->af_first_flag = 1;
	return 0;
}

static void sensor_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct cci_driver *drv = v4l2_get_subdev_hostdata(sd);

	cci_dev_remove_helper(client, drv);
	clear_bit(drv - cci_drv, &cci_used);
	v4l2_ctrl_handler_free(&to_state(sd)->handler);
	kfree(to_state(sd));
}

static const struct i2c_device_id sensor_id[] = {
	{ SENSOR_NAME, 0 },
	{}
};
MODULE_DEVICE_TABLE(i2c, sensor_id);

static struct i2c_driver sensor_driver = {
	.driver = {
		.owner = THIS_MODULE,
		.name = SENSOR_NAME,
	},
	.probe = sensor_probe,
	.remove = sensor_remove,
	.id_table = sensor_id,
};

static __init int init_sensor(void)
{
	return cci_dev_init_helper(&sensor_driver);
}

static __exit void exit_sensor(void)
{
	cci_dev_exit_helper(&sensor_driver);
}

VIN_INIT_DRIVERS(init_sensor);
module_exit(exit_sensor);

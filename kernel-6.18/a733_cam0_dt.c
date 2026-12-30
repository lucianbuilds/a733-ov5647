// SPDX-License-Identifier: GPL-2.0-only
/* Applies a733-cam0.dtbo to the running device tree. Boot files stay as they are. */
#include <linux/module.h>
#include <linux/of.h>
#include "a733-cam0.h"
static int ovcs = -1;
static int __init cam_dt_init(void)
{
	int ret = of_overlay_fdt_apply(a733_cam0_dtbo, sizeof(a733_cam0_dtbo), &ovcs, NULL);

	if (ret && ovcs > 0)
		of_overlay_remove(&ovcs);
	return ret;
}
/* No exit function: the camera drivers hold these devices until a restart. */
module_init(cam_dt_init);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Enables the first camera connector on Allwinner A733 boards");

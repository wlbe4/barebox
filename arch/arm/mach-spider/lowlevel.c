// SPDX-License-Identifier:     GPL-2.0+

#include <linux/types.h>
#include <mach/spider/lowlevel.h>
#include <asm/barebox-arm-head.h>

void spider_lowlevel_init(void)
{
	arm_cpu_lowlevel_init();
	/*
	 * not yet relocated, only do writel/readl for stuff that's
	 * critical to run early. No global variables allowed.
	 */
}

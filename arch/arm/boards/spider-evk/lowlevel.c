#include <common.h>
#include <asm/barebox-arm.h>
#include <mach/spider/lowlevel.h>

#define BASE_ADDR       (0xD000307000)
#define GPRAM_ADDR      (0xC000000000)
#define MY_STACK_TOP    (0xC000000000 + SZ_2M) // Set the stack 2MB from GPRAM start (excatly in the middle)
static inline void spider_serial_putc(void *base, int c)
{
//     if (!(readl(base + UCR1) & UCR1_UARTEN))
//             return;
//
//     while (!(readl(base + USR2) & USR2_TXDC));
//
//     writel(c, base + URTX0);
}

ENTRY_FUNCTION_WITHSTACK(start_spider_mk1_evk, MY_STACK_TOP, r0, r1, r2)
{
       extern char __dtb_spider_mk1_evk_start[];

       spider_lowlevel_init();

       relocate_to_current_adr();
       setup_c();

       pbl_set_putc(spider_serial_putc, (void *)BASE_ADDR);

       barebox_arm_entry(GPRAM_ADDR, SZ_2M, __dtb_spider_mk1_evk_start);
}

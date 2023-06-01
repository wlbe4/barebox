#include <common.h>
#include <asm/barebox-arm.h>
#include <mach/spider/lowlevel.h>

#define UARTBASE        (0xD000307000)
#define DRAM_ADDR       (0x00000000)
// Setup the PBL stack (The barebox stack will be set to DRAM_ADDR+SZ_128M. See the call to barebox_arm_entry)
//#define MY_STACK_TOP    (0x00000000 + SZ_128M) // Set the stack 128MB from DRAM start

#define MY_STACK_TOP    (0xC000000000 + SZ_2M)

static inline void spider_serial_putc(void *base, int c)
{
    writel(c, base);
}

void fw_print(const char * msg);

void fw_print(const char * msg)
{
    while (*msg)
    {
        spider_serial_putc((void *)UARTBASE,*msg++);
    }
}

ENTRY_FUNCTION_WITHSTACK(start_spider_mk1_evk, MY_STACK_TOP, r0, r1, r2)
{
    extern char __dtb_spider_mk1_evk_start[];
    fw_print("Hi start_spider_mk1_evk\n");
    spider_lowlevel_init();
    relocate_to_current_adr();
    setup_c();
    pbl_set_putc(spider_serial_putc, (void *)UARTBASE);
    //fw_print("Wait");
    //{
    //    volatile int bp = 1; while(bp == 1) {}
    //}
    barebox_arm_entry(DRAM_ADDR, SZ_128M, __dtb_spider_mk1_evk_start);
}

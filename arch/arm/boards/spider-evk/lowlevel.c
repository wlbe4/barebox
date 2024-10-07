#include <common.h>
#include <asm/barebox-arm.h>
#include <firmware.h>
#include <mach/spider/lowlevel.h>

#define DRAM_ADDR       (0x00000000)
// Setup the PBL stack (The barebox stack will be set to DRAM_ADDR+SZ_128M. See the call to barebox_arm_entry)
//#define MY_STACK_TOP    (0x00000000 + SZ_128M) // Set the stack 128MB from DRAM start

/*
If we use stack 0 and hence let barebox skip the stack setting we have issue with cache.
When we first enter spider_lowlevel_init (called from __start_spider_mk1_evk.constprop.0),
The stack was part of GPRAM that has non-secure properies + data cache enable.
Then, after return from arm_cpu_lowlevel_init, the memory region was changed to secure by:
      90699 ns  ES  (000000c00000008c:d2800020) O el3h:	mov	x0,	#0x1	//	#1 	(arm_cpu_lowlevel_init)
                    R X0 (AARCH64) 00000000 00000001
      90701 ns  ES  (000000c000000090:b2760000) O el3h:	orr	x0,	x0,	#0x400 	(arm_cpu_lowlevel_init)
      90701 ns  ES  (000000c000000094:d51e1100) O el3h:	msr	scr_el3,	x0 	(arm_cpu_lowlevel_init)
                    R X0 (AARCH64) 00000000 00000401
                    R SCR_EL3 (AARCH64) 00000401
      90705 ns  ES  (000000c000000098:d51e115f) O el3h:	msr	cptr_el3,	xzr 	(arm_cpu_lowlevel_init)
                    R CPTR_EL3 (AARCH64) 00000000
      90709 ns  ES  (000000c00000009c:d53e1000) O el3h:	mrs	x0,	sctlr_el3 	(arm_cpu_lowlevel_init)
                    R X0 (AARCH64) 00000000 00c5183d
      90810 ns  ES  (000000c0000000a0:58000181) O el3h:	ldr	x1,	d0	<done+0x4> 	(arm_cpu_lowlevel_init)
                    LD 000000c0000000d0  ........ ........ 00000000 0020100f  NS:c0000000d0
                    R X1 (AARCH64) 00000000 0020100f
      90812 ns  ES  (000000c0000000a4:8a210000) O el3h:	bic	x0,	x0,	x1 	(arm_cpu_lowlevel_init)
                    R X0 (AARCH64) 00000000 00c50830
      90813 ns  ES  (000000c0000000a8:d51e1000) O el3h:	msr	sctlr_el3,	x0 	(arm_cpu_lowlevel_init)
                    R SCTLR_EL3 (AARCH64) 00c50830
      90816 ns  ES  (000000c0000000ac:d5033fdf) O el3h:	isb 	(arm_cpu_lowlevel_init)
      90881 ns  ES  (000000c0000000b0:14000007) O el3h:	b	cc	<done> 	(arm_cpu_lowlevel_init)
      90986 ns  ES  (000000c0000000cc:d65f03c0) O el3h:	ret 	(done)
      95987 ns  ES  (000000c000000be8:a8c17bfd) O el3h:	ldp	x29,	x30,	[sp],	#16 	(spider_lowlevel_init)
                    LD 000000c0003fffa0  00000000 00000000 00000000 00000000   S:c0003fffa0
*/

#define MY_STACK_TOP    (0xC000000000 + SZ_2M)

//////////////////////////////////////////////////////
#define UARTBASE        (0xD000307000)
//#define GCSRBASE        (0xD0001A0000)
//#define SCRATCH_1       (0x18)
//#define USE_GCSR_ADDR   (0xC0003FFFF0)

// #define RUN_ON_GPRAM
#ifdef RUN_ON_GPRAM
// start.c: memory at 0xc000080000, size 0x00300000
// This address is passed to barebox to let it know SRAM free space for it to use
#define GPRAM_ADDR      (0xC000000000 + SZ_512K)
// This size  is passed to barebox to let it know the total size of SRAM it can use
#define GPRAM_SIZE      (SZ_4M - SZ_1M)
#endif
#define OFFSET_LSR          0x14    // Line Status Register
#define FR_TX_Fifo_Full     0x20
static inline void spider_serial_putc(void *base, int c)
{
#ifdef GCSRBASE
    writel(c, (void*)(GCSRBASE+SCRATCH_1));
#else
#if !defined(QEMU_RUN)
    uint64_t lsr_reg = ((uint64_t)base) + OFFSET_LSR;
    while ((readl(lsr_reg) & FR_TX_Fifo_Full) == 0) ;
#endif
    writel(c, base);
#endif
}

void fw_print(const char * msg);
//uint64_t read_program_counter(void) {
//    uint64_t pc;
//    __asm__ volatile ("adr %0, 1f\n1:" : "=r" (pc));
//    return pc;
//}

void fw_print(const char * msg)
{
//    uint64_t pc = read_program_counter();
//    char pc_string[256];
//    char *p_pc_str = pc_string;
//    sprintf(pc_string,"PC: 0x%llx ",pc);
//    while (*p_pc_str)
//    {
//        spider_serial_putc((void *)UARTBASE,*p_pc_str++);
//    }
    while (*msg)
    {
        spider_serial_putc((void *)UARTBASE,*msg++);
    }
}

#define SPIDER_ATF_BL31_SIZE_LIMIT      SZ_64K
#define SPIDER_ATF_BL33_BASE_ADDR		0x8000              //(0x00000000+SZ_128M)
#define SPIDER_ATF_BL31_BASE_ADDR       (0x00000000+SZ_256M)

/**
 * imx8m_atf_load_bl31 - Load ATF BL31 blob and transfer control to it
 *
 * @fw:		Pointer to the BL31 blob
 * @fw_size:	Size of the BL31 blob
 * @atf_dest:	Place where the BL31 is copied to and executed
 *
 * This function:
 *
 *     1. Copies built-in BL31 blob to an address Spider's BL31
 *        expects to be placed (TF-A v2.8+ is position-independent)
 *
 *     2. Sets up temporary stack pointer for EL2, which is execution
 *        level that BL31 will drop us off at after it completes its
 *        initialization routine
 *
 *     3. Transfers control to BL31
 */

static __noreturn void spider_atf_start_bl31(const void *fw, size_t fw_size, void *atf_dest)
{
	void __noreturn (*bl31)(void) = atf_dest;
	BUG_ON(fw_size > SPIDER_ATF_BL31_SIZE_LIMIT);
	memcpy(bl31, fw, fw_size);
	asm volatile("msr sp_el2, %0" : :
		     "r" (atf_dest - 16) :
		     "cc");
	bl31();
	__builtin_unreachable();
}

//static void wave_dump(bool b_enable)
//{
//    if (b_enable)
//        writel((uint32_t)2, 0xd00018A128);       // led_status_3
//    else
//        writel((uint32_t)0, 0xd00018A128);       // led_status_3
//}

void spider_load_bl31(void);
void spider_load_bl31(void)
{
	/*
	 * If we are in EL3 we are running for the first time and need to
	 * initialize the power supplies, DRAM and run TF-A (BL31).
	 * The TF-A will then jump to DRAM in EL2.
	 */
	if (current_el() == 3) {
		size_t bl31_size;
		const uint8_t *bl31;
		//enum bootsource src;
		//int instance;

		//mnt_reform_setup_uart();

		//mnt_reform_init_power();

		//imx8mq_ddr_init(&mnt_reform_dram_timing, DRAM_TYPE_LPDDR4);

		//imx8mq_get_boot_source(&src, &instance);
		//switch (src) {
		//case BOOTSOURCE_MMC:
		//	imx8m_esdhc_load_image(instance, false);
		//	break;
		//case BOOTSOURCE_SERIAL:
		//	imx8m_esdhc_load_image(1, false);
		//	break;
		//default:
		//	printf("Unhandled bootsource BOOTSOURCE_%d\n", src);
		//	hang();
		//}

		/*
		 * On completion the TF-A will jump to SPIDER_ATF_BL33_BASE_ADDR
		 * in EL2. Copy the image there, but replace the PBL part of
		 * that image with ourselves. On a high assurance boot only the
		 * currently running code is validated and contains the checksum
		 * for the piggy data, so we need to ensure that we are running
		 * the same code in DRAM.
		 */
        printf("Copy 0x%08lx bytes of PBL from %p to 0x%08lx\n",barebox_image_size,__image_start,(unsigned long int)SPIDER_ATF_BL33_BASE_ADDR);
		memcpy((void *)SPIDER_ATF_BL33_BASE_ADDR,
		       __image_start, barebox_image_size);

		get_builtin_firmware(spider_bl31_bin, &bl31, &bl31_size);
        //wave_dump(1);
		spider_atf_start_bl31(bl31, bl31_size,(void *)SPIDER_ATF_BL31_BASE_ADDR);
	}
}

#define LOAD_BL31_ENTER_EL2
ENTRY_FUNCTION_WITHSTACK(start_spider_mk1_evk, MY_STACK_TOP, r0, r1, r2)
{
    extern char __dtb_spider_mk1_evk_start[];
    uint32_t i = 16;
    while (i-->0) {
        fw_print("*");
    }
    fw_print("\n");
    fw_print(__DATE__ " " __TIME__ " ");
    fw_print("start_spider_mk1_evk\n");
    spider_lowlevel_init();
    relocate_to_current_adr();
    setup_c();
    pbl_set_putc(spider_serial_putc, (void *)UARTBASE);
#ifdef RUN_ON_GPRAM
    fw_print("Running from GPRAM\n");
    barebox_arm_entry(GPRAM_ADDR, GPRAM_SIZE, __dtb_spider_mk1_evk_start);
#else
#ifdef LOAD_BL31_ENTER_EL2
    spider_load_bl31();
#endif
    //fw_print("Wait B4 calling barebox_arm_entry...");
    //{
    //    volatile int bp = 1;
    //    wave_dump(0);
    //    while(bp == 1) {}
    //}

	/*
	 * Standard entry we hit once we initialized both DDR and ATF
	 */    
    barebox_arm_entry(SPIDER_ATF_BL33_BASE_ADDR, SZ_128M-SPIDER_ATF_BL33_BASE_ADDR, __dtb_spider_mk1_evk_start);
#endif
}

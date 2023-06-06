#include <common.h>
#include <asm/barebox-arm.h>
#include <firmware.h>
#include <mach/spider/lowlevel.h>

#define DRAM_ADDR       (0x00000000)
// Setup the PBL stack (The barebox stack will be set to DRAM_ADDR+SZ_128M. See the call to barebox_arm_entry)
//#define MY_STACK_TOP    (0x00000000 + SZ_128M) // Set the stack 128MB from DRAM start

#define MY_STACK_TOP    (0xC000000000 + SZ_2M)
#define UARTBASE        (0xD000307000)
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

#define SPIDER_ATF_BL31_SIZE_LIMIT      SZ_64K
#define SPIDER_ATF_BL33_BASE_ADDR		(0x00000000+SZ_128M)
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

		spider_atf_start_bl31(bl31, bl31_size,(void *)SPIDER_ATF_BL31_BASE_ADDR);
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
    spider_load_bl31();
	/*
	 * Standard entry we hit once we initialized both DDR and ATF
	 */    
    barebox_arm_entry(DRAM_ADDR, SZ_128M, __dtb_spider_mk1_evk_start);
}

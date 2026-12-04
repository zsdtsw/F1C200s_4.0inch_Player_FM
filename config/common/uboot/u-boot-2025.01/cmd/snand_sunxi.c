// SPDX-License-Identifier: GPL-2.0+
/*
 * snand - direct-register SPI NAND read for Allwinner suniv (F1C100s/F1C200s)
 * + W25N01GV, using the same proven primitives as the SPL loader
 * (arch/arm/mach-sunxi/spl_spi_sunxi.c): RX FIFO drain before every burst,
 * buffer-read mode (SET FEATURES A0h=0x10), post-reset prime read and a
 * long OIP poll. The DM SPI/MTD stack hangs on this SoC, hence this cmd.
 *
 * snand <dram-addr> <nand-offset> <len>
 */

#include <command.h>
#include <vsprintf.h>
#include <asm/io.h>
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/kernel.h>

/* suniv SPI0: sun6i-style register layout, base 0x01C05000 */
#define SPI0_BASE		0x01C05000
#define PIO_BASE		0x01C20800
#define PC_CFG0			0x24
#define SUN6I_GCR		0x04
#define SUN6I_TCR		0x08
#define SUN6I_FIFO_STA		0x1C
#define SUN6I_CCTL		0x24
#define SUN6I_MBC		0x30
#define SUN6I_MTC		0x34
#define SUN6I_BCC		0x38
#define SUN6I_TXD		0x200
#define SUN6I_RXD		0x300

#define GCR_MASTER		BIT(1)
#define GCR_ENABLE		BIT(0)
#define GCR_SRST		BIT(31)
#define TCR_XCH			BIT(31)

#define CCM_AHB_GATING0		0x01C20060
#define CCM_BUS_SOFT_RST0	0x01C202C0
#define CCM_SPI0_CLK		0x01C200A0
#define SPI0_GATE_BIT		20

#define SPI_CLK_DIV32		0x100f	/* AHB 200MHz / 32 = 6.25MHz */

#define FIFO_STAT_MASK		0x7f

#define NAND_PAGESIZE		2048
#define READ_CHUNK_MAX		60	/* FIFO size, minus 4 bytes header */

static void spi_xfer(const u8 *txbuf, u32 txlen, u8 *rxbuf, u32 rxlen)
{
	uintptr_t base = SPI0_BASE;

	writel(txlen + rxlen, base + SUN6I_MBC);
	writel(txlen, base + SUN6I_MTC);
	writel(txlen, base + SUN6I_BCC);

	/* drain stale RX FIFO bytes before each burst (bounded) */
	{
		u32 dsp = 0;

		while ((readl(base + SUN6I_FIFO_STA) & FIFO_STAT_MASK) &&
		       ++dsp < 256)
			readb(base + SUN6I_RXD);
		if (dsp >= 256)
			printf("snand: drain stuck fsr=%08x\n",
			       readl(base + SUN6I_FIFO_STA));
	}

	for (u32 i = 0; i < txlen; i++)
		writeb(*(txbuf++), base + SUN6I_TXD);

	setbits_le32(base + SUN6I_TCR, TCR_XCH);

	{
		u32 spin = 0;

		while ((readl(base + SUN6I_FIFO_STA) & FIFO_STAT_MASK) <
		       txlen + rxlen) {
			if (++spin > 500000)
				break;
		}
		}

	for (u32 i = 0; i < txlen; i++)
		readb(base + SUN6I_RXD);

	while (rxlen-- > 0)
		*rxbuf++ = readb(base + SUN6I_RXD);
}

static void spi_read_data(u8 *buf, u32 addr, u32 len)
{
	u8 txbuf[4];
	u32 chunk;

	while (len > 0) {
		chunk = min(len, (u32)READ_CHUNK_MAX);
		txbuf[0] = 0x03;
		txbuf[1] = (u8)(addr >> 8);
		txbuf[2] = (u8)addr;
		txbuf[3] = 0; /* dummy */
		spi_xfer(txbuf, 4, buf, chunk);
		udelay(1);
		len -= chunk;
		buf += chunk;
		addr += chunk;
	}
}

static int spi_nand_switch_page(u32 page)
{
	u8 buf[4];
	unsigned count;

	buf[0] = 0x13;
	buf[1] = (u8)(page >> 16);
	buf[2] = (u8)(page >> 8);
	buf[3] = (u8)page;
	spi_xfer(buf, 4, NULL, 0);

	/* poll GET FEATURES B0h until OIP clears (tRD load time) */
	buf[0] = 0x0f;
	buf[1] = 0xc0;
	for (count = 0; count < 10000; count++) {
		udelay(1);
		spi_xfer(buf, 2, buf + 2, 1);
		if (!(buf[2] & 0x1))
			return 0;
	}

	return -ETIMEDOUT;
}

static void spi_nand_set_feat(u8 feat, u8 val)
{
	u8 buf[3];

	buf[0] = 0x01;
	buf[1] = feat;
	buf[2] = val;
	spi_xfer(buf, 3, NULL, 0);
}

static void spi_nand_reset(void)
{
	u8 buf[1];

	buf[0] = 0xff;
	spi_xfer(buf, 1, NULL, 0);
	/* tRST can be ~500us */
	udelay(600);
}

static int snand_read(u8 *dram, u32 off, u32 len)
{
	u32 remain = len;
	int ret;

	/* pinmux is left as SPL configured it; re-writing PC_CFG0 here
	 * was observed to make subsequent CCM MMIO accesses stall. */
	printf("snand: s1 skip-pins\n");

	printf("snand: ccm rst0 before=%08x gate before=%08x\n",
	       readl(CCM_BUS_SOFT_RST0), readl(CCM_AHB_GATING0));
	writel(readl(CCM_BUS_SOFT_RST0) | (1U << SPI0_GATE_BIT),
	       CCM_BUS_SOFT_RST0);
	printf("snand: ccm rst0 written\n");
	writel(readl(CCM_AHB_GATING0) | (1U << SPI0_GATE_BIT),
	       CCM_AHB_GATING0);
	printf("snand: s2 gate done\n");

	writel(SPI_CLK_DIV32, SPI0_BASE + SUN6I_CCTL);
	printf("snand: s3 cctl done\n");

	writel(GCR_MASTER | GCR_ENABLE | GCR_SRST, SPI0_BASE + SUN6I_GCR);
	{
		u32 spin = 0;

		while ((readl(SPI0_BASE + SUN6I_GCR) & GCR_SRST) &&
		       ++spin < 500000)
			;
		printf("snand: s4 srst spin=%u gcr=%08x\n", spin,
		       readl(SPI0_BASE + SUN6I_GCR));
	}


	spi_nand_set_feat(0xa0, 0x18); /* buffer read + on-die ECC, matching xfel */
	printf("snand: s5 bufmode\n");

	/* prime: first 13h+03h after reset may be swallowed */
	ret = spi_nand_switch_page(off / NAND_PAGESIZE);
	if (ret)
		return ret;
	spi_read_data(dram, 0, 4);
	printf("snand: primed, reading\n");

	while (remain > 0) {
		u32 in_page = min(remain,
				  (u32)(NAND_PAGESIZE - (off % NAND_PAGESIZE)));
		u32 page = off / NAND_PAGESIZE;

		ret = spi_nand_switch_page(page);
		if (ret) {
			printf("snand: page %u poll timeout\n", page);
			return ret;
		}
		spi_read_data(dram, off % NAND_PAGESIZE, in_page);
		remain -= in_page;
		dram += in_page;
		off += in_page;
		if ((page & 0x7f) == 0)
			printf(".");
	}
	printf("\n");

	/* Leave the SPI controller and pinmux as-is: re-writing PC_CFG0
	 * here was observed to corrupt subsequent execution in U-Boot
	 * proper (undefined instruction right after snand returns). */
	flush_dcache_all();

	return 0;
}

static int do_snand(struct cmd_tbl *cmdtp, int flag, int argc,
		    char *const argv[])
{
	ulong addr, off, len;

	if (argc != 4)
		return CMD_RET_USAGE;

	addr = simple_strtoul(argv[1], NULL, 16);
	off = simple_strtoul(argv[2], NULL, 16);
	len = simple_strtoul(argv[3], NULL, 16);

	printf("snand: called addr=%lx off=%lx len=%lx\n", addr, off, len);

	if (snand_read((u8 *)addr, (u32)off, (u32)len)) {
		printf("snand: read failed\n");
		return CMD_RET_FAILURE;
	}

	printf("snand: %lx bytes from 0x%lx to 0x%lx done\n", len, off, addr);
	printf("snand: first16=%02x %02x %02x %02x %02x %02x %02x %02x\n",
	       ((u8 *)addr)[0], ((u8 *)addr)[1], ((u8 *)addr)[2],
	       ((u8 *)addr)[3], ((u8 *)addr)[4], ((u8 *)addr)[5],
	       ((u8 *)addr)[6], ((u8 *)addr)[7]);
	return CMD_RET_SUCCESS;
}

U_BOOT_CMD(snand, 4, 0, do_snand,
	   "read from SPI NAND (W25N01GV) via direct register access",
	   "<dram-addr> <nand-offset> <len>");

/* dofel: erase SPI NAND block 0 (SPL) so BROM falls back to FEL on reset,
 * then watchdog-reset. Gives a console-driven path back to FEL without
 * touching the physical FEL button. */
static int do_dofel(struct cmd_tbl *cmdtp, int flag, int argc,
		    char *const argv[])
{
	u8 buf[4];
	unsigned count;

	printf("dofel: WAIT: SPI controller needs init first\n");
	/* WREN */
	buf[0] = 0x06;
	spi_xfer(buf, 1, NULL, 0);
	/* Block erase 0xd8, address 0 */
	buf[0] = 0xd8;
	buf[1] = 0;
	buf[2] = 0;
	buf[3] = 0;
	spi_xfer(buf, 4, NULL, 0);
	/* poll OIP */
	buf[0] = 0x0f;
	buf[1] = 0xc0;
	for (count = 0; count < 10000; count++) {
		udelay(1);
		spi_xfer(buf, 2, buf + 2, 1);
		if (!(buf[2] & 0x1))
			break;
	}
	printf("dofel: erase done, resetting\n");
	do_reset(cmdtp, flag, argc, argv);
	return CMD_RET_SUCCESS;
}

U_BOOT_CMD(dofel, 1, 0, do_dofel,
	   "erase SPL from SPI NAND and reset into FEL",
	   "dofel");


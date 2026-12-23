/* SPDX-License-Identifier: GPL-2.0-only */

#include <baseboard/smbus_rail.h>
#include <baseboard/variant.h>
#include <baseboard/xmp_ddr5.h>
#include <cf9_reset.h>
#include <console/console.h>
#include <delay.h>
#include <device/dram/common.h>
#include <device/dram/ddr5.h>
#include <device/smbus_host.h>
#include <types.h>

/*
 * XMP on DDR5 needs two sets of voltages before memory init. VDD and VDDQ come from the
 * power management IC (PMIC) on each DIMM. The supply of the memory controller comes
 * from the board. The vendor module c654e340-2db5-4896-bbc4-6ea45cfeb434 sets both.
 */

/* XMP 3.0 data in the SPD. Both blocks end with a CRC over the bytes before it. */
#define XMP_HEADER		0x280
#define  XMP_ID0		0x00	/* 0x0c */
#define  XMP_ID1		0x01	/* 0x4a */
#define  XMP_VERSION		0x02	/* Bits 7:4 major, 3:0 minor */
#define  XMP_ENABLED		0x03	/* Bit 0: profile 1, bit 1: profile 2, ... */
#define XMP_PROFILE1		0x2c0
#define  XMP_VPP		0x00	/* Voltages: bits 6:5 volts, bits 4:0 50 mV steps */
#define  XMP_VDD		0x01
#define  XMP_VDDQ		0x02
#define  XMP_VMEMCTRL		0x04
#define  XMP_TCK		0x05	/* Picoseconds, 16 bits */
#define  XMP_CAS		0x07	/* Supported CAS latencies, 5 bytes: bit 0 is 20, bit 1 is 22 */
#define  XMP_TAA		0x0d	/* Picoseconds, 16 bits, as the next ones */
#define  XMP_TRCD		0x0f
#define  XMP_TRP		0x11
#define  XMP_TRAS		0x13
#define XMP_BLOCK_SIZE		64
#define XMP_BLOCK_CRC		62

#define SPD_TCK_MIN		20	/* JEDEC part of the SPD, picoseconds, 16 bits */
#define CAS_MIN			20
#define CAS_MAX			98

/* FSP-M SpdProfileSelected values */
#define SPD_PROFILE_JEDEC	0
#define SPD_PROFILE_CUSTOM	1
#define SPD_PROFILE_XMP1	2
#define SPD_PROFILE_XMP2	3

/*
 * PMIC registers (JEDEC PMIC5000 family). The voltage registers hold 5 mV steps from
 * 800 mV in bits 7:1. That standard range ends at 1435 mV. PMICs that go higher use
 * another range (R2B bits 5:3) and some need a vendor password. Neither is used here.
 */
#define PMIC_ADDR(spd_addr)	((spd_addr) - 0x08)	/* SPD hub 0x50-0x57: PMIC 0x48-0x4f */
#define PMIC_VDD		0x21
#define PMIC_VDDQ		0x25
#define PMIC_RANGE		0x2b
#define  PMIC_RANGE_EXTENDED	(BIT(5) | BIT(4) | BIT(3))
#define PMIC_MODE		0x2f
#define  PMIC_PROGRAMMABLE	BIT(2)
#define PMIC_MV_BASE		800
#define PMIC_MV_STEP		5
#define PMIC_SETTLE_MS		10

#define DIMM_MV_DEFAULT		1100	/* JEDEC, VDD and VDDQ */
#define DIMM_MV_MAX		1435
#define DIMM_VPP_MV		1800

/* Memory controller supply. Default, minimum and step are from the vendor setup menu. */
static const struct smbus_rail memctrl_rail = {
	"Memory controller", NULL, VOLTAGE_CHIP_ADDR, 3,
	MEMCTRL_MV_DEFAULT, 1006, MEMCTRL_MV_MAX, MEMCTRL_MV_STEP
};

struct dimm {
	const uint8_t *spd;
	uint8_t pmic;
	unsigned int vdd;
	unsigned int vddq;
};

#define MAX_DIMMS		4

static size_t find_dimms(const FSP_M_CONFIG *cfg, struct dimm dimms[MAX_DIMMS])
{
	/* DDR5: physical channel 0 is MC0 channel 0, physical channel 1 is MC1 channel 0 */
	const uint32_t spd_ptrs[2][2] = {
		{ cfg->MemorySpdPtr000, cfg->MemorySpdPtr001 },
		{ cfg->MemorySpdPtr100, cfg->MemorySpdPtr101 },
	};
	size_t count = 0;

	_Static_assert(CONFIG_DIMMS_PER_CHANNEL == 2, "Slots do not match the SPD pointers");

	for (size_t ch = 0; ch < ARRAY_SIZE(spd_ptrs); ch++) {
		for (size_t slot = 0; slot < ARRAY_SIZE(spd_ptrs[ch]); slot++) {
			const uint8_t addr = variant_spd_info.smbus[ch].addr_dimm[slot];

			if (!spd_ptrs[ch][slot] || !addr)
				continue;
			dimms[count].spd = (const uint8_t *)(uintptr_t)spd_ptrs[ch][slot];
			dimms[count].pmic = PMIC_ADDR(addr);
			dimms[count].vdd = DIMM_MV_DEFAULT;
			dimms[count].vddq = DIMM_MV_DEFAULT;
			count++;
		}
	}
	return count;
}

static bool xmp_block_ok(const uint8_t *block)
{
	return ddr_crc16(block, XMP_BLOCK_CRC) ==
	       (block[XMP_BLOCK_CRC] | block[XMP_BLOCK_CRC + 1] << 8);
}

static unsigned int xmp_mv(uint8_t value)
{
	return ((value >> 5) & 3) * 1000 + (value & 0x1f) * 50;
}

/* Read the voltages of a profile. Returns false if this code can't or shouldn't use it. */
static bool read_xmp_profile(struct dimm *dimm, unsigned int index, unsigned int *memctrl)
{
	const uint8_t *header = &dimm->spd[XMP_HEADER];
	const uint8_t *profile = &dimm->spd[XMP_PROFILE1 + index * XMP_BLOCK_SIZE];
	unsigned int vpp, tck;

	if (header[XMP_ID0] != 0x0c || header[XMP_ID1] != 0x4a ||
	    header[XMP_VERSION] >> 4 != 3 || !xmp_block_ok(header) ||
	    !(header[XMP_ENABLED] & BIT(index)) || !xmp_block_ok(profile)) {
		printk(BIOS_ERR, "XMP: PMIC 0x%02x: no valid profile %u\n", dimm->pmic, index + 1);
		return false;
	}

	dimm->vdd = xmp_mv(profile[XMP_VDD]);
	dimm->vddq = xmp_mv(profile[XMP_VDDQ]);
	vpp = xmp_mv(profile[XMP_VPP]);
	*memctrl = MAX(*memctrl, xmp_mv(profile[XMP_VMEMCTRL]));
	tck = profile[XMP_TCK] | profile[XMP_TCK + 1] << 8;

	printk(BIOS_INFO, "XMP: PMIC 0x%02x: profile %u, tCK %u ps, VDD %u, VDDQ %u, VPP %u, "
	       "memory controller %u mV\n", dimm->pmic, index + 1, tck, dimm->vdd, dimm->vddq,
	       vpp, xmp_mv(profile[XMP_VMEMCTRL]));

	if (dimm->vdd < DIMM_MV_DEFAULT || dimm->vdd > DIMM_MV_MAX ||
	    dimm->vddq < DIMM_MV_DEFAULT || dimm->vddq > DIMM_MV_MAX || vpp != DIMM_VPP_MV) {
		printk(BIOS_ERR, "XMP: PMIC 0x%02x: voltages not supported\n", dimm->pmic);
		return false;
	}
	return true;
}

/* Only a PMIC in programmable mode takes new voltages. */
static bool pmic_programmable(const struct dimm *dimm)
{
	const int mode = smbus_read_byte(dimm->pmic, PMIC_MODE);

	return mode >= 0 && (mode & PMIC_PROGRAMMABLE);
}

static bool set_pmic_voltage(uint8_t pmic, uint8_t reg, unsigned int mv)
{
	const uint8_t code = (mv - PMIC_MV_BASE) / PMIC_MV_STEP;
	const int cur = smbus_read_byte(pmic, reg);
	uint8_t val;

	if (cur < 0)
		return false;
	if (cur >> 1 == code)
		return true;

	/* Bit 0 belongs to another setting */
	val = code << 1 | (cur & 1);
	printk(BIOS_INFO, "PMIC 0x%02x: R%02X 0x%02x -> 0x%02x (%u mV)\n", pmic, reg, cur, val, mv);
	if (smbus_write_byte(pmic, reg, val) < 0)
		return false;
	mdelay(PMIC_SETTLE_MS);
	return smbus_read_byte(pmic, reg) == val;
}

static bool set_dimm_voltages(const struct dimm *dimm, unsigned int vdd, unsigned int vddq)
{
	const int range = smbus_read_byte(dimm->pmic, PMIC_RANGE);
	const int cur = smbus_read_byte(dimm->pmic, PMIC_VDD);
	bool ok;

	if (range < 0 || cur < 0)
		return false;

	/* The codes below are only right in the standard range */
	if (range & PMIC_RANGE_EXTENDED) {
		smbus_write_byte(dimm->pmic, PMIC_RANGE, range & ~PMIC_RANGE_EXTENDED);
		if (smbus_read_byte(dimm->pmic, PMIC_RANGE) != (range & ~PMIC_RANGE_EXTENDED))
			return false;
	}

	/* Raise VDD first and lower it last, so that VDDQ never gets far above it */
	if (cur >> 1 <= (vdd - PMIC_MV_BASE) / PMIC_MV_STEP) {
		ok = set_pmic_voltage(dimm->pmic, PMIC_VDD, vdd);
		return ok && set_pmic_voltage(dimm->pmic, PMIC_VDDQ, vddq);
	}
	ok = set_pmic_voltage(dimm->pmic, PMIC_VDDQ, vddq);
	return set_pmic_voltage(dimm->pmic, PMIC_VDD, vdd) && ok;
}

static bool set_xmp(const FSP_M_CONFIG *cfg, struct dimm dimms[], size_t count,
		    unsigned int manual_memctrl)
{
	unsigned int memctrl = 0;

	if (!count || cfg->MemorySpdDataLen < SPD_SIZE_MAX_DDR5) {
		printk(BIOS_ERR, "XMP: no complete SPD data\n");
		return false;
	}

	/* Check everything before changing anything */
	for (size_t i = 0; i < count; i++) {
		if (!read_xmp_profile(&dimms[i], cfg->SpdProfileSelected - SPD_PROFILE_XMP1,
				      &memctrl))
			return false;
		if (!pmic_programmable(&dimms[i])) {
			printk(BIOS_ERR, "XMP: PMIC 0x%02x does not take new voltages\n",
			       dimms[i].pmic);
			return false;
		}
	}
	if (manual_memctrl)
		memctrl = manual_memctrl;
	if (memctrl > memctrl_rail.max) {
		printk(BIOS_ERR, "XMP: memory controller voltage not supported\n");
		return false;
	}

	if (!set_smbus_rail(&memctrl_rail, MAX(memctrl, memctrl_rail.def)))
		return false;

	for (size_t i = 0; i < count; i++)
		if (!set_dimm_voltages(&dimms[i], dimms[i].vdd, dimms[i].vddq)) {
			printk(BIOS_ERR, "XMP: PMIC 0x%02x: voltages not set\n", dimms[i].pmic);
			return false;
		}
	return true;
}

void mainboard_set_ddr5_profile(FSPM_UPD *memupd, unsigned int *memctrl_mv)
{
	FSP_M_CONFIG *cfg = &memupd->FspmConfig;
	struct dimm dimms[MAX_DIMMS];
	const size_t count = find_dimms(cfg, dimms);

	if (cfg->SpdProfileSelected == SPD_PROFILE_XMP1 ||
	    cfg->SpdProfileSelected == SPD_PROFILE_XMP2) {
		if (set_xmp(cfg, dimms, count, *memctrl_mv)) {
			printk(BIOS_INFO, "XMP: using profile %u\n",
			       cfg->SpdProfileSelected - SPD_PROFILE_XMP1 + 1);
			return;
		}
		/*
		 * The memory holds data and was trained with the profile. Lose the session
		 * rather than go on with memory that may return wrong data.
		 */
		if (memupd->FspmArchUpd.BootMode == FSP_BOOT_ON_S3_RESUME) {
			printk(BIOS_ERR, "XMP: voltages unknown on S3 resume, resetting\n");
			full_reset();
		}
		printk(BIOS_ERR, "XMP: not used, JEDEC timings instead\n");
	}

	/*
	 * JEDEC timings. The voltages stay raised over a warm reset, so put them back. A
	 * PMIC that takes no new voltages can't have been changed.
	 */
	cfg->SpdProfileSelected = SPD_PROFILE_JEDEC;
	for (size_t i = 0; i < count; i++) {
		const int mode = smbus_read_byte(dimms[i].pmic, PMIC_MODE);

		if (mode >= 0 && !(mode & PMIC_PROGRAMMABLE))
			continue;
		if (mode < 0 ||
		    !set_dimm_voltages(&dimms[i], DIMM_MV_DEFAULT, DIMM_MV_DEFAULT))
			printk(BIOS_ERR, "PMIC 0x%02x: cannot restore the default voltages\n",
			       dimms[i].pmic);
	}
	if (*memctrl_mv && !set_smbus_rail(&memctrl_rail, *memctrl_mv)) {
		/* As above: the memory was trained with this voltage */
		if (memupd->FspmArchUpd.BootMode == FSP_BOOT_ON_S3_RESUME) {
			printk(BIOS_ERR, "Memory controller voltage unknown on S3 resume, resetting\n");
			full_reset();
		}
		*memctrl_mv = 0;
	}
	if (!*memctrl_mv)
		set_smbus_rail(&memctrl_rail, memctrl_rail.def);
}

/*
 * Clock cycles for a time in ps, rounded as JEDEC does for DDR5: the clock in whole ps,
 * the time 0.3 % shorter, then up.
 */
static unsigned int cycles(unsigned int ps, unsigned int mts)
{
	return (ps * 997 / (2000000 / mts) + 1000) / 1000;
}

static unsigned int profile_u16(const uint8_t *profile, unsigned int offset)
{
	return profile[offset] | profile[offset + 1] << 8;
}

/* Transfer rate of a clock in ps. The SPD cuts off the fraction: 303 ps is 6600 MT/s. */
static unsigned int mts_from_tck(unsigned int tck)
{
	return tck ? DIV_ROUND_CLOSEST(2000000 / tck, 100) * 100 : 0;
}

void use_exact_xmp_timings(FSPM_UPD *memupd)
{
	FSP_M_CONFIG *cfg = &memupd->FspmConfig;
	struct dimm dimms[MAX_DIMMS];
	const size_t count = find_dimms(cfg, dimms);
	const unsigned int index = cfg->SpdProfileSelected - SPD_PROFILE_XMP1;
	unsigned int taa = 0, trcdrp = 0, tras = 0, mts = UINT_MAX, jedec_mts = UINT_MAX;
	unsigned int vdd = 0, vddq = 0, tcl;
	uint64_t cas = ~0ULL;

	if (cfg->SpdProfileSelected != SPD_PROFILE_XMP1 &&
	    cfg->SpdProfileSelected != SPD_PROFILE_XMP2)
		return;

	/* The slowest DIMM decides. mainboard_set_ddr5_profile() has checked the profiles. */
	for (size_t i = 0; i < count; i++) {
		const uint8_t *p = &dimms[i].spd[XMP_PROFILE1 + index * XMP_BLOCK_SIZE];
		uint64_t dimm_cas = 0;

		for (size_t j = 0; j < 5; j++)
			dimm_cas |= (uint64_t)p[XMP_CAS + j] << (8 * j);
		cas &= dimm_cas;
		taa = MAX(taa, profile_u16(p, XMP_TAA));
		trcdrp = MAX(trcdrp, MAX(profile_u16(p, XMP_TRCD), profile_u16(p, XMP_TRP)));
		tras = MAX(tras, profile_u16(p, XMP_TRAS));
		mts = MIN(mts, mts_from_tck(profile_u16(p, XMP_TCK)));
		jedec_mts = MIN(jedec_mts, mts_from_tck(profile_u16(dimms[i].spd, SPD_TCK_MIN)));
		vdd = MAX(vdd, xmp_mv(p[XMP_VDD]));
		vddq = MAX(vddq, xmp_mv(p[XMP_VDDQ]));
	}
	if (cfg->DdrFreqLimit)
		mts = MIN(mts, cfg->DdrFreqLimit);

	/* The custom profile gets its speed from the JEDEC part of the SPD */
	if (!count || !mts || mts > jedec_mts) {
		printk(BIOS_WARNING, "XMP: exact timings only up to %u MT/s, using FSP's\n",
		       count ? jedec_mts : 0);
		return;
	}

	for (tcl = cycles(taa, mts); tcl <= CAS_MAX; tcl++)
		if (tcl >= CAS_MIN && !(tcl & 1) && (cas & (1ULL << ((tcl - CAS_MIN) / 2))))
			break;
	if (!taa || !trcdrp || !tras || tcl > CAS_MAX) {
		printk(BIOS_WARNING, "XMP: no exact timings in the profile, using FSP's\n");
		return;
	}

	/* The timings are only right up to this speed */
	if (mts < jedec_mts)
		cfg->DdrFreqLimit = mts;
	cfg->SpdProfileSelected = SPD_PROFILE_CUSTOM;
	cfg->tCL = tcl;
	cfg->tCWL = tcl - 2;	/* Fixed for DDR5 */
	cfg->tRCDtRP = cycles(trcdrp, mts);
	cfg->tRAS = cycles(tras, mts);
	cfg->NModeSupport = 2;	/* FSP's choice for XMP at these speeds */
	cfg->VddVoltage = vdd;
	cfg->VddqVoltage = vddq;
	printk(BIOS_INFO, "XMP: exact timings at %u MT/s: %u-%u-%u-%u\n", mts, cfg->tCL,
	       cfg->tRCDtRP, cfg->tRCDtRP, cfg->tRAS);
}

/* SPDX-License-Identifier: GPL-2.0-only */

#include <arch/io.h>
#include <cbmem.h>
#include <commonlib/bsd/ipchksum.h>
#include <console/console.h>
#include <intelblocks/pmclib.h>
#include <pc80/mc146818rtc.h>
#include <soc/iomap.h>
#include <soc/pm.h>
#include <types.h>

#include "memory_settings.h"

/*
 * Record of the last memory init in four CMOS bytes that nothing else uses (coreboot
 * keeps "ramtop" in 0x64-0x71), and a 16-bit checksum of it in two more, low byte first.
 * If the checksum is wrong, as in a CMOS of all 0x00 or 0xff, the record counts as empty.
 * Bits 27:0 are the memory settings, bits 31:28 the state:
 *
 * USED: memory init has finished with these settings.
 * TRY: memory init has started with these settings and not finished, with the number of
 *      tries. Not used for the default settings, as there is nothing to go back to.
 * FAILED: memory init did not finish with these settings, the defaults are used instead.
 */
#define CMOS_RECORD		0x60
#define CMOS_CHECKSUM		0x72
#define STATE(record)		((record) >> 28)
#define RECORD(state, settings)	((uint32_t)(state) << 28 | (settings))
#define STATE_USED		0x1
#define STATE_TRY(n)		(0x8 + (n))
#define MAX_TRIES		5
#define STATE_FAILED		0xf

/* Set when the board was turned on with the power button, or off by holding it */
#define POWER_BUTTON_STS	(PWRBTN_STS | PRBTNOR_STS)

static uint32_t read_cmos(unsigned int addr, unsigned int size)
{
	uint32_t value = 0;

	for (unsigned int i = 0; i < size; i++)
		value |= (uint32_t)cmos_read(addr + i) << (8 * i);
	return value;
}

static void write_cmos(unsigned int addr, unsigned int size, uint32_t value)
{
	for (unsigned int i = 0; i < size; i++) {
		const uint8_t byte = value >> (8 * i);

		if (cmos_read(addr + i) != byte)
			cmos_write(byte, addr + i);
	}
}

/* 0 if there is no valid record */
static uint32_t read_record(void)
{
	const uint32_t record = read_cmos(CMOS_RECORD, sizeof(record));

	if (read_cmos(CMOS_CHECKSUM, sizeof(uint16_t)) != ipchksum(&record, sizeof(record))) {
		printk(BIOS_NOTICE, "Memory settings: no valid record in CMOS\n");
		return 0;
	}
	return record;
}

static void write_record(uint32_t record)
{
	write_cmos(CMOS_RECORD, sizeof(record), record);
	write_cmos(CMOS_CHECKSUM, sizeof(uint16_t), ipchksum(&record, sizeof(record)));
}

static unsigned int tries(uint32_t record)
{
	const unsigned int state = STATE(record);

	return (state >= STATE_TRY(1) && state <= STATE_TRY(MAX_TRIES)) ?
	       state - STATE_TRY(0) : 0;
}

/*
 * FSP may ask for a reset during a training that goes well, so an unfinished one is not
 * a failure yet. A hang only ends when the board is turned off. If the power button was
 * used since, the settings have failed. After other resets, such as with the reset
 * button, give up after a few tries.
 */
static bool try_failed(uint32_t record)
{
	const struct chipset_power_state *ps = pmc_get_power_state();

	return tries(record) >= MAX_TRIES ||
	       (tries(record) && ps && (ps->pm1_sts & POWER_BUTTON_STS));
}

static uint32_t current_settings;
/* Memory init has started, and with the defaults because other settings failed */
static bool started, fallback;

uint32_t select_memory_settings(bool s3_resume, bool cmos_cleared)
{
	const uint32_t chosen = memory_settings();
	const uint32_t record = read_record();
	uint32_t marker;

	printk(BIOS_DEBUG, "Memory settings: chosen 0x%07x, record 0x%08x\n", chosen, record);

	/* The stored options are still the old ones, see mainboard_memory_init_params() */
	if (cmos_cleared)
		return DEFAULT_MEMORY_SETTINGS;

	/* The OS can change the options, but the memory was trained without the change */
	if (s3_resume) {
		if (STATE(record) == STATE_USED)
			return record & MEMORY_SETTINGS_MASK;
		if (STATE(record) == STATE_FAILED)
			return DEFAULT_MEMORY_SETTINGS;
		marker = get_uint_option(TRAINED_MEMORY_MARKER, chosen);
		return marker == UNKNOWN_MEMORY_SETTINGS ? chosen : marker & MEMORY_SETTINGS_MASK;
	}

	/* Changed options get their own try */
	if (chosen == DEFAULT_MEMORY_SETTINGS || (record & MEMORY_SETTINGS_MASK) != chosen)
		return chosen;

	if (try_failed(record))
		write_record(RECORD(STATE_FAILED, chosen));
	else if (STATE(record) != STATE_FAILED)
		return chosen;

	printk(BIOS_WARNING, "Memory init did not finish with the chosen memory options, using"
	       " the defaults. To try again, change an option or start once with the defaults.\n");
	fallback = true;
	return DEFAULT_MEMORY_SETTINGS;
}

void start_memory_init(uint32_t settings)
{
	const uint32_t record = read_record();

	current_settings = settings;
	started = true;

	if (settings == DEFAULT_MEMORY_SETTINGS)
		return;

	write_record(RECORD(STATE_TRY((record & MEMORY_SETTINGS_MASK) == settings ?
				      tries(record) + 1 : 1), settings));
	/*
	 * After a loss of mains power these are only cleared in ramstage. They must not be
	 * there anymore if FSP resets the board. The saved power state keeps them.
	 */
	outw(POWER_BUTTON_STS, ACPI_BASE_ADDRESS + PM1_STS);
}

/* Runs right after memory init has succeeded */
static void memory_init_done(int is_recovery)
{
	if (!started)
		return;
	/* Keep the record of a failure as long as the settings that failed are chosen */
	write_record(fallback ? RECORD(STATE_FAILED, memory_settings()) :
				RECORD(STATE_USED, current_settings));
}

CBMEM_CREATION_HOOK(memory_init_done);

uint32_t used_memory_settings(void)
{
	const uint32_t record = read_record();

	if (STATE(record) == STATE_USED)
		return record & MEMORY_SETTINGS_MASK;
	return STATE(record) == STATE_FAILED ? DEFAULT_MEMORY_SETTINGS : UNKNOWN_MEMORY_SETTINGS;
}

/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_SA_VOLTAGE_H
#define BASEBOARD_SA_VOLTAGE_H

#include <fsp/api.h>

/*
 * Setup option "sa_voltage", the system agent (memory controller) voltage in mV. The limits are
 * the board code's own: Intel allows up to 1500. 0, or a value out of range, is the CPU's default.
 */
#define SA_MV_MIN	900
#define SA_MV_MAX	1350
#define SA_MV_STEP	10

/*
 * Set the system agent voltage from SaVoltageMode and SaVoltageOverride, or put the default back.
 * Call it on every boot right before FSP-M, S3 resume included. If the CPU refuses, FSP-M gets
 * the default as well.
 */
void mainboard_set_sa_voltage(FSPM_UPD *memupd);

#endif /* BASEBOARD_SA_VOLTAGE_H */

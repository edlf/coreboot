/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_SA_VOLTAGE_H
#define BASEBOARD_SA_VOLTAGE_H

#include <fsp/api.h>

/*
 * Raise the system agent voltage (memory controller) for an XMP profile, or put it back to the
 * default of the CPU without one. Call it on every boot before FSP-M, S3 resume included, once
 * SpdProfileSelected is final.
 */
void mainboard_set_sa_voltage(FSPM_UPD *memupd);

#endif /* BASEBOARD_SA_VOLTAGE_H */

/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef MAINBOARD_ERP_OPTIONS_H
#define MAINBOARD_ERP_OPTIONS_H

/* Values of the setup option "erp_ready", the same as in the vendor firmware */
enum erp_ready {
	ERP_DISABLED	= 0,
	ERP_S4_S5	= 1,
	ERP_S5		= 2,
};

#endif /* MAINBOARD_ERP_OPTIONS_H */

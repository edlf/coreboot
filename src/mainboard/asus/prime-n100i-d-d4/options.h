/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef MAINBOARD_OPTIONS_H
#define MAINBOARD_OPTIONS_H

/* "fan_profile" setup option */
enum fan_profile {
	FAN_PROFILE_NORMAL	= 0,
	FAN_PROFILE_QUIET	= 1,
	FAN_PROFILE_FULL	= 2,
};

/* Values of the fan type setup options, the same as in the vendor firmware */
enum fan_type {
	FAN_TYPE_AUTO	= 0,
	FAN_TYPE_DC	= 1,
	FAN_TYPE_PWM	= 2,
};

/* "erp_ready" setup option, the same values as in the vendor firmware */
enum erp_ready {
	ERP_DISABLED	= 0,
	ERP_S4_S5	= 1,
	ERP_S5		= 2,
};

/* MSR 0x1a2 of the N100, in degrees Celsius */
#define CPU_TJMAX		105

#endif

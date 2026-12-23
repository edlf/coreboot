/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef MAINBOARD_FAN_OPTIONS_H
#define MAINBOARD_FAN_OPTIONS_H

/* Values of the "cpu_fan_profile" and "chassis_fan<n>_profile" setup options */
enum fan_profile {
	FAN_PROFILE_NORMAL	= 0,
	FAN_PROFILE_QUIET	= 1,
	FAN_PROFILE_FULL	= 2,
	FAN_PROFILE_MANUAL	= 3,
};

/*
 * Values of the "cpu_fan_type", "chassis_fan<n>_type" and "pump_fan_type" setup
 * options, the same as in the vendor firmware
 */
enum fan_type {
	FAN_TYPE_AUTO	= 0,
	FAN_TYPE_DC	= 1,
	FAN_TYPE_PWM	= 2,
};

/*
 * Points of the manual profiles: X(point, default temperature in degrees Celsius,
 * default speed in percent, ...), followed by the extra arguments. The defaults are
 * those of the Normal profile. The setup options are named <fan>_temp<point> and
 * <fan>_duty<point>, where <fan> is cpu_fan or a name from CHASSIS_FANS (board.h).
 */
#define FAN_MANUAL_POINTS	4
#define CPU_FAN_POINTS(X, ...)						\
	X(1, 45, 25, __VA_ARGS__) X(2, 60, 40, __VA_ARGS__)		\
	X(3, 72, 65, __VA_ARGS__) X(4, 85, 100, __VA_ARGS__)
#define CHASSIS_FAN_POINTS(X, ...)					\
	X(1, 45, 30, __VA_ARGS__) X(2, 60, 40, __VA_ARGS__)		\
	X(3, 75, 60, __VA_ARGS__) X(4, 90, 100, __VA_ARGS__)

/* "pump_speed" setup option: fixed speed in percent, or the CPU fan profile */
#define PUMP_SPEED_LIKE_CPU_FAN	0
#define PUMP_SPEED_DEFAULT	100
#define PUMP_SPEED_MIN		60

#endif

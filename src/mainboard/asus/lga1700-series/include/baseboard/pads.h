/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef BASEBOARD_PADS_H
#define BASEBOARD_PADS_H

#include <gpio.h>

/*
 * Native function with the trigger off and buffers disabled, as the vendor firmware sets
 * most native pads. PAD_CFG_NF() would clear these fields.
 */
#define PAD_CFG_NF_BUF(pad, pull, rst, func, buf)				\
	_PAD_CFG_STRUCT(pad,							\
		PAD_FUNC(func) | PAD_RESET(rst) | PAD_TRIG(OFF) | PAD_BUF(buf),	\
		PAD_PULL(pull))

/*
 * Input that would drive high if its output were turned on, as read under the vendor
 * firmware. The value has no effect on the pad while the output is off.
 */
#define PAD_CFG_GPI_TX_HIGH(pad, rst)						\
	_PAD_CFG_STRUCT(pad,							\
		PAD_FUNC(GPIO) | PAD_RESET(rst) | PAD_TRIG(OFF) |		\
		PAD_BUF(TX_DISABLE) | PAD_CFG0_TX_STATE,			\
		PAD_PULL(NONE))

#endif /* BASEBOARD_PADS_H */

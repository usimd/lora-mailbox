// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

/* Frame from the sensor strip (PIC12LF1552) to the main board (PIC16F18854).
 * Layout: see firmware/sensor-strip/main.c. */

#ifndef STRIP_FRAME_H
#define STRIP_FRAME_H

#include <stdint.h>

#define STRIP_PAIRS      3
#define STRIP_SAMPLES    8      /* conversions summed per reading */
#define STRIP_BAUD       9600
#define STRIP_SYNC0      0xA5
#define STRIP_SYNC1      0x5A
#define STRIP_PROTOCOL   1
#define STRIP_FRAME_LEN  (4 + 4 * STRIP_PAIRS + 1)

#define STRIP_FLAG_CLIPPED 0x01

/* CRC-8, polynomial 0x07, init 0x00 */
uint8_t strip_crc8(const uint8_t *p, uint8_t len);

#endif

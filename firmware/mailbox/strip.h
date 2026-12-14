// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

#ifndef STRIP_H
#define STRIP_H

#include <stdint.h>

#include "strip_frame.h"

/* The strip needs ~30 ms from power-up to the end of its frame. */
#define STRIP_TIMEOUT_MS 80   /* strip needs ~45 ms: 10 ms settle, ~11 ms measuring, 19 bytes at 9600 8N2 */

struct strip_reading {
    uint16_t off[STRIP_PAIRS];
    uint16_t on[STRIP_PAIRS];
    uint8_t flags;
};

/* Powers the strip, waits for one frame and powers it down again.
 * Returns 1 if a valid frame arrived. */
uint8_t strip_read(struct strip_reading *r);

#endif

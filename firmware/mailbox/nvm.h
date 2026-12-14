// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

/* Data EEPROM (256 bytes). Layout, written by tools/provision.py at 0x00..0x14:
 *   0x00       NVM_MAGIC, device is provisioned
 *   0x01..0x04 device ID
 *   0x05..0x14 XTEA key
 *   0x20..0x24 counter limit (u32 BE) + check byte; the firmware reserves
 *              counters in blocks so it writes here only every NVM_CTR_BLOCK packets
 *   0x30..0x36 empty baselines of pair 1..3 (u16 BE) + check byte */

#ifndef NVM_H
#define NVM_H

#include <stdint.h>

#define NVM_MAGIC     0x4D
#define NVM_ID        0x01
#define NVM_KEY       0x05
#define NVM_CTR       0x20
#define NVM_BASELINE  0x30
#define NVM_CTR_BLOCK 16

uint8_t nvm_read(uint8_t addr);
void nvm_write(uint8_t addr, uint8_t value);
uint8_t nvm_check(const uint8_t *p, uint8_t len);

#endif

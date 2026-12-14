// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

#ifndef RADIO_H
#define RADIO_H

#include <stdint.h>

/* +14 dBm conducted: the 868.0-868.6 MHz sub-band allows 25 mW ERP at 1 % duty cycle. */
#define RADIO_DBM      14
/* Covers the doorbell's RX duty cycle (37 ms RX + 480 ms sleep) at SF9 (4.1 ms/symbol). */
#define RADIO_PREAMBLE 136

uint8_t radio_init(void);
void radio_load(const uint8_t *buf, uint8_t len);
void radio_tx(void);
void radio_sleep(void);

#endif

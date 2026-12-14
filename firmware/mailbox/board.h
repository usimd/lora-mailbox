// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

/* Pin map of the main board (schematic U1, PIC16F18854-I/SO). */

#ifndef BOARD_H
#define BOARD_H

#include <xc.h>

#define _XTAL_FREQ 16000000UL

/* Port A */
#define MASK_STRIP_EN   0x01 /* RA0: gate of Q2 (P-FET), low = strip powered, R7 pulls up */
#define MASK_VBAT       0x04 /* RA2: VBAT_SENSE, 10M/10M divider + 100 nF (ANA2) */
#define MASK_RF_RST     0x40 /* RA6: RFM95 RESET, open drain (input + pull-up when idle) */

/* Port B */
#define MASK_DIO0       0x01 /* RB0: RFM95 DIO0 (TxDone) */
#define MASK_DIO1       0x02 /* RB1: RFM95 DIO1 (unused) */
#define MASK_STRIP_DATA 0x20 /* RB5: STRIP_DATA, EUSART RX via PPS, 100k pull-down R8 */

/* Port C */
#define MASK_NSS        0x01 /* RC0: RFM95 NSS, 100k pull-up R5 */
#define MASK_SCK        0x02 /* RC1: SCK1 */
#define MASK_MOSI       0x04 /* RC2: SDO1 */
#define MASK_MISO       0x08 /* RC3: SDI1 */
#define MASK_DOOR       0x10 /* RC4: door reed (NC, magnet holds it open while the door is closed) */
#define MASK_FLAP       0x20 /* RC5: flap reed (NO, closes while the flap is pushed in) */

/* Both reeds pull their input low (1M pull-up, 1k + 10 nF filter) when active. */
#define DOOR_OPEN()     (!(PORTC & MASK_DOOR))
#define FLAP_OPEN()     (!(PORTC & MASK_FLAP))

#define NSS_LOW()       (LATC &= (uint8_t)~MASK_NSS)
#define NSS_HIGH()      (LATC |= MASK_NSS)
#define DIO0_HIGH()     (PORTB & MASK_DIO0)

#endif

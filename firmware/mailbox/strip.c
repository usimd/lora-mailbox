// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

#include <stdint.h>

#include "board.h"
#include "strip.h"

/* EUSART1 RX on RB5, BRG16 = BRGH = 1: SPBRG = FOSC / (4 * baud) - 1 */
#define STRIP_BRG ((uint16_t)(_XTAL_FREQ / (4UL * STRIP_BAUD) - 1))

static void power_on(void)
{
    LATA &= (uint8_t)~MASK_STRIP_EN;
}

static void power_off(void)
{
    LATA |= MASK_STRIP_EN;
}

uint8_t strip_read(struct strip_reading *r)
{
    uint8_t buf[STRIP_FRAME_LEN];
    uint8_t n = 0;
    uint16_t us100 = 0;
    uint8_t ok = 0;

    SP1BRGH = (uint8_t)(STRIP_BRG >> 8);
    SP1BRGL = (uint8_t)STRIP_BRG;
    BAUD1CON = 0x08;               /* BRG16 */
    TX1STA = 0x04;                 /* BRGH, transmitter off */

    power_on();
    __delay_us(200);               /* line settles at idle high */
    RC1STA = 0x90;                 /* SPEN, CREN */
    while (PIR3bits.RCIF)
        (void)RC1REG;

    while (us100 < STRIP_TIMEOUT_MS * 10) {
        if (RC1STAbits.OERR) {
            RC1STAbits.CREN = 0;
            RC1STAbits.CREN = 1;
        }
        if (!PIR3bits.RCIF) {
            __delay_us(100);
            us100++;
            continue;
        }
        uint8_t ferr = RC1STAbits.FERR;
        uint8_t b = RC1REG;
        if (ferr) {
            n = 0;
            continue;
        }
        /* Hunt for the sync bytes, then collect the rest of the frame. */
        if ((n == 0 && b != STRIP_SYNC0) || (n == 1 && b != STRIP_SYNC1)) {
            n = (b == STRIP_SYNC0) ? 1 : 0;
            continue;
        }
        buf[n++] = b;
        if (n == STRIP_FRAME_LEN) {
            ok = buf[2] == STRIP_PROTOCOL &&
                 strip_crc8(buf + 2, STRIP_FRAME_LEN - 3) == buf[STRIP_FRAME_LEN - 1];
            break;
        }
    }

    RC1STA = 0;
    power_off();

    if (!ok)
        return 0;
    r->flags = buf[3];
    for (uint8_t i = 0; i < STRIP_PAIRS; i++) {
        const uint8_t *p = buf + 4 + 4 * i;
        r->off[i] = ((uint16_t)p[0] << 8) | p[1];
        r->on[i] = ((uint16_t)p[2] << 8) | p[3];
    }
    return 1;
}

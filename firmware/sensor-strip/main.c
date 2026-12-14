// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

/**
 * Sensor strip firmware (PIC12LF1552, DIP-8).
 *
 * The main board switches V_STRIP on, the strip measures its three IR
 * reflective pairs once, sends one frame on STRIP_TX and sleeps until the
 * main board cuts the supply again. There is no other state.
 *
 * Pins (schematic U4):
 *   RA5 (2)  LED1 via 100R      RA1 (6)  PT_OUT, all three SFH 309 emitters,
 *   RA4 (3)  LED3 via 100R               47k to GND (AN1, also ICSPCLK)
 *   RA2 (5)  LED2 via 100R      RA0 (7)  STRIP_TX via 330R (also ICSPDAT)
 *   RA3 (4)  MCLR, 10k pull-up
 *
 * Each pair is read twice: with its LED off and with it on. The main board
 * uses on - off, which cancels ambient light and the phototransistor dark
 * current. Since all three phototransistors share one load resistor, the
 * off reading also contains the other two pairs' ambient light; that cancels
 * as well.
 *
 * Frame, 9600 baud software UART on RA0 (the PIC12LF1552 has no EUSART), sent
 * with two stop bits (8N1 receivers accept it) after two 0xFF preamble bytes;
 * multi-byte values big-endian. While a PICkit is attached to J9 its PGC/PGD
 * pull-downs load PT_OUT and STRIP_TX, so readings are only valid without it.
 *   0     0xA5  sync
 *   1     0x5A  sync
 *   2     STRIP_PROTOCOL
 *   3     flags, bit 0: an on reading clipped at full scale
 *   4..15 per pair 1..3: off (u16), on (u16); each the sum of
 *         STRIP_SAMPLES 10-bit conversions
 *   16    CRC-8 (polynomial 0x07, init 0x00) over bytes 2..15
 */

#pragma config FOSC = INTOSC, WDTE = OFF, PWRTE = OFF, MCLRE = ON, CP = OFF, BOREN = OFF, CLKOUTEN = OFF
#pragma config WRT = OFF, STVREN = ON, BORV = LO, LPBOR = OFF, LVP = ON

#include <xc.h>
#include <stdint.h>

#include "strip_frame.h"

#define _XTAL_FREQ 16000000UL

/* LED on/off settle time. The SFH 309 FA is specified at 10 us rise time
 * with 1 kOhm; with the 47 kOhm load it is tens of times slower. */
#define SETTLE_US 1500
/* Acquisition time after switching the channel; the source is 47 kOhm. */
#define ACQ_US    20
/* After power-up the shared phototransistor node (47 kOhm) and the PT junctions
 * need time to settle; the bench test showed the first readings drifting. */
#define STARTUP_MS 10
/* Idle-high bytes before the sync so that a receiver that just saw the line
 * low (strip unpowered) re-synchronises on a clean start bit. */
#define PREAMBLE_BYTES 2

/* Timer0 runs at FOSC/4 / 2 = 2 MHz; 9600 baud = 208.3 ticks per bit,
 * done as two half bits of 104 ticks (8-bit compare stays below 128). */
#define HALF_BIT_TICKS 104

#define TX_MASK   0x01 /* RA0 */
#define PT_MASK   0x02 /* RA1 */
#define LED1_MASK 0x20 /* RA5 */
#define LED2_MASK 0x04 /* RA2 */
#define LED3_MASK 0x10 /* RA4 */

static const uint8_t led_mask[STRIP_PAIRS] = {LED1_MASK, LED2_MASK, LED3_MASK};

static uint8_t frame[STRIP_FRAME_LEN];
static uint8_t tick;

static void io_init(void)
{
    OSCCON = 0b01111000;           /* HFINTOSC 16 MHz, clock from FOSC config */
    LATA = TX_MASK;                /* UART idle high, LEDs off */
    ANSELA = PT_MASK;              /* AN1 analog, everything else digital */
    TRISA = PT_MASK | 0x08;        /* RA1 and RA3 (input-only) are inputs */
    OPTION_REG = 0b10000000;       /* no weak pull-ups, Timer0 FOSC/4, prescaler 1:2 */
    ADCON1 = 0b11010000;           /* right-justified, FOSC/16 = 1 us TAD, VREF+ = VDD */
    ADCON0 = (1 << 2) | 1;         /* AN1, ADC on */
    while (!OSCSTATbits.HFIOFS)
        ;
}

static uint16_t adc_sum(void)
{
    uint16_t sum = 0;
    for (uint8_t i = 0; i < STRIP_SAMPLES; i++) {
        __delay_us(ACQ_US);
        ADCON0bits.GO = 1;
        while (ADCON0bits.GO)
            ;
        sum += ((uint16_t)ADRESH << 8) | ADRESL;
    }
    return sum;
}

static void wait_half_bits(uint8_t n)
{
    while (n--) {
        while ((uint8_t)(TMR0 - tick) < HALF_BIT_TICKS)
            ;
        tick += HALF_BIT_TICKS;
    }
}

static void tx_byte(uint8_t b)
{
    LATA &= (uint8_t)~TX_MASK;     /* start bit */
    wait_half_bits(2);
    for (uint8_t i = 0; i < 8; i++) {
        if (b & 1)
            LATA |= TX_MASK;
        else
            LATA &= (uint8_t)~TX_MASK;
        b >>= 1;
        wait_half_bits(2);
    }
    LATA |= TX_MASK;               /* two stop bits: lets a misaligned receiver resync */
    wait_half_bits(4);
}

void main(void)
{
    uint8_t flags = 0;
    uint8_t *p = frame + 4;

    io_init();
    __delay_ms(STARTUP_MS);        /* TX idles high meanwhile, PT node settles */
    (void)adc_sum();               /* dummy readings: charge the sample cap */

    for (uint8_t i = 0; i < STRIP_PAIRS; i++) {
        uint16_t off, on;

        __delay_us(SETTLE_US);     /* previous LED fully off */
        off = adc_sum();
        LATA |= led_mask[i];
        __delay_us(SETTLE_US);
        on = adc_sum();
        LATA &= (uint8_t)~led_mask[i];
        if (on >= STRIP_SAMPLES * 1020u)
            flags |= STRIP_FLAG_CLIPPED;
        *p++ = (uint8_t)(off >> 8);
        *p++ = (uint8_t)off;
        *p++ = (uint8_t)(on >> 8);
        *p++ = (uint8_t)on;
    }
    ADCON0 = 0;

    frame[0] = STRIP_SYNC0;
    frame[1] = STRIP_SYNC1;
    frame[2] = STRIP_PROTOCOL;
    frame[3] = flags;
    frame[STRIP_FRAME_LEN - 1] = strip_crc8(frame + 2, STRIP_FRAME_LEN - 3);

    tick = TMR0;
    wait_half_bits(4);             /* idle line before the first start bit */
    for (uint8_t i = 0; i < PREAMBLE_BYTES; i++)
        tx_byte(0xFF);
    for (uint8_t i = 0; i < STRIP_FRAME_LEN; i++)
        tx_byte(frame[i]);

    /* Done until the main board cycles V_STRIP. Keep TX high (idle). */
    for (;;)
        SLEEP();
}

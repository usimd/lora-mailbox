// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

/**
 * Mailbox sensor firmware (PIC16F18854 + RFM95W).
 *
 * Sleeps until a reed switch changes or the 17 s RTC tick, then:
 *   - flap opened:   wait until the flap is closed again and the mail has
 *                    settled, measure the fill state, send EVT_MAIL
 *   - door opened:   send EVT_DOOR_OPEN right away
 *   - door closed:   wait, measure, send EVT_DOOR_CLOSED, re-learn the
 *                    empty baselines of the pairs that read empty
 *   - every 6 h:     measure and send EVT_HEARTBEAT
 * Packets: packet.h. Transmissions are held back while the 1 % duty-cycle
 * budget of the 868.0-868.6 MHz sub-band is used up.
 *
 * Fill state: each IR pair's signal is on - off of the strip's reading. A
 * pair reads "mail" when its signal is above MAIL_FACTOR times its empty
 * baseline and at least MAIL_MIN_DIFF above it.
 */

#pragma config FEXTOSC = OFF, RSTOSC = HFINT1, CLKOUTEN = OFF, CSWEN = ON, FCMEN = OFF
#pragma config MCLRE = ON, PWRTE = ON, LPBOREN = ON, BOREN = OFF, BORV = LO, ZCD = OFF
#pragma config PPS1WAY = OFF, STVREN = ON, DEBUG = OFF
#pragma config WDTCPS = WDTCPS_31, WDTE = SWDTEN, WDTCWS = WDTCWS_7, WDTCCS = SC
#pragma config WRT = OFF, SCANE = not_available, LVP = ON
#pragma config CP = OFF, CPD = OFF

#include <stdint.h>

#include "board.h"
#include "nvm.h"
#include "packet.h"
#include "radio.h"
#include "strip.h"

/* Timer1 on LFINTOSC (31 kHz) / 8: ticks per second, overflow every ~17 s */
#define TICKS_PER_S     3875UL
#define S(x)            ((uint32_t)(x) * TICKS_PER_S)

#define SETTLE_S        3       /* after the flap closed or the door was shut */
#define FLAP_STUCK_S    60      /* measure anyway if a parcel keeps the flap open */
#define HEARTBEAT_S     (6UL * 3600)

#define MAIL_FACTOR     4
#define MAIL_MIN_DIFF   80      /* in the strip's unit (8 x 10 bit, 0..8184) */

/* Airtime of one packet: SF9/BW125, 136 + 4.25 preamble and 48 payload symbols of 4.096 ms */
#define AIRTIME_MS      775
#define CREDIT_MAX      S(36)   /* 1 % of an hour */
#define AIRTIME_TICKS   ((uint32_t)AIRTIME_MS * TICKS_PER_S / 1000)

/* WDTCON0 period (LFINTOSC, 1:32 << n) */
#define WDT_1S          (10 << 1)
#define WDT_2S          (11 << 1)

#define PEND_MAIL       0x01
#define PEND_DOOR_OPEN  0x02
#define PEND_DOOR_CLOSE 0x04
#define PEND_HEARTBEAT  0x08
#define PEND_BOOT       0x10

static uint8_t id[4];
static uint8_t key[16];
static uint32_t ctr, ctr_limit;

static uint32_t rtc_hi;                 /* ticks of all Timer1 overflows */
static uint32_t credit, credit_at;      /* duty-cycle budget in ticks of airtime */

static uint16_t signal[STRIP_PAIRS];
static uint16_t baseline[STRIP_PAIRS];
static uint8_t baseline_valid;
static uint8_t state;                   /* STATE_* bits of the packet */
static uint8_t flaps;

/* ---- hardware setup ---- */

static void io_init(void)
{
    OSCCON1 = 0x60;                     /* HFINTOSC, 1:1 */
    OSCFRQ = 0x05;                      /* 16 MHz */
    while (!OSCCON3bits.ORDY)
        ;

    LATA = MASK_STRIP_EN;               /* strip off */
    TRISA = MASK_VBAT | MASK_RF_RST;
    ANSELA = MASK_VBAT;
    WPUA = MASK_RF_RST;

    LATB = 0;
    TRISB = MASK_DIO0 | MASK_DIO1 | MASK_STRIP_DATA;
    ANSELB = 0;

    LATC = MASK_NSS;
    TRISC = MASK_MISO | MASK_DOOR | MASK_FLAP;
    ANSELC = 0;
    WPUC = MASK_MISO;                   /* MISO floats while NSS is high */

    RXPPS = 0x0D;                       /* EUSART RX <- RB5 */
    SSP1CLKPPS = 0x11;                  /* SCK1 in <- RC1 (master mode needs both) */
    SSP1DATPPS = 0x13;                  /* SDI1 <- RC3 */
    RC1PPS = 0x14;                      /* SCK1 */
    RC2PPS = 0x15;                      /* SDO1 */

    SSP1STAT = 0x40;                    /* CKE: SPI mode 0 */
    SSP1CON1 = 0x20;                    /* SSPEN, master FOSC/4 = 4 MHz */

    T1CLK = 0x04;                       /* LFINTOSC */
    T1CON = 0x35;                       /* 1:8, not synchronised (runs in Sleep), on */

    WDTCON1 = 0x07;                     /* LFINTOSC, window always open */

    VREGCONbits.VREGPM = 1;             /* low-power regulator in Sleep */

    /* Wake sources. GIE stays 0: wake-ups continue after SLEEP, no ISR. */
    IOCCN = MASK_DOOR | MASK_FLAP;
    IOCCP = MASK_DOOR;
    IOCCF = 0;
    PIR4bits.TMR1IF = 0;
    PIE4bits.TMR1IE = 1;
    PIE0bits.IOCIE = 1;
    INTCONbits.PEIE = 1;
}

/* ---- time ---- */

static uint32_t now(void)
{
    uint8_t hi, lo;
    do {
        if (PIR4bits.TMR1IF) {
            PIR4bits.TMR1IF = 0;
            rtc_hi += 0x10000UL;
        }
        hi = TMR1H;
        lo = TMR1L;
    } while (hi != TMR1H || PIR4bits.TMR1IF);
    return rtc_hi | ((uint16_t)hi << 8) | lo;
}

static void sleep_short(void)
{
    WDTCON0 = WDT_1S | 1;
    CLRWDT();
    SLEEP();
    NOP();
    WDTCON0 = WDT_2S | 1;               /* watchdog while awake */
    CLRWDT();
}

static void sleep_long(void)
{
    WDTCON0 = 0;                        /* Timer1 overflow wakes us every ~17 s */
    SLEEP();
    NOP();
    WDTCON0 = WDT_2S | 1;
    CLRWDT();
}

/* ---- measurements ---- */

static uint16_t vbat_mv(void)
{
    FVRCON = 0x82;                      /* FVR on, ADC buffer 2.048 V */
    while (!FVRCONbits.FVRRDY)
        ;
    ADREF = 0x03;                       /* VREF+ = FVR, VREF- = VSS */
    ADCLK = 63;                         /* FOSC/128 = 8 us TAD (errata: >= 8 us with FVR) */
    ADPCH = 0x02;                       /* ANA2 */
    ADACQ = 10;
    ADCON0 = 0x84;                      /* on, right-justified, FOSC clock */
    ADCON0bits.ADGO = 1;
    while (ADCON0bits.ADGO)
        ;
    uint16_t raw = ((uint16_t)ADRESH << 8) | ADRESL;
    ADCON0 = 0;
    FVRCON = 0;
    /* 1:2 divider; the 10M/10M source leaks ~25 mV, see README */
    return (uint16_t)((uint32_t)raw * 4096UL / 1023UL);
}

static uint8_t is_mail(uint8_t i)
{
    return signal[i] >= baseline[i] + MAIL_MIN_DIFF &&
           (uint32_t)signal[i] > (uint32_t)baseline[i] * MAIL_FACTOR;
}

static void measure(void)
{
    struct strip_reading r;

    state &= (uint8_t)~(STATE_MAIL_MASK | STATE_STRIP_FAIL);
    if (!strip_read(&r)) {
        state |= STATE_STRIP_FAIL;
        for (uint8_t i = 0; i < STRIP_PAIRS; i++)
            signal[i] = 0;
        return;
    }
    for (uint8_t i = 0; i < STRIP_PAIRS; i++) {
        signal[i] = r.on[i] > r.off[i] ? r.on[i] - r.off[i] : 0;
        if (baseline_valid && is_mail(i))
            state |= (uint8_t)(1 << i);
    }
}

static void baseline_save(void)
{
    uint8_t b[2 * STRIP_PAIRS];
    for (uint8_t i = 0; i < STRIP_PAIRS; i++) {
        b[2 * i] = (uint8_t)(baseline[i] >> 8);
        b[2 * i + 1] = (uint8_t)baseline[i];
    }
    for (uint8_t i = 0; i < sizeof b; i++)
        nvm_write(NVM_BASELINE + i, b[i]);
    nvm_write(NVM_BASELINE + sizeof b, nvm_check(b, sizeof b));
}

static void baseline_load(void)
{
    uint8_t b[2 * STRIP_PAIRS];
    for (uint8_t i = 0; i < sizeof b; i++)
        b[i] = nvm_read(NVM_BASELINE + i);
    if (nvm_read(NVM_BASELINE + sizeof b) != nvm_check(b, sizeof b))
        return;
    for (uint8_t i = 0; i < STRIP_PAIRS; i++)
        baseline[i] = ((uint16_t)b[2 * i] << 8) | b[2 * i + 1];
    baseline_valid = 1;
}

/* After the door was shut, or at boot without a stored baseline: learn the
 * empty level of every pair that does not see mail. Falling values are taken
 * at once (cleaner flock, weaker LED), rising ones slowly. */
static void baseline_update(void)
{
    if (state & STATE_STRIP_FAIL)
        return;
    for (uint8_t i = 0; i < STRIP_PAIRS; i++) {
        if (!baseline_valid || signal[i] < baseline[i])
            baseline[i] = signal[i];
        else if (!is_mail(i))
            baseline[i] += (signal[i] - baseline[i] + 2) / 4;
    }
    baseline_valid = 1;
    baseline_save();
}

/* ---- identity, counter, radio ---- */

static uint8_t identity_load(void)
{
    if (nvm_read(0) != NVM_MAGIC)
        return 0;
    for (uint8_t i = 0; i < 4; i++)
        id[i] = nvm_read(NVM_ID + i);
    for (uint8_t i = 0; i < 16; i++)
        key[i] = nvm_read(NVM_KEY + i);

    uint8_t b[4];
    for (uint8_t i = 0; i < 4; i++)
        b[i] = nvm_read(NVM_CTR + i);
    if (nvm_read(NVM_CTR + 4) == nvm_check(b, 4))
        ctr_limit = ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint16_t)b[2] << 8) | b[3];
    /* Counters below the stored limit may have been used before a reset. */
    ctr = ctr_limit;
    return 1;
}

static void counter_reserve(void)
{
    uint8_t b[4];
    ctr_limit += NVM_CTR_BLOCK;
    b[0] = (uint8_t)(ctr_limit >> 24);
    b[1] = (uint8_t)(ctr_limit >> 16);
    b[2] = (uint8_t)(ctr_limit >> 8);
    b[3] = (uint8_t)ctr_limit;
    for (uint8_t i = 0; i < 4; i++)
        nvm_write(NVM_CTR + i, b[i]);
    nvm_write(NVM_CTR + 4, nvm_check(b, 4));
}

static uint8_t *put16(uint8_t *p, uint16_t v)
{
    *p++ = (uint8_t)(v >> 8);
    *p++ = (uint8_t)v;
    return p;
}

static uint8_t tx_allowed(void)
{
    uint32_t t = now();
    uint32_t earned = (t - credit_at) / 100;
    credit_at += earned * 100;
    credit += earned;
    if (credit > CREDIT_MAX)
        credit = CREDIT_MAX;
    return credit >= AIRTIME_TICKS;
}

static void send(uint8_t event)
{
    uint8_t pkt[PKT_LEN];
    uint8_t *p = pkt;

    if (ctr >= ctr_limit)
        counter_reserve();

    *p++ = PKT_HDR_MAILBOX;
    for (uint8_t i = 0; i < 4; i++)
        *p++ = id[i];
    *p++ = (uint8_t)(ctr >> 24);
    *p++ = (uint8_t)(ctr >> 16);
    *p++ = (uint8_t)(ctr >> 8);
    *p++ = (uint8_t)ctr;
    *p++ = event;
    *p++ = state;
    p = put16(p, vbat_mv());
    for (uint8_t i = 0; i < STRIP_PAIRS; i++)
        p = put16(p, signal[i]);
    for (uint8_t i = 0; i < STRIP_PAIRS; i++)
        p = put16(p, baseline[i]);
    *p = flaps;
    packet_mac(pkt, key);
    ctr++;

    credit -= AIRTIME_TICKS;
    radio_load(pkt, PKT_LEN);
    IOCBP = MASK_DIO0;
    IOCBF = 0;
    radio_tx();
    /* TxDone after ~0.8 s; give up after 3 s */
    for (uint8_t n = 0; n < 3 && !DIO0_HIGH(); n++) {
        IOCBF = 0;
        sleep_short();
    }
    IOCBP = 0;
    IOCBF = 0;
    radio_sleep();
}

/* ---- main loop ---- */

static uint8_t read_reeds(void)
{
    uint8_t a, b;
    do {
        a = PORTC & (MASK_DOOR | MASK_FLAP);
        __delay_ms(5);
        b = PORTC & (MASK_DOOR | MASK_FLAP);
    } while (a != b);
    return a;
}

void main(void)
{
    uint8_t pending = PEND_BOOT;
    uint32_t settle_at, flap_since = 0, last_report;

    io_init();
    WDTCON0 = WDT_2S | 1;
    __delay_ms(10);

    uint8_t ok = radio_init() & identity_load();
    baseline_load();
    credit = CREDIT_MAX;
    credit_at = now();
    settle_at = now();
    last_report = settle_at;

    for (;;) {
        CLRWDT();

        /* Flap: a falling edge latched in IOCCF counts even if the flap is
         * already closed again when we get here. */
        uint8_t flap_edge = IOCCFbits.IOCCF5;
        IOCCFbits.IOCCF5 = 0;
        IOCCFbits.IOCCF4 = 0;
        uint8_t reeds = read_reeds();
        uint8_t door_open = !(reeds & MASK_DOOR);
        uint8_t flap_open = !(reeds & MASK_FLAP);
        uint32_t t = now();

        if (door_open != !!(state & STATE_DOOR_OPEN)) {
            state ^= STATE_DOOR_OPEN;
            if (door_open) {
                pending |= PEND_DOOR_OPEN;
                pending &= (uint8_t)~(PEND_MAIL | PEND_DOOR_CLOSE);
            } else {
                pending |= PEND_DOOR_CLOSE;
                settle_at = t + S(SETTLE_S);
            }
        }

        if (door_open) {
            /* Emptying: the flap moves, the strip looks into the room. */
            flap_edge = 0;
        } else if (flap_edge || (flap_open && !(state & STATE_FLAP_OPEN))) {
            if (flaps < 255)
                flaps++;
            pending |= PEND_MAIL;
            flap_since = t;
            settle_at = t + S(SETTLE_S);
        }
        if (flap_open)
            state |= STATE_FLAP_OPEN;
        else
            state &= (uint8_t)~STATE_FLAP_OPEN;
        if (flap_open && t - flap_since < S(FLAP_STUCK_S))
            settle_at = t + S(SETTLE_S);

        if (t - last_report >= S(HEARTBEAT_S))
            pending |= PEND_HEARTBEAT;

        if (ok && pending && tx_allowed()) {
            if (pending & PEND_DOOR_OPEN) {
                send(EVT_DOOR_OPEN);
                pending &= (uint8_t)~PEND_DOOR_OPEN;
                last_report = now();
            } else if (door_open) {
                if (pending & PEND_HEARTBEAT) {
                    send(EVT_HEARTBEAT);   /* last measured values */
                    last_report = now();
                }
                pending &= (uint8_t)~(PEND_HEARTBEAT | PEND_BOOT);
            } else if ((int32_t)(t - settle_at) >= 0) {
                uint8_t event;
                measure();
                if (pending & PEND_BOOT) {
                    event = EVT_BOOT;
                    if (!baseline_valid)
                        baseline_update();
                } else if (pending & PEND_DOOR_CLOSE) {
                    event = EVT_DOOR_CLOSED;
                } else if (pending & PEND_MAIL) {
                    event = EVT_MAIL;
                } else {
                    event = EVT_HEARTBEAT;
                }
                send(event);
                if (pending & PEND_DOOR_CLOSE) {
                    baseline_update();
                    flaps = 0;
                }
                pending = 0;
                last_report = now();
            }
        }
        if (!ok)
            pending = 0;

        /* Poll every second while something is due or the flap is open
         * (closing it raises no interrupt); a jammed flap is left alone. */
        if (pending || (flap_open && t - flap_since < S(FLAP_STUCK_S)))
            sleep_short();
        else
            sleep_long();
    }
}

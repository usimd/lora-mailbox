// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

/* TX-only SX1276 (RFM95W) LoRa driver on MSSP1, SPI mode 0. Register values
 * per the SX1276 datasheet rev 7. The PHY settings must match the doorbell's
 * sx126x/lora_link configuration (esphome-rf-doorbell, esphome/doorbell.yaml)
 * and the keyfob (remote/firmware/src/sx1276.c there). */

#include <stdint.h>

#include "board.h"
#include "radio.h"

#define REG_FIFO       0x00
#define REG_OPMODE     0x01
#define REG_FIFO_PTR   0x0D
#define REG_IRQ_FLAGS  0x12
#define REG_PAYLOAD    0x22
#define REG_VERSION    0x42

#define MODE_FSK_SLEEP 0x00
#define MODE_SLEEP     0x80
#define MODE_STDBY     0x81
#define MODE_TX        0x83

static const uint8_t cfg[][2] = {
    {0x06, 0xD9}, {0x07, 0x13}, {0x08, 0x33}, /* 868.3 MHz (FRF = f / 61.035 Hz) */
    {0x09, 0x80 | (RADIO_DBM - 2)},           /* PA_BOOST (the RFM95W has no RFO path), Pout = 2 + n dBm */
    {0x0B, 0x2B},                             /* OCP on, 100 mA */
    {0x0E, 0x00},                             /* FIFO TX base */
    {0x1D, 0x72},                             /* BW125, CR4/5, explicit header */
    {0x1E, 0x94},                             /* SF9, CRC on */
    {0x26, 0x04},                             /* AGC auto, LDRO off */
    {0x20, 0x00}, {0x21, RADIO_PREAMBLE},     /* preamble symbols */
    {0x39, 0x12},                             /* sync word, = 0x1424 on the SX1262 */
    {0x40, 0x40},                             /* DIO0 = TxDone */
};

static uint8_t xfer(uint8_t out)
{
    SSP1BUF = out;
    while (!SSP1STATbits.BF)
        ;
    return SSP1BUF;
}

static uint8_t reg_read(uint8_t reg)
{
    NSS_LOW();
    xfer(reg & 0x7F);
    uint8_t v = xfer(0);
    NSS_HIGH();
    return v;
}

static void reg_write(uint8_t reg, uint8_t v)
{
    NSS_LOW();
    xfer(reg | 0x80);
    xfer(v);
    NSS_HIGH();
}

uint8_t radio_init(void)
{
    /* Reset pulse: drive RA6 low for 1 ms, release, wait 10 ms (datasheet 7.2.2). */
    LATA &= (uint8_t)~MASK_RF_RST;
    TRISA &= (uint8_t)~MASK_RF_RST;
    __delay_ms(1);
    TRISA |= MASK_RF_RST;
    __delay_ms(10);

    if (reg_read(REG_VERSION) != 0x12)
        return 0;
    reg_write(REG_OPMODE, MODE_FSK_SLEEP);
    __delay_ms(10);
    reg_write(REG_OPMODE, MODE_SLEEP);
    __delay_ms(10);
    for (uint8_t i = 0; i < sizeof cfg / sizeof cfg[0]; i++)
        reg_write(cfg[i][0], cfg[i][1]);
    return reg_read(REG_OPMODE) == MODE_SLEEP;
}

void radio_load(const uint8_t *buf, uint8_t len)
{
    reg_write(REG_OPMODE, MODE_STDBY);
    __delay_us(500);
    reg_write(REG_FIFO_PTR, 0x00);
    reg_write(REG_PAYLOAD, len);
    NSS_LOW();
    xfer(REG_FIFO | 0x80);
    while (len--)
        xfer(*buf++);
    NSS_HIGH();
    reg_write(REG_IRQ_FLAGS, 0xFF);
}

void radio_tx(void)
{
    reg_write(REG_OPMODE, MODE_TX);
}

void radio_sleep(void)
{
    reg_write(REG_IRQ_FLAGS, 0xFF);
    reg_write(REG_OPMODE, MODE_SLEEP);
}

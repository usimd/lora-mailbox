// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

/* Errata DS80000698E: read the data EEPROM through the NVM registers, not FSR. */

#include <xc.h>

#include "nvm.h"

uint8_t nvm_read(uint8_t addr)
{
    NVMCON1 = 0;
    NVMCON1bits.NVMREGS = 1;
    NVMADRH = 0xF0;
    NVMADRL = addr;
    NVMCON1bits.RD = 1;
    return NVMDATL;
}

void nvm_write(uint8_t addr, uint8_t value)
{
    if (nvm_read(addr) == value)
        return;
    NVMCON1 = 0;
    NVMCON1bits.NVMREGS = 1;
    NVMCON1bits.WREN = 1;
    NVMADRH = 0xF0;
    NVMADRL = addr;
    NVMDATL = value;
    /* Interrupts are never enabled (GIE = 0), so the unlock sequence is safe. */
    NVMCON2 = 0x55;
    NVMCON2 = 0xAA;
    NVMCON1bits.WR = 1;
    while (NVMCON1bits.WR)
        ;
    NVMCON1bits.WREN = 0;
}

uint8_t nvm_check(const uint8_t *p, uint8_t len)
{
    uint8_t c = 0x5A;
    while (len--)
        c ^= *p++;
    return c;
}

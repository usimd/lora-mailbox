// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

/* Host test: packet_mac() must match tools/provision.py, and for an 11-byte
 * body the keyfob's MAC (run: make -C tests). */

#include <stdio.h>
#include <string.h>

#include "packet.h"
#include "strip_frame.h"
#include "xtea.h"

int main(void)
{
    uint8_t key[16], pkt[PKT_LEN], x[8];

    for (int i = 0; i < 16; i++)
        key[i] = (uint8_t)i;
    for (int i = 0; i < PKT_BODY_LEN; i++)
        pkt[i] = (uint8_t)(0x12 + i);
    packet_mac(pkt, key);
    for (int i = 0; i < PKT_LEN; i++)
        printf("%02x", pkt[i]);
    printf("\n");

    /* keyfob scheme: E(E(b[0..7]) ^ (b[8..10], 0...)) */
    uint8_t kb[11] = {0x11, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    memcpy(x, kb, 8);
    xtea_encrypt(x, key);
    for (int i = 0; i < 3; i++)
        x[i] ^= kb[8 + i];
    xtea_encrypt(x, key);
    for (int i = 0; i < 8; i++)
        printf("%02x", x[i]);
    printf("\n");

    const uint8_t check[] = "123456789";
    if (strip_crc8(check, 9) != 0xF4) {
        fprintf(stderr, "CRC-8 check value wrong\n");
        return 1;
    }
    return 0;
}

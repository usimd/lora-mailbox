// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

#include "packet.h"
#include "xtea.h"

void packet_mac(uint8_t pkt[PKT_LEN], const uint8_t key[16])
{
    uint8_t x[8] = {0};

    for (uint8_t off = 0; off < PKT_BODY_LEN; off += 8) {
        for (uint8_t i = 0; i < 8; i++)
            x[i] ^= (uint8_t)(off + i < PKT_BODY_LEN ? pkt[off + i] : 0);
        xtea_encrypt(x, key);
    }
    for (uint8_t i = 0; i < 8; i++)
        pkt[PKT_BODY_LEN + i] = x[i];
}

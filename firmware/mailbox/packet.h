// SPDX-FileCopyrightText: 2026 usimd
// SPDX-License-Identifier: Apache-2.0

/* Authenticated LoRa packet, protocol v1 of the doorbell's lora_link, type 2 (mailbox).
 * Multi-byte values are big-endian.
 *
 *   0      header 0x12 (version 1 << 4 | type 2)
 *   1..4   device ID
 *   5..8   counter (strictly rising, the doorbell drops replays)
 *   9      event (EVT_*)
 *   10     state: bits 0..2 mail seen by pair 1..3, bit 5 door open,
 *          bit 6 flap open, bit 7 strip not answering
 *   11..12 battery voltage in mV
 *   13..18 pair 1..3 signal (on - off, sum of 8 conversions, 0..8184)
 *   19..24 pair 1..3 empty baseline, same unit
 *   25     flap openings since the door was last closed (saturates at 255)
 *   26..33 XTEA CBC-MAC over bytes 0..25, zero-padded to 32 bytes
 *
 * The MAC is the keyfob's (bytes 0..10, padded to 16) extended to more blocks,
 * so lora_auth.h can check both with one function. */

#ifndef PACKET_H
#define PACKET_H

#include <stdint.h>

#define PKT_HDR_MAILBOX 0x12
#define PKT_BODY_LEN    26
#define PKT_LEN         (PKT_BODY_LEN + 8)

#define EVT_BOOT        0x01
#define EVT_MAIL        0x02
#define EVT_DOOR_OPEN   0x03
#define EVT_DOOR_CLOSED 0x04
#define EVT_HEARTBEAT   0x05

#define STATE_MAIL_MASK  0x07
#define STATE_DOOR_OPEN  0x20
#define STATE_FLAP_OPEN  0x40
#define STATE_STRIP_FAIL 0x80

void packet_mac(uint8_t pkt[PKT_LEN], const uint8_t key[16]);

#endif

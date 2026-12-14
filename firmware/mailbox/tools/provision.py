#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 usimd
# SPDX-License-Identifier: Apache-2.0
"""Give the mailbox sensor its LoRa identity and check its packets.

  provision.py new <name> --hex default.hex        new random ID + key, writes <name>.hex
  provision.py hex --keyfile keys/<name>.json --hex default.hex [--counter N]
  provision.py decode --keyfile keys/<name>.json <68 hex digits>
  provision.py vector                              test vector for tests/packet_test.c

The identity goes into the data EEPROM (nvm.h) of the hex file; flash the
result with MPLAB IPE or MPLAB. The doorbell needs the printed secrets line.
"""
import argparse
import json
import secrets
import sys
from pathlib import Path

KEYS = Path(__file__).resolve().parent.parent / "keys"
EEPROM_WORD = 0xF000          # PIC16F18854 data EEPROM in the hex file (word address)
NVM_MAGIC, NVM_ID, NVM_KEY, NVM_CTR = 0x4D, 0x01, 0x05, 0x20
HDR_MAILBOX, BODY_LEN = 0x12, 26
EVENTS = {1: "boot", 2: "mail", 3: "door open", 4: "door closed", 5: "heartbeat"}


def xtea_encrypt(block: bytes, key: bytes) -> bytes:
    v0, v1 = int.from_bytes(block[:4], "big"), int.from_bytes(block[4:], "big")
    k = [int.from_bytes(key[i:i + 4], "big") for i in range(0, 16, 4)]
    s, m = 0, 0xFFFFFFFF
    for _ in range(32):
        v0 = (v0 + ((((v1 << 4) ^ (v1 >> 5)) + v1) ^ (s + k[s & 3]))) & m
        s = (s + 0x9E3779B9) & m
        v1 = (v1 + ((((v0 << 4) ^ (v0 >> 5)) + v0) ^ (s + k[(s >> 11) & 3]))) & m
    return v0.to_bytes(4, "big") + v1.to_bytes(4, "big")


def mac(body: bytes, key: bytes) -> bytes:
    """XTEA CBC-MAC over the body, zero-padded to whole 8-byte blocks."""
    body += bytes(-len(body) % 8)
    x = bytes(8)
    for i in range(0, len(body), 8):
        x = xtea_encrypt(bytes(a ^ b for a, b in zip(x, body[i:i + 8])), key)
    return x


def check(b: bytes) -> int:
    c = 0x5A
    for v in b:
        c ^= v
    return c


def eeprom_image(dev_id: bytes, key: bytes, counter: int) -> dict[int, int]:
    ctr = counter.to_bytes(4, "big")
    data = {0: NVM_MAGIC}
    data.update({NVM_ID + i: b for i, b in enumerate(dev_id)})
    data.update({NVM_KEY + i: b for i, b in enumerate(key)})
    data.update({NVM_CTR + i: b for i, b in enumerate(ctr + bytes([check(ctr)]))})
    return data


def read_hex(path: Path) -> dict[int, int]:
    raw, base = {}, 0
    for line in path.read_text().split():
        n, addr, typ = int(line[1:3], 16), int(line[3:7], 16), int(line[7:9], 16)
        data = bytes.fromhex(line[9:9 + 2 * n])
        if typ == 4:
            base = int.from_bytes(data, "big") << 16
        elif typ == 0:
            for i, b in enumerate(data):
                raw[base + addr + i] = b
    return raw


def write_hex(raw: dict[int, int], path: Path) -> None:
    def rec(addr: int, typ: int, data: bytes) -> str:
        r = bytes([len(data), addr >> 8 & 0xFF, addr & 0xFF, typ]) + data
        return ":" + (r + bytes([-sum(r) & 0xFF])).hex().upper()

    out, upper, addrs, i = [], None, sorted(raw), 0
    while i < len(addrs):
        start = addrs[i]
        if start >> 16 != upper:
            upper = start >> 16
            out.append(rec(0, 4, upper.to_bytes(2, "big")))
        chunk = [raw[start]]
        while (i + len(chunk) < len(addrs) and len(chunk) < 16 and addrs[i + len(chunk)] == start + len(chunk)
               and (start + len(chunk)) >> 16 == upper):
            chunk.append(raw[start + len(chunk)])
        out.append(rec(start & 0xFFFF, 0, bytes(chunk)))
        i += len(chunk)
    out.append(":00000001FF")
    path.write_text("\n".join(out) + "\n")


def build_hex(fw: Path, ident: dict, counter: int, out: Path) -> None:
    raw = read_hex(fw)
    for addr, v in eeprom_image(bytes.fromhex(ident["id"]), bytes.fromhex(ident["key"]), counter).items():
        raw[2 * (EEPROM_WORD + addr)] = v
        raw[2 * (EEPROM_WORD + addr) + 1] = 0
    write_hex(raw, out)
    print(f"wrote {out}")


def decode(pkt: bytes, key: bytes) -> str:
    if len(pkt) != BODY_LEN + 8 or pkt[0] != HDR_MAILBOX:
        return "not a mailbox packet"
    ok = secrets.compare_digest(mac(pkt[:BODY_LEN], key), pkt[BODY_LEN:])
    u16 = lambda o: int.from_bytes(pkt[o:o + 2], "big")
    st = pkt[10]
    return "\n".join([
        f"MAC        {'ok' if ok else 'BAD'}",
        f"ID         {pkt[1:5].hex()}",
        f"counter    {int.from_bytes(pkt[5:9], 'big')}",
        f"event      {EVENTS.get(pkt[9], hex(pkt[9]))}",
        f"mail       {[bool(st >> i & 1) for i in range(3)]}",
        f"door open  {bool(st & 0x20)}, flap open {bool(st & 0x40)}, strip fault {bool(st & 0x80)}",
        f"battery    {u16(11)} mV",
        f"signal     {[u16(13 + 2 * i) for i in range(3)]}",
        f"baseline   {[u16(19 + 2 * i) for i in range(3)]}",
        f"flaps      {pkt[25]}",
    ])


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("new")
    p.add_argument("name")
    p.add_argument("--hex", type=Path, required=True)
    p = sub.add_parser("hex")
    p.add_argument("--keyfile", type=Path, required=True)
    p.add_argument("--hex", type=Path, required=True)
    p.add_argument("--counter", type=int, default=0,
                   help="start counter; above the last one the doorbell accepted when reusing an identity")
    p = sub.add_parser("decode")
    p.add_argument("--keyfile", type=Path, required=True)
    p.add_argument("packet")
    sub.add_parser("vector")
    a = ap.parse_args()

    if a.cmd == "new":
        KEYS.mkdir(exist_ok=True)
        kf = KEYS / f"{a.name}.json"
        if kf.exists():
            sys.exit(f"{kf} exists; use 'hex --keyfile {kf}'")
        ident = {"name": a.name, "id": secrets.token_hex(4), "key": secrets.token_hex(16)}
        kf.write_text(json.dumps(ident, indent=2) + "\n")
        build_hex(a.hex, ident, 0, a.hex.with_name(f"{a.name}.hex"))
        print(f'esphome/secrets.yaml:  lora_mailbox_{a.name}: "{ident["id"]}:{ident["key"]}"')
    elif a.cmd == "hex":
        ident = json.loads(a.keyfile.read_text())
        build_hex(a.hex, ident, a.counter, a.hex.with_name(f"{ident['name']}.hex"))
    elif a.cmd == "decode":
        ident = json.loads(a.keyfile.read_text())
        print(decode(bytes.fromhex(a.packet), bytes.fromhex(ident["key"])))
    else:
        key = bytes(range(16))
        body = bytes(range(0x12, 0x12 + BODY_LEN))
        print((body + mac(body, key)).hex())
        kb = bytes([0x11]) + bytes(range(1, 11))
        print(mac(kb, key).hex())
    return 0


if __name__ == "__main__":
    sys.exit(main())

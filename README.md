[![Hardware: CERN-OHL-S-2.0](https://img.shields.io/badge/hardware-CERN--OHL--S--2.0-blue)](./LICENSES/CERN-OHL-S-2.0.txt)
[![Firmware: Apache-2.0](https://img.shields.io/badge/firmware-Apache--2.0-blue)](./LICENSES/Apache-2.0.txt)
[![REUSE status](https://api.reuse.software/badge/github.com/usimd/lora-mailbox)](https://api.reuse.software/info/github.com/usimd/lora-mailbox)

# LoRa mailbox sensor

Battery-powered sensor for a metal apartment-building mailbox. It reports new mail, the fill state and emptying
via LoRa (868 MHz) to the [esphome-rf-doorbell](https://github.com/usimd/esphome-rf-doorbell) board, which forwards
it to Home Assistant.

## Hardware

- **MCU:** PIC16F18854 (SOIC-28). Sleeps until a reed switch or the radio raises an interrupt-on-change.
- **Radio:** RFM95W-868 (SX1276), LoRa SF7 / BW125 / CR4-5, sync word `0x12` (matches `0x1424` on the doorbell's
  SX1262). Molex 211140 FPC antenna on U.FL, behind a pi-match footprint.
- **Power:** 2x Li-FeS2 AAA (GP24LF) in series, P-FET reverse protection, TPS63900 buck-boost at 3.3 V.
  The Keystone 2468 holder sits directly on the PCB. Battery voltage is read through a 10M/10M divider.
- **Flap and door:** two reed switches on interrupt-on-change inputs. The flap reed is NO, the door reed is NC and
  held open by a magnet on the box body while the door is closed, so neither draws current at rest.
- **Fill state:** two IR reflective pairs (TSAL6200 + SFH 309 FA) on a strip at the bottom of the door's inside,
  ~2 cm above the floor, at 1/3 and 2/3 of the width. They look at the back wall, which is lined with matte black
  flock. Mail stands upright in the shallow box and reflects far more than the flock. Each reading takes one ADC
  sample with the LED off and one with it pulsed on; the difference cancels ambient light. A reading counts as
  "mail" above a multiple of the empty baseline, which is re-learned every time the door closes.
- **Mechanics:** the PCB sits on the door below the insertion slot in a 3D-printed housing with a ramp. The sensor
  strip and reeds are connected via PicoBlade cables.

The bill of materials with manufacturer part numbers is kept in the schematic's `MPN` fields; CI exports it.

## Firmware

Two MPLAB projects (MPLAB for VS Code, XC8 3.10), each opened from its own folder:

- `firmware/sensor-strip/` (PIC12LF1552 on the strip): runs only while the main board powers the strip. It reads
  each of the three IR pairs with the LED off and on (8 conversions each) and sends one 17-byte frame at 9600 baud
  on the data wire (software UART on RA0, the chip has no EUSART), then sleeps until the power is cut. Frame layout:
  `firmware/sensor-strip/main.c`.
- `firmware/mailbox/` (PIC16F18854): sleeps (Timer1 on LFINTOSC as clock, reeds on interrupt-on-change) and sends
  an authenticated LoRa packet on these events:

  | Event | When |
  |---|---|
  | boot | after reset |
  | mail | flap opened, 3 s after it closed again (or 60 s if a parcel keeps it open) |
  | door open | immediately |
  | door closed | 3 s after closing; the empty baselines are re-learned afterwards |
  | heartbeat | every 6 h |

  Each packet carries the battery voltage, the three IR signals (LED on minus off), their empty baselines, the
  number of flap openings since the door was last closed and the fill state: a pair reads "mail" when its signal is
  more than 4x its baseline and at least 80 counts above it. Layout: `firmware/mailbox/packet.h`.
  The radio settings match the doorbell's `lora_link` receiver and the keyfob (868.3 MHz, SF9, BW125, CR4/5,
  136-symbol preamble, sync word `0x12`, +14 dBm on PA_BOOST). One packet takes ~0.8 s of airtime; a duty-cycle
  budget of 36 s per hour holds packets back when needed.

### Identity

The packets carry the doorbell keyfob's XTEA CBC-MAC and a rising counter, so the doorbell only accepts this
sensor. ID and key live in the data EEPROM:

```sh
cd firmware/mailbox
tools/provision.py new mailbox --hex out/mailbox/default.hex   # writes out/mailbox/mailbox.hex and keys/mailbox.json
```

Flash `mailbox.hex` and put the printed line into the doorbell's `secrets.yaml`. Keep `keys/` private (ignored by
git). After a later firmware-only update keep the EEPROM (the MPLAB project preserves it), or re-create the hex
with `tools/provision.py hex --keyfile keys/mailbox.json --hex ... --counter <above the last accepted counter>`.
`tools/provision.py decode` checks and decodes a received packet; `make -C tests` checks the C MAC code against it.

### Programming

Insert the batteries first: the programmer must not power the main board (it would feed the TPS63900 output).
The strip is programmed through its own 5-pin header with the strip powered from the programmer or the main board.

## Receiver side

The doorbell's `lora_link` component listens with the SX1262 RX duty cycle and DIO1 as wake source; the 136-symbol
preamble covers its 517 ms cycle. It has to accept packet type 2 (34 bytes, MAC over 26 bytes) next to the keyfob's
type 1 and publish the mailbox fields to Home Assistant.

## Build artifacts

CI checks REUSE compliance, builds both firmware images (and runs the packet test), runs ERC and exports the
schematic PDF and BOM as workflow artifacts.

## License

- Hardware (schematic, PCB, footprints, housing, renders and documentation):
  [CERN-OHL-S-2.0](./LICENSES/CERN-OHL-S-2.0.txt).
- Firmware (`firmware/`) and CI: [Apache-2.0](./LICENSES/Apache-2.0.txt).

Per-file details follow the [REUSE](https://reuse.software) specification (SPDX headers and
[`REUSE.toml`](./REUSE.toml)); CI checks compliance with `reuse lint`.

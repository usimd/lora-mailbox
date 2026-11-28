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

## Receiver side

The doorbell has to listen while in deep sleep: SX1262 RX duty cycle, DIO1 (GPIO3) as wake source, a preamble on
the sensor at least as long as the duty-cycle period, and a packet type for mailbox events.

## Build artifacts

CI checks REUSE compliance, runs ERC and exports the schematic PDF and BOM as workflow artifacts.

## License

- Hardware (schematic, PCB, footprints, housing, renders and documentation):
  [CERN-OHL-S-2.0](./LICENSES/CERN-OHL-S-2.0.txt).
- Firmware (`firmware/`) and CI: [Apache-2.0](./LICENSES/Apache-2.0.txt).

Per-file details follow the [REUSE](https://reuse.software) specification (SPDX headers and
[`REUSE.toml`](./REUSE.toml)); CI checks compliance with `reuse lint`.

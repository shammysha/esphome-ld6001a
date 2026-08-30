# esphome-ld6001a

*[Читать по-русски](README.ru.md)*

A minimal ESPHome external component for the Hi-Link HLK-LD6001A 60GHz mmWave human
tracking radar — UART only, per-target X/Y/Z position in meters, nothing else.

## Why

Hi-Link's own protocol for this module ("demo"/detailed mode, `AT+DEBUG=3`) streams
variable-length binary frames with real per-target X/Y/Z floats — genuine 3D position
from a single 4T4R module, not just presence/count. There's a fuller community component
([`Devristo/esphome-hlk-ld6001`](https://github.com/Devristo/esphome-hlk-ld6001)) covering
zones, persisted config, and enter/leave triggers, but at the time this was written it
didn't compile cleanly under esp-idf (missing `esphome/components/json` and
`esphome/core/automation.h` includes) — this component is a from-scratch, deliberately
smaller rewrite: no zones, no runtime `number:` config UI, no triggers, just the frame
parser and X/Y/Z/target-count sensors, built directly from Hi-Link's own manual protocol
description.

## Features

- Per-target `x`/`y`/`z` sensors (meters) for up to 3 simultaneous targets, plus a
  `target_count` sensor.
- Ground radius (`AT+RANGE`) and installation height (`AT+HEIGHTD`) are sent once at
  boot from static YAML config — no runtime `number:` entities to configure them live.
- Optional `reset_pin` (NRST) — driven high (out of reset) at startup.
- `throttle` controls how often sensors publish (default 200ms), independent of how fast
  the module actually streams frames.

Not included on purpose: zones, `on_target_enter`/`on_target_left` triggers, persisted
config, breathing/heartbeat (that's a different Hi-Link module, the LD6002 line). If you
need any of those, `Devristo/esphome-hlk-ld6001` covers more ground.

## Installation

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/shammysha/esphome-ld6001a
      ref: main
    components: [ld6001a]

uart:
  id: my_uart
  tx_pin: GPIO1   # -> module RX
  rx_pin: GPIO2   # -> module TX
  baud_rate: 921600  # factory default; match whatever the module is actually set to

ld6001a:
  id: radar
  uart_id: my_uart
  reset_pin: GPIO4
  ground_radius_cm: 600
  installation_height_cm: 270

sensor:
  - platform: ld6001a
    ld6001a_id: radar
    target_count:
      name: Target count
    target_1:
      x:
        name: Target 1 X
      y:
        name: Target 1 Y
      z:
        name: Target 1 Z
```

See [`examples/single-target.yaml`](examples/single-target.yaml) for a full standalone
device config.

## Protocol notes

- Frame header: `01 02 03 04 05 06 07 08`, followed by a `LENGTH` (uint32) that counts the
  header itself plus everything through the last target record — but **not** the trailing
  1-byte XOR check. Verified against the worked example in Hi-Link's own manual (`LENGTH =
  64` = 8-byte header + 6×4-byte envelope fields + one 32-byte target record).
- Each target record is 32 bytes: 4 reserved + `id`(u32) + `x`/`y`/`z`/`vx`/`vy`/`vz`
  (float32 each, only x/y/z are read here).
- The module must be in detailed/demo protocol mode (`AT+DEBUG=3`) for X/Y/Z to appear at
  all — the default simple mode (`AT+DEBUG=0`) only reports a target count.

## Credits

API shape (`uart::UARTDevice` usage, `setup()`/`loop()` structure, sensor platform
layout) informed by studying [`Devristo/esphome-hlk-ld6001`](https://github.com/Devristo/esphome-hlk-ld6001) —
the frame parsing and AT-command logic here is original, written from Hi-Link's manual
directly.

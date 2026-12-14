# Trolley-light

A solar rear lamp for sugarcane tractor-trolleys, checked at the sugar-factory weighbridge.

From November to April the factories around Kopargaon (Ahmednagar district, Maharashtra) crush
round the clock, and tractors pull one or two overloaded cane trolleys along state highways all
night. Most have no working tail lamp. Whatever reflector they had is under the cane. A car at
80 km/h behind a trolley doing 20 needs about 49 m to slow down; an unlit, cane-covered trolley
shows up in low beam at around 35 m.

Each kit has its own panel, battery and a 24 GHz vehicle radar, so it doesn't depend on the
tractor's wiring. It glows after dusk. When a vehicle closes in faster than 15 km/h it flashes
three times a second, starting at 80 m or six seconds before impact, whichever comes first. If the
battery runs low it gives up the steady glow first and keeps the strobe.

Every trolley has to cross the factory weighbridge to get paid. The kit broadcasts a small
Bluetooth beacon (trolley ID, battery, whether it stayed lit last night), and a phone at the gate
lists the trolleys that need attention before they unload.

Entry for the Road Safety Innovation Challenge 2027, theme "Safer speeds on rural roads and highways".

## What's here

| Path | What it is |
|---|---|
| `firmware/trolley_light/` | ESP32-C3 sketch. `trolley.cpp` holds the lamp logic, the LD2451 frame parser and the beacon format; the `.ino` only does pins, radio and storage. |
| `test/test_trolley.cpp` | 16 host tests for the lamp logic. Also writes `gate/vectors.json`. |
| `gate/` | Weighbridge tool. Reads BLE scan logs and the factory's trolley list, prints who may unload. |
| `sim/` | Season energy balance and a warning-distance model, plus the animation used in the video. |
| `demo/` | Charts and the approach animation. |
| `docs/` | Wiring, bill of materials, video script. |

## Running it

```
python3 -m venv .venv && .venv/bin/pip install pytest matplotlib
make test PY=.venv/bin/python      # C++ tests, then gate + sim tests
make demo PY=.venv/bin/python      # regenerates demo/
make firmware                      # needs arduino-cli, esp32 core, NimBLE-Arduino 2.x
```

The gate tool on the sample data:

```
$ python3 gate/gate.py gate/sample/registry.csv gate/sample/scans.jsonl 1765700000
 Trolley  Vehicle        Transporter        Verdict              Nights  Batt
    1004  MH17 AB 1004   Pawar              NO LAMP SEEN
    1003  MH17 AB 1003   Jadhav             NOT LIT LAST NIGHT        2   4.1
    1002  MH17 AB 1002   Kale               OK, BATTERY LOW          30  3.32
    1001  MH17 AB 1001   Shinde             OK                       12   3.9
```

The C++ tests write the beacon test vectors and the Python tests decode them, so the firmware and
the gate tool can't drift apart without a test failing.

## Results so far, and what they rest on

- Firmware compiles for the ESP32-C3 (about 600 KB flash, 24 KB RAM). It has not run on a board yet.
- The LD2451 report frame layout comes from the ESPHome LD2451 component, which follows Hi-Link's
  serial protocol PDF. It needs checking against a real module.
- Energy: our first sizing (two 18650s, 6 W panel) ran flat on most nights in the simulation,
  because the radar alone uses about 7 Wh a night. Four cells and a 10 W panel keep the glow on
  every night from 1 Nov to 30 Apr, with at least 41 % left at dawn. The radar and LED power
  figures are datasheet-level guesses until measured on the bench.
- Warning distance: with the radar range taken as 80 m, the strobe starts early enough for a
  driver to match trolley speed up to 100 km/h. At 110 km/h and above it doesn't. The 35 m
  low-beam figure for an unlit trolley is an estimate, not a measurement.
- Not handled yet: heavy rain cuts radar range, kits can be stolen (each kit is registered to a
  trolley and checked every trip, which helps but doesn't prevent it), and the BLE scan at the
  gate is a log file today, not a phone app.

## Next

Bench kit with a real LD2451, measured current draw, an approach test on an empty road with a
car at known speeds, and a phone scanner app for the gate.

## Credits

LD2451 frame layout: [WizBangCrash/esphome-ld2451](https://github.com/WizBangCrash/esphome-ld2451).
BLE: [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino).

Sahil Bhalerao, sahil.netwin@gmail.com

<div align="center">

# SagapSat Pass Console

**Read-only ESP32-E + SSD1306 OLED bench instrument for student Meteor LRPT weather-satellite ground stations**

[![Open in Velxio](https://img.shields.io/badge/Velxio_Simulator-Open_Live_Circuit-0ea5e9?style=for-the-badge)](https://velxio.dev/project/22e027de-fa9a-47af-8a02-b43dc329cc0c)
[![MCU](https://img.shields.io/badge/MCU-FireBeetle_2_ESP32--E-1f6feb?style=for-the-badge)](https://www.dfrobot.com/product-2195.html)
[![Display](https://img.shields.io/badge/OLED-SSD1306_128×64_I²C-10b981?style=for-the-badge)](https://www.dfrobot.com/product-1576.html)
[![Downlink](https://img.shields.io/badge/Downlink-Meteor--M2--3_LRPT-f59e0b?style=for-the-badge)](meteor-2026-11-04-replay.json)

<br />

<img src="assets/oled-modes.svg" alt="SagapSat Pass Console — Four-View SSD1306 OLED Interface" width="100%" />

</div>

---

## Overview

During a low-elevation VHF LRPT weather-satellite pass, a student ground-station operator needs an immediate, read-only answer on the bench without digging through receiver logs:

> **Are we still searching for signal, is the deframer locked, are CADU frames actively saving to disk, and how fresh is the evidence?**

**SagapSat Pass Console** is a compact `$23.80` hardware telemetry display and pass-replay unit developed for **Team Magalona's WNI (Sierra Madre) project**. In the research workflow, capturing a clean Meteor-M2-3 LRPT pass is the critical acquisition step prior to geographic registration and cloud/rainfall analysis.

The console pairs two capabilities in one firmware image:

1. **Deterministic Pass Replay (`REPLAY` & `RESULT`)** — Plays back seven real SatDump readings from Team Magalona's **November 4, 2026 Meteor-M2-3** reception (`135` validated CADUs, partial image strip) with a live on-screen SNR sparkline.
2. **Fail-Safe Live Bench Telemetry (`TEST` & `LIVE`)** — Streams compact ASCII frames over `115200`-baud USB serial from [`station_bridge.py`](station_bridge.py), enforcing separate freshness watchdogs for the USB serial link, station heartbeat, and RF demodulator telemetry so stale data never masquerades as an active frame lock.

---

## November 4, 2026 Meteor-M2-3 Pass Profile

The built-in replay reproduces an actual reception transition captured by SatDump (`native-reception.log`, starting at `2026-11-04 13:17:30`): carrier rise prior to sync, brief deframer lock peaking at **3.50 dB SNR**, and post-peak loss of lock yielding **135 validated CADU frames**.

<div align="center">
  <img src="assets/meteor-pass-timeline.svg" alt="Meteor-M2-3 LRPT Reception Profile — 2026-11-04" width="100%" />
</div>

| Sample | Elapsed | SNR (dB) | SatDump Deframer | Console Status |
| :---: | :---: | :---: | :---: | :--- |
| `1/7` | `+00s` | `0.00` | `NOSYNC` | `SEARCHING` |
| `2/7` | `+10s` | `1.46` | `NOSYNC` | `SEARCHING` |
| `3/7` | `+20s` | `3.46` | `SYNCED` | `FRAME LOCK` |
| `4/7` | `+30s` | `3.50` | `SYNCED` | `FRAME LOCK` |
| `5/7` | `+40s` | `0.00` | `SYNCING` | `REACQUIRING` |
| `6/7` | `+50s` | `0.00` | `SYNCING` | `REACQUIRING` |
| `7/7` | `+60s` | `0.54` | `SYNCING` | `REACQUIRING` |
| **Summary** | **Archive** | — | **135 Validated CADUs** | **`PARTIAL IMAGE`** |

> [!NOTE]
> Validated archive CADU counts (`135` on the `RESULT` view) are intentionally kept distinct from live file-growth record counts (`CADU RECORDS` on the `LIVE` view) so operators never confuse raw file growth during a pass with post-pass validated imagery.

---

## System Architecture & State Machine

### End-to-End Ground Station Pipeline

```mermaid
flowchart LR
    Sat["Meteor-M2-3 Satellite (VHF LRPT)"] --> SDR["SDR + SatDump Host"]
    SDR -->|"station-live.json"| Bridge["station_bridge.py (2 s Poll + Age Guard)"]
    SDR -.->|"native-reception.log"| Fixture["meteor-2026-11-04-replay.json (7 Samples)"]
    Bridge -->|"USB Serial 115200 baud (ASCII T-frame)"| MCU["FireBeetle 2 ESP32-E (Watchdogs + UI)"]
    Fixture -.->|"Compiled Replay Table"| MCU
    Buttons["STEP (GPIO18) + MODE (GPIO19)"] -->|"Active-LOW Pull-Up"| MCU
    MCU -->|"I2C 0x3C (GPIO21 / GPIO22)"| OLED["Gravity 128x64 OLED (4 Views)"]
```

### View Navigation & Freshness Watchdogs

```mermaid
stateDiagram-v2
    [*] --> REPLAY : Boot (auto-advance every 2.9 s)
    REPLAY --> REPLAY : STEP / Key N (next sample, pause auto)
    REPLAY --> RESULT : Sample 7 of 7 complete or MODE / Key M
    RESULT --> REPLAY : STEP / Key N (restart pass replay)
    RESULT --> TEST : MODE / Key M
    TEST --> TEST : STEP / Key N (toggle FRAME LOCK vs DATA STALE)
    TEST --> LIVE : MODE / Key M
    LIVE --> REPLAY : MODE / Key M
    REPLAY --> LIVE : First valid USB T-frame received
    RESULT --> LIVE : First valid USB T-frame received
    TEST --> LIVE : First valid USB T-frame received
```

---

## Interactive Circuit Simulation (Velxio)

<div align="center">
  <a href="https://velxio.dev/project/22e027de-fa9a-47af-8a02-b43dc329cc0c">
    <img src="sagapsat-velxio-result.png" alt="SagapSat Pass Console running in Velxio" width="560" />
  </a>
</div>

### Run the Demo

1. Open the **[Live Velxio Project](https://velxio.dev/project/22e027de-fa9a-47af-8a02-b43dc329cc0c)** (or import [`SagapSat Pass Console.vlx`](SagapSat%20Pass%20Console.vlx)) and press **Run**.
2. Watch the OLED step automatically through all seven November 4 SatDump readings (~3 emulated seconds per reading) before landing on the `RESULT` summary (`135 VALIDATED CADU FRAMES` · `PARTIAL IMAGE`).
3. Use the pushbuttons, keyboard shortcuts, or `115200`-baud Serial Monitor (with **Newline** enabled) to inspect every operating state:

| Control | Pin | Velxio Key | Serial Cmd | Action |
| :--- | :---: | :---: | :---: | :--- |
| **Blue `STEP`** | `GPIO18` | `N` | `n` | **REPLAY:** Advance one sample & pause auto-play<br/>**RESULT:** Restart pass replay from `+00s`<br/>**TEST:** Toggle synthetic dropout (`FRAME LOCK` ↔ `DATA STALE`) |
| **Green `MODE`** | `GPIO19` | `M` | `m` | Cycle `REPLAY` → `RESULT` → `TEST` → `LIVE` |
| *Direct Jump* | — | — | `r` / `l` | Jump directly to `REPLAY` (`r`) or `LIVE` (`l`) over USB serial |

### Simulator-Only Live USB Packet Test

In Velxio's **Serial Monitor** (`115200` baud, **Newline** enabled), send:

```text
T,1,3460,1,1,18,10000,3000
```

- The console automatically switches to **`LIVE`** and displays `FRAMES SAVING`, `SNR 3.46 dB`, `18 CADU RECORDS`, and `STATION AGE 3s`.
- Stop sending packets for **15 emulated seconds** to verify the watchdog transition to `STATION UNAVAILABLE` (`-- dB   -- frames`).

---

## Hardware Build & Bench Wiring

### Bill of Materials

The two active DFRobot modules total **`$23.80`** (at frozen Velxio × DFRobot contest pricing), plus two standard 4-leg tactile switches:

| Qty | Component | Part Number | Role | Unit / Total |
| :-: | :--- | :---: | :--- | ---: |
| 1 | [DFRobot FireBeetle 2 ESP32-E](https://www.dfrobot.com/product-2195.html) | `DFR0654` | Telemetry parser, freshness timers, OLED driver | `$8.90` |
| 1 | [DFRobot Gravity 128×64 I²C OLED](https://www.dfrobot.com/product-1576.html) | `DFR0486` | SSD1306 monochrome pass & telemetry display | `$14.90` |
| 2 | Momentary Tactile Pushbuttons | Generic | `STEP` (`GPIO18`) and `MODE` (`GPIO19`) inputs | Basic parts |
| | **Total Listed BOM** | | | **`$23.80`** |

### Pinout Table

Power the FireBeetle over USB from the ground-station host and drive the OLED from the regulated `3V3` rail:

| Peripheral | Pin / Leg | FireBeetle 2 ESP32-E | Notes |
| :--- | :---: | :---: | :--- |
| **DFR0486 OLED** | `VCC` | `3V3` | 3.3 V logic & display supply |
| **DFR0486 OLED** | `GND` | `GND` | Common ground |
| **DFR0486 OLED** | `SDA` | `GPIO21` | Hardware I²C data (`0x3C`) |
| **DFR0486 OLED** | `SCL` | `GPIO22` | Hardware I²C clock (`0x3C`) |
| **`STEP` Pushbutton** | Contact A / B | `GPIO18` / `GND` | Internal `INPUT_PULLUP` enabled (active `LOW`, 25 ms debounce) |
| **`MODE` Pushbutton** | Contact A / B | `GPIO19` / `GND` | Internal `INPUT_PULLUP` enabled (active `LOW`, 25 ms debounce) |

> [!TIP]
> Wire across **opposite electrical contacts** on 4-leg tactile switches so pressing the button pulls the GPIO pin cleanly to `GND`.

### Flashing the Firmware

1. Open [`firmware/SagapSatPassConsole/SagapSatPassConsole.ino`](firmware/SagapSatPassConsole/SagapSatPassConsole.ino) in Arduino IDE (or compile with `arduino-cli` targeting `DFRobot FireBeetle 2 ESP32-E` / `esp32:esp32:dfrobot_firebeetle2_esp32e`).
2. Install the required libraries from Library Manager:
   - `Adafruit SSD1306`
   - `Adafruit GFX Library`
   - `Adafruit BusIO`
3. Flash over USB (`115200` baud serial monitor).

---

## Live Station USB Bridge

On the ground-station machine writing SagapSat's `station-live.json`, install dependencies and start the read-only serial forwarder:

```bash
pip install -r requirements.txt
python3 station_bridge.py /dev/ttyUSB0 /path/to/station-live.json
```

### Expected `station-live.json` Input

```json
{
  "satdump_running": true,
  "snr_db": 3.46,
  "frame_lock": true,
  "frames_growing": true,
  "frames": 18,
  "telemetry_utc": "2026-11-04T13:17:50Z",
  "sampled_utc": "2026-11-04T13:17:57Z"
}
```

### Wire Protocol & Three-Tier Freshness Watchdogs

`station_bridge.py` validates types, clamps clock skew, and emits newline-delimited ASCII records every `2` seconds (`dsrdtr=False` to avoid resetting ESP32 auto-reset bridges):

```text
T,<active>,<snr_mdB>,<locked>,<growing>,<frames>,<rf_age_ms>,<station_age_ms>\n
```

| Field | Range / Sentinel | Meaning |
| :--- | :--- | :--- |
| `active` | `0` or `1` | `1` when `satdump_running` is `true` (`RECEIVER IDLE` when `0`) |
| `snr_mdB` | `-100000..100000` or `-999999` | SNR in milli-decibels (`3460` = `3.46 dB`; `-999999` = unavailable) |
| `locked` | `1`, `0`, or `-1` | `1` = `FRAME LOCK`, `0` = `SEARCHING`, `-1` = unknown (`RF UNAVAILABLE`) |
| `growing` | `0` or `1` | `1` when CADU output file is actively growing (`FRAMES SAVING`) |
| `frames` | `0..4294967295` | Live CADU record count in the active capture file |
| `rf_age_ms` | `0..3600000` | Age of last RF demodulator sample (`RF_TIMEOUT = 90 s` hides expired SNR/lock) |
| `station_age_ms` | `0..359999` | Age of `station-live.json` heartbeat (`STATION_TIMEOUT = 360 s`, `SERIAL_TIMEOUT = 15 s`) |

### Running Bridge Unit Tests

```bash
python3 -m unittest discover -s tests -v
```

---

## Repository Structure

```text
.
├── README.md                                          # Documentation, diagrams, BOM & protocol spec
├── SagapSat Pass Console.vlx                          # Importable Velxio circuit + firmware bundle
├── assets/
│   ├── meteor-pass-timeline.svg                       # Nov 4, 2026 Meteor-M2-3 SNR & deframer timeline
│   └── oled-modes.svg                                 # Pixel-accurate 4-view SSD1306 128×64 showcase
├── firmware/
│   └── SagapSatPassConsole/
│       └── SagapSatPassConsole.ino                    # ESP32-E firmware (Replay, Result, Test, Live)
├── meteor-2026-11-04-replay.json                      # Transcribed SatDump pass fixture (7 samples, 135 CADUs)
├── requirements.txt                                   # Python dependency for live serial forwarding (pyserial)
├── sagapsat-velxio-result.png                         # Verified Velxio simulation circuit capture
├── station_bridge.py                                  # Read-only USB serial bridge for station-live.json
└── tests/
    └── test_station_bridge.py                         # Unit tests for packet encoding & freshness guards
```

---

## Provenance & Credits

- **Team Magalona (WNI Project)** — Meteor-M2-3 LRPT ground-station reception (`2026-11-04`) supporting the Sierra Madre atmospheric/rainfall acquisition workflow.
- **Circuit Starter Base** — OLED I²C wiring adapted from Velxio's [DFRobot Heart-Rate Monitor example](https://velxio.dev/example/dfr-heart-monitor).
- **Tooling Disclosure** — AI coding assistants helped prepare firmware, circuit documentation, and visual diagrams; replay transitions and serial telemetry packets were verified in [Velxio](https://velxio.dev/project/22e027de-fa9a-47af-8a02-b43dc329cc0c).

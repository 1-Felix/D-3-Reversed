# Hardware Setup Guide

Complete wiring and hardware setup for the D-3 SwanLink reverse engineering project.

## Components Required

### Essential

| Component                    | Quantity | Notes                              |
| ---------------------------- | -------- | ---------------------------------- |
| ESP32 DevKit V1              | 1        | Any ESP32 with GPIO16/17 available |
| HDMI Male Connector (19-pin) | 1        | For D-3 side port adapter          |
| 2.54mm Pin Headers           | 3+ pins  | For breadboard connection          |
| Jumper Wires                 | 3        | Male-to-male recommended           |
| Breadboard                   | 1        | Optional but helpful               |

### Optional

| Component           | Quantity | Notes                              |
| ------------------- | -------- | ---------------------------------- |
| Logic Level Shifter | 1        | If voltage mismatch issues occur   |
| LED + 220Ω Resistor | 1 each   | Status indicator                   |
| SPDT Switch         | 1        | Mode selection (for SwanLink Tool) |

## D-3 Side Port Overview

The D-3 V3 Japan Edition has a proprietary side port that was designed for WonderSwan connectivity. This port uses a connector that can be adapted using an HDMI male connector due to similar physical dimensions.

```
D-3 Side Port (looking into the port)
┌─────────────────────┐
│  ○   ○   ○   ○   ○  │  Row 1 (Top)
│   ○   ○   ○   ○   ○ │  Row 2 (Middle-Top)
│  ○   ○   ○   ○   ○  │  Row 3 (Middle-Bottom)
│   ○   ○   ○   ○     │  Row 4 (Bottom)
└─────────────────────┘
```

## HDMI Connector Pinout

Using HDMI male connector as adapter:

| HDMI Pin | Function      | Direction   | Color Code |
| -------- | ------------- | ----------- | ---------- |
| PIN 9    | Data (D-3 TX) | D-3 → ESP32 | Green      |
| PIN 13   | Data (D-3 RX) | ESP32 → D-3 | Yellow     |
| PIN 17   | Ground        | Common      | Black      |

### HDMI Pin Locations

```
HDMI Male Connector (front view, pins facing you)
┌───────────────────────────────────────┐
│  1   3   5   7   9   11  13  15  17  19│
│    2   4   6   8   10  12  14  16  18  │
└───────────────────────────────────────┘

Required pins: 9, 13, 17
```

## ESP32 Wiring Diagram

```
                    ESP32 DevKit
                 ┌───────────────┐
                 │               │
    HDMI PIN 9 ──┤ GPIO 17       │
                 │               │
   HDMI PIN 13 ──┤ GPIO 16       │
                 │               │
   HDMI PIN 17 ──┤ GND           │
                 │               │
      (USB) ─────┤ 5V / USB      │──── Power/Serial
                 │               │
                 └───────────────┘
```

### GPIO Configuration

| GPIO    | Mode   | Pull Resistor | Function               |
| ------- | ------ | ------------- | ---------------------- |
| GPIO 16 | INPUT  | PULLDOWN      | RX - Receive from D-3  |
| GPIO 17 | OUTPUT | None          | TX - Send to D-3       |
| GPIO 2  | OUTPUT | None          | Built-in LED (status)  |
| GPIO 15 | INPUT  | PULLUP        | Mode switch (optional) |

## Assembly Steps

### Step 1: Prepare HDMI Connector

1. Obtain an HDMI male connector (breakout boards work well)
2. Identify pins 9, 13, and 17
3. Solder wires or pin headers to these three pins

### Step 2: Connect to ESP32

1. **GPIO 17 → HDMI PIN 9** (D-3 transmits, ESP32 receives)
2. **GPIO 16 → HDMI PIN 13** (ESP32 transmits, D-3 receives)
3. **GND → HDMI PIN 17** (Common ground)

### Step 3: Optional Status LED

Connect an LED to GPIO 2 (built-in on most DevKits) to indicate:

- **OFF**: Waiting for signal
- **ON**: Communication active

### Step 4: Optional Mode Switch

For the SwanLink Tool firmware, add a switch:

1. Connect one terminal to **GPIO 15**
2. Connect other terminal to **GND**
3. Switch ON = D-Ark Battle Mode
4. Switch OFF = D-3 Jogress Mode

## Schematic

```
                                    ┌──────────────┐
                                    │   ESP32      │
                                    │              │
┌─────────┐                         │         3V3 ─┼──┐
│  D-3    │    HDMI                 │              │  │
│  Side   │   Adapter               │              │  │
│  Port   │                         │              │  │
│         │                         │              │  │
│    TX ──┼── PIN 9 ────────────────┼─ GPIO 17     │  │
│         │                         │              │  │
│    RX ──┼── PIN 13 ───────────────┼─ GPIO 16     │  │
│         │                         │              │  │
│   GND ──┼── PIN 17 ───────────────┼─ GND ────────┼──┴── Common GND
│         │                         │              │
└─────────┘                         │        USB ──┼──── To Computer
                                    │              │
                                    └──────────────┘
```

## Signal Characteristics

Based on research from DMComm and joushiikuta's project:

| Parameter         | Value  | Notes                 |
| ----------------- | ------ | --------------------- |
| Logic HIGH        | ~3.0V  | From D-3              |
| Logic LOW         | ~0V    |                       |
| Bit Duration      | 100 μs | 10 kHz effective rate |
| Idle State        | LOW    | Line pulled down      |
| Initial Pull-down | ~60ms  | Before transmission   |

## Troubleshooting

### No Signal Detected

- Verify all connections
- Check that D-3 is in SwanLink mode
- Ensure common ground connection
- Try swapping GPIO 16/17 connections

### Garbled Data

- Verify bit timing (100μs)
- Check for loose connections
- Reduce wire length if possible

### D-3 Not Responding

- Verify GPIO 16 is correctly outputting
- Check that packets are valid format
- Ensure proper timing between packets

## Safety Notes

⚠️ **Voltage Levels**: The ESP32 operates at 3.3V logic. The D-3 also uses ~3V signals, so they should be compatible. However, never connect 5V signals directly to ESP32 GPIO pins.

⚠️ **Static Discharge**: Handle the D-3 and ESP32 carefully to avoid ESD damage.

⚠️ **Backup Battery**: Consider the D-3's battery state - low battery may cause communication issues.

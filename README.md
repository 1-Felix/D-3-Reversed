# D-3 SwanLink Reverse Engineering

Reverse engineering the Digivice D-3 V3 Japan Edition's SwanLink protocol to enable jogress evolution, trading, and battling via ESP32.

![D-3 Digivice](https://img.shields.io/badge/Device-D--3%20V3%20Japan-blue)
![ESP32](https://img.shields.io/badge/Platform-ESP32-green)
![Status](https://img.shields.io/badge/Status-In%20Development-yellow)

## Overview

The **SwanLink** protocol was originally designed to enable communication between Bandai's Digimon V-Pets and WonderSwan handheld games. This project aims to:

- 📡 **Capture** signals from the D-3's side port
- 🔬 **Analyze** the protocol structure and timing
- 🔄 **Replicate** WonderSwan-side communication
- 🎮 **Enable** jogress, trade, and battle without original hardware

## Quick Start

### Hardware Requirements

| Component           | Description                          |
| ------------------- | ------------------------------------ |
| ESP32 DevKit        | Any variant with GPIO16/17 available |
| HDMI Male Connector | For D-3 side port connection         |
| Jumper Wires        | For connections                      |

### Wiring

```
ESP32           HDMI Connector (to D-3)
─────           ───────────────────────
GPIO 17   ───►  PIN 9  (TX from D-3)
GPIO 16   ◄───  PIN 13 (RX to D-3)
GND       ───►  PIN 17 (Ground)
```

### Getting Started

1. **Signal Capture Mode**

   ```bash
   # Upload the signal capture firmware
   cd firmware/signal_capture
   # Open in Arduino IDE and upload to ESP32
   ```

2. **Open Serial Monitor** at 115200 baud

3. **Trigger D-3 Communication** (e.g., initiate SwanLink on device)

4. **Analyze Output** using the Python tools

## Project Structure

```
D-3-Reversed/
├── README.md                 # This file
├── docs/
│   ├── hardware_setup.md     # Detailed wiring guide
│   ├── protocol_analysis.md  # Protocol documentation
│   └── known_packets.md      # Captured packet database
├── firmware/
│   ├── signal_capture/       # Signal capture/analysis firmware
│   └── swanlink_tool/        # Interactive communication tool
└── tools/
    └── packet_analyzer.py    # Python packet analysis tool
```

## Protocol Summary

| Parameter    | Value     |
| ------------ | --------- |
| Bit Duration | ~100 μs   |
| Packet Size  | 32 bits   |
| Bit Order    | LSB first |
| Baud Rate    | ~10 kHz   |

## Credits & References

- [joushiikuta/Digimon-SwanLink-Tool](https://github.com/joushiikuta/Digimon-SwanLink-Tool) - Original inspiration
- [DMComm Project](https://dmcomm.github.io/) - Digimon communication research by BladeSabre
- [0NL1NE Community](https://discord.gg/znkvcMV) - Digimon device hacking community

## License

This project is for educational and research purposes only. Digimon and related trademarks are property of Bandai/Toei Animation.

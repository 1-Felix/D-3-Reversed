# D-3 Digivice Communication Toolchain

ESP32-based toolchain for communicating with the Digimon D-3 V3 Japan Edition via both the side port (SwanLink/32-bit) and top prongs (DMComm 16-bit).

![D-3 Digivice](https://img.shields.io/badge/Device-D--3%20V3%20Japan-blue)
![ESP32](https://img.shields.io/badge/Platform-ESP32-green)
![DMComm 16-bit Status](https://img.shields.io/badge/DMComm%2016--bit-Working-brightgreen)
![SwanLink Status](https://img.shields.io/badge/SwanLink-In%20Progress-yellow)

## ✅ Current Status

| Connection Method              | Protocol | Status         | Verified Features |
| ------------------------------ | -------- | -------------- | ----------------- |
| **DMComm 16-bit (Top Prongs)** | 16-bit   | ✅ **Working** | Egg Injection     |
| **SwanLink (Side Port)**       | 32-bit   | 🔄 In Progress | Signal Capture    |

> **Note:** Battle and Trade via DMComm 16-bit are not yet tested.

## Quick Start (DMComm 16-bit - Recommended)

The DMComm 16-bit interface uses the two metal prongs on top of the D-3. Egg Injection is verified working.

### Hardware Requirements

| Component    | Description                        |
| ------------ | ---------------------------------- |
| ESP32 DevKit | Any variant (we use D25, D34, GND) |
| Resistors    | 4.7kΩ (x2) + 1kΩ (x1)              |
| Breadboard   | For circuit assembly               |
| Dupont Wires | Male-to-male for connections       |

### Wiring Diagram

```
ESP32 D25 ──[ 4.7kΩ ]──┬── D-3 Signal Prong
                       │
ESP32 D34 ─────────────┤
                       │
                 [ 5.7kΩ ]  (4.7k + 1k in series)
                       │
ESP32 GND ─────────────┴── D-3 Ground Prong
```

### Usage

1. Build the circuit (see [DMComm 16-bit Setup Guide](docs/dmcomm_16bit_setup_guide.md))
2. Upload the `acom_tool` firmware via PlatformIO
3. Open Serial Monitor at 115200 baud
4. D-3: Menu → Communication → Digimon → Trade → Empty Box
5. Send command: `V1-8C8F-C80F` (Hope Egg)

## Project Structure

```
D-3-Reversed/
├── README.md                            # This file
├── platformio.ini                       # PlatformIO project config
├── src/
│   ├── acom_tool/                       # ✅ DMComm 16-bit firmware (Working)
│   └── signal_capture/                  # SwanLink capture tool
├── docs/
│   ├── dmcomm_16bit_setup_guide.md      # DMComm 16-bit hardware setup
│   ├── dmcomm_16bit_learning_guide.md   # Technical deep-dive (educational)
│   ├── swanlink_hardware_setup.md       # SwanLink hardware setup
│   ├── protocol_analysis.md             # SwanLink protocol docs
│   └── known_packets.md                 # Captured packet database
├── dmcomm/                              # Original DMComm reference
└── tools/                               # Python analysis tools
```

## Documentation

- **[DMComm 16-bit Setup Guide](docs/dmcomm_16bit_setup_guide.md)** - Step-by-step hardware assembly
- **[DMComm 16-bit Learning Guide](docs/dmcomm_16bit_learning_guide.md)** - Technical explanation (physics, code)
- **[SwanLink Hardware Setup](docs/swanlink_hardware_setup.md)** - Side port wiring (32-bit)
- **[Protocol Analysis](docs/protocol_analysis.md)** - SwanLink protocol research

## Known DMComm Codes

| Code           | Effect                 |
| -------------- | ---------------------- |
| `V1-8C8F-C80F` | Hope Egg (Digimental)  |
| `V1-8C8F-C00F` | Miracle Egg (Magnamon) |
| `V2-C001-3001` | Battle (Generic V-Pet) |

## Credits & Acknowledgments

This project builds upon the excellent work of the Digimon device hacking community:

### BladeSabre / DMComm Project

The core 16-bit protocol implementation, timing logic, and electrical specifications are derived from the [DMComm Project](https://dmcomm.github.io/).

- **Repository:** [dmcomm/dmcomm-project](https://github.com/dmcomm/dmcomm-project)
- **License:** MIT
- **Contribution:** Protocol timing values, resistor network design, V/X/Y protocol documentation

### joushiikuta

Original SwanLink reverse engineering inspiration.

- **Repository:** [joushiikuta/Digimon-SwanLink-Tool](https://github.com/joushiikuta/Digimon-SwanLink-Tool)
- **Contribution:** Initial SwanLink packet captures and timing analysis

### 0NL1NE Discord Community

Testing support and research collaboration from the Digimon device hacking community.

- **Discord:** [0NL1NE](https://discord.gg/znkvcMV)

## License

This project is for educational and research purposes only.

The DMComm 16-bit implementation is based on DMComm (MIT License). SwanLink research is original work inspired by joushiikuta's project.

Digimon and related trademarks are property of Bandai/Toei Animation.

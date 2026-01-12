# Known Packets Database

A catalog of captured and documented SwanLink packets.

## Packet Format Reference

All packets are 32 bits, displayed as:

- **Binary**: Full 32-bit representation (MSB left, LSB right)
- **Hex**: 8-character hexadecimal
- **Description**: Known function or origin

---

## WonderSwan Response Packets

These are packets sent BY the WonderSwan (or our ESP32 emulator) TO the D-3/D-Ark.

### D-3 Jogress Evolution Packets

Source: Digimon Adventure 02: D1 Tamers (WonderSwan)

| #   | Binary                             | Hex          | Description     |
| --- | ---------------------------------- | ------------ | --------------- |
| 1   | `00000010101000000000000111100001` | `0x02A00781` | Jogress Reply 1 |
| 2   | `00101101111000000000000111100001` | `0x2DE00781` | Jogress Reply 2 |

**Effect**: Forces Adult/Perfect level Digimon to Jogress evolve to Ultimate level.

### D-Ark Battle Packets

Source: Digimon Tamers Battle Spirit (WonderSwan)

| #   | Binary                             | Hex          | Description    |
| --- | ---------------------------------- | ------------ | -------------- |
| 1   | `00001111001000000000000100000001` | `0x0F200401` | Battle Reply 1 |
| 2   | `00111110101000000000000111100001` | `0x3EA00781` | Battle Reply 2 |
| 3   | `00111101101000000000000110100001` | `0x3DA00681` | Battle Reply 3 |
| 4   | `00010111111000000000000111100001` | `0x17E00781` | Battle Reply 4 |

**Effect**: Simulates battle with Impmon character. Note: "Not 100% winning!" according to original documentation.

---

## D-3 Transmitted Packets

Packets sent BY the D-3 to the WonderSwan. These need to be captured!

| #   | Binary                             | Hex          | Description       | Status     |
| --- | ---------------------------------- | ------------ | ----------------- | ---------- |
| ?   | `????????????????????????????????` | `0x????????` | Initial handshake | TO CAPTURE |
| ?   | `????????????????????????????????` | `0x????????` | Digimon data 1    | TO CAPTURE |
| ?   | `????????????????????????????????` | `0x????????` | Digimon data 2    | TO CAPTURE |

---

## Packet Pattern Analysis

### Common Bit Patterns

Looking at the known packets, some patterns emerge:

#### Last 8 bits (Bits 0-7)

```
Jogress 1: ...00001 → 0x01 with bit 0 set
Jogress 2: ...00001 → 0x01 with bit 0 set
Battle 1:  ...00001 → 0x01 with bit 0 set
Battle 2:  ...00001 → 0x01 with bit 0 set
Battle 3:  ...00001 → 0x01 with bit 0 set
Battle 4:  ...00001 → 0x01 with bit 0 set
```

**Observation**: All packets end with `00001` - this might be a fixed header or device identifier.

#### Bits 8-15 Pattern

```
Jogress packets: 11110000 (0xF0 reversed = 0x0F)
Battle packets:  Various
```

#### Bits 16-23 (Middle section)

```
Jogress 1: 00000000 (0x00)
Jogress 2: 00000000 (0x00)
Battle 1:  00000001 (0x01)
Battle 2:  00000000 (0x00)
Battle 3:  00000000 (0x00)
Battle 4:  00000000 (0x00)
```

---

## Capture Log Template

Use this template when logging new packet captures:

```markdown
## Capture Session: [DATE]

### Device State

- D-3 Menu: [e.g., "SwanLink > Jogress"]
- Partner Digimon: [e.g., "Agumon", "V-mon"]
- Partner Level: [e.g., "Adult", "Perfect"]

### Captured Packets

| Direction | #   | Binary | Hex     | Notes |
| --------- | --- | ------ | ------- | ----- |
| D-3 → ESP | 1   | `...`  | `0x...` |       |
| ESP → D-3 | 1   | `...`  | `0x...` |       |
| D-3 → ESP | 2   | `...`  | `0x...` |       |
| ESP → D-3 | 2   | `...`  | `0x...` |       |

### Result

[What happened after the exchange]

### Raw Serial Log
```

[paste raw output here]

```

```

---

## Captured Sessions

### Session 001 - Initial Test

- **Date**: TBD
- **Device**: D-3 V3 Japan Edition
- **Result**: Pending

---

## Packet Comparison Tool

To compare packets, use the Python analyzer:

```bash
python tools/packet_analyzer.py --compare 0x02A00781 0x2DE00781
```

This will show bit-by-bit differences between packets.

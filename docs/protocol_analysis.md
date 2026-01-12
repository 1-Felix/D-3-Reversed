# SwanLink Protocol Analysis

Documentation of the SwanLink communication protocol used by the D-3 V3 Japan Edition.

> **Status**: Work in Progress - Updated as new findings are discovered

## Protocol Overview

The SwanLink protocol enables communication between Digimon V-Pets (D-3, D-Ark) and WonderSwan games. It uses a simple serial protocol with fixed-length packets.

## Signal Characteristics

### Physical Layer

| Parameter    | Value     | Description                             |
| ------------ | --------- | --------------------------------------- |
| Logic Levels | 0V / ~3V  | TTL-compatible                          |
| Bit Duration | 100 μs    | 10 kHz effective rate                   |
| Bit Order    | LSB first | Least significant bit transmitted first |
| Idle State   | LOW (0V)  | Line is held low when idle              |

### Timing Diagram

```
Single Bit Transmission (100μs total)
        ┌─────────────────────────────────────┐
        │                                     │
HIGH ───┘                                     └───

        │◄────── Bit HIGH duration ────────►│
                    (variable)

LOW  ───────────────┐                     ┌─────
                    │                     │
                    └─────────────────────┘

        │◄─────────── 100 μs ─────────────►│


Bit Encoding:
- Bit '1': Drive HIGH for the bit period
- Bit '0': Drive LOW for the bit period
```

## Packet Structure

### Basic Packet Format

Each packet is 32 bits (4 bytes), transmitted LSB first:

```
Bit Position:  31 30 29 28 27 26 25 24 23 22 21 20 19 18 17 16 15 14 13 12 11 10  9  8  7  6  5  4  3  2  1  0
               │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │  │
               └──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┴──┘
                           ?                    ?                    ?                    FLAGS/ID
```

### Hypothesized Field Breakdown

Based on pattern analysis of known packets:

| Bits  | Field          | Description                            |
| ----- | -------------- | -------------------------------------- |
| 0-7   | Header/ID      | Appears to identify packet type        |
| 8-15  | Data 1         | Unknown - possibly Digimon ID or stats |
| 16-23 | Data 2         | Unknown - possibly level or type       |
| 24-31 | Flags/Checksum | May contain validation data            |

> **Note**: This structure is hypothetical and needs verification through capture analysis.

## Communication Flow

### Initiation Sequence

1. D-3 pulls line LOW and waits (~60ms)
2. D-3 looks for response (line staying HIGH)
3. When partner is detected, D-3 begins transmission

```
Timeline:
─────────────────────────────────────────────────────────►
     │              │                │
     ▼              ▼                ▼
  [Pull LOW]   [Wait ~60ms]    [Begin TX]

D-3: ─────┐                    ┌──────────────
          │                    │  Packet 1
          └────────────────────┘
                    ▲
              Partner detected
```

### Jogress Communication (D-3)

Two packet pairs are exchanged:

```
D-3 (Device)              WonderSwan (Emulated)
     │                           │
     │──────── Packet 1 ────────►│
     │                           │
     │◄─────── Reply 1 ──────────│
     │                           │
     │──────── Packet 2 ────────►│
     │                           │
     │◄─────── Reply 2 ──────────│
     │                           │
  [Jogress Complete]             │
```

### Battle Communication (D-Ark)

Four packet pairs are exchanged:

```
D-Ark (Device)            WonderSwan (Emulated)
     │                           │
     │──────── Packet 1 ────────►│
     │◄─────── Reply 1 ──────────│
     │──────── Packet 2 ────────►│
     │◄─────── Reply 2 ──────────│
     │──────── Packet 3 ────────►│
     │◄─────── Reply 3 ──────────│
     │──────── Packet 4 ────────►│
     │◄─────── Reply 4 ──────────│
     │                           │
   [Battle Complete]             │
```

## Known Packets

### D-3 Jogress Packets (WonderSwan Response)

These are the packets that trigger jogress evolution:

```
Packet 1: 0b00000010101000000000000111100001
          Hex: 0x02A00781

Packet 2: 0b00101101111000000000000111100001
          Hex: 0x2DE00781
```

#### Binary Breakdown - Packet 1

```
Bits 31-24: 00000010 = 0x02
Bits 23-16: 10100000 = 0xA0
Bits 15-8:  00000001 = 0x01
Bits 7-0:   11100001 = 0xE1 (but transmitted LSB first: 10000111 = 0x87?)
```

### D-Ark Battle Packets (WonderSwan Response)

These packets simulate an Impmon from Digimon Tamers Battle Spirit:

```
Packet 1: 0b00001111001000000000000100000001
          Hex: 0x0F200401

Packet 2: 0b00111110101000000000000111100001
          Hex: 0x3EA00781

Packet 3: 0b00111101101000000000000110100001
          Hex: 0x3DA00681

Packet 4: 0b00010111111000000000000111100001
          Hex: 0x17E00781
```

## Timing Specifications

### Inter-Packet Timing

| Event                 | Duration | Notes                        |
| --------------------- | -------- | ---------------------------- |
| Initial pull-down     | ~60 ms   | Before first transmission    |
| Bit duration          | 100 μs   | Per bit                      |
| Packet duration       | 3.2 ms   | 32 bits × 100 μs             |
| Reply delay (Jogress) | ~10 ms   | Time to wait before replying |
| Reply delay (Battle)  | ~25 ms   | Time to wait before replying |
| Post-exchange delay   | ~1000 ms | Cooldown after communication |

## Capture Notes

### What to Capture

When analyzing new signals, record:

1. **Raw timing** - Exact HIGH/LOW durations
2. **Packet boundaries** - Start/end of each 32-bit sequence
3. **D-3 state** - What menu/action was active
4. **Result** - What happened after communication

### Capture Format

Use the signal_capture firmware to log in this format:

```
[TIMESTAMP] RAW: 10000111100000010000000010100000
[TIMESTAMP] HEX: 0x02A00781
[TIMESTAMP] Bits: 32, Duration: 3245us
```

## D-3 Battle Protocol Research (January 2026)

This section documents extensive testing performed to reverse engineer the D-3 SwanLink Battle protocol.

### Test Equipment

- **Device**: DOIT ESP32 DEVKIT V1
- **Target**: D-3 V3 Japan Edition (Battle mode)
- **Connection**: HDMI adapter to D-3 side port
- **Wiring**: GPIO 16 → HDMI PIN 13 (RX), GPIO 17 → HDMI PIN 9 (TX), GND → HDMI PIN 17

### D-3 Battle Signal Behavior

The D-3 Battle mode follows this sequence:

1. **Idle State**: Line idles HIGH (with `INPUT_PULLDOWN` on ESP32)
2. **Initiation**: D-3 pulls line LOW, then goes HIGH to start transmission
3. **Packet Exchange**: D-3 sends packets and waits for responses
4. **Validation**: D-3 validates received packets and shows result

```
D-3 Battle Mode Flow:

  LINE HIGH (idle)
       │
       ▼
  LINE LOW (D-3 initiates)
       │
       ▼
  LINE HIGH (transmission starts)
       │
  ┌────┴────┐
  │ D-3 TX  │ Packet 1 → ESP32
  └────┬────┘
       │
  Wait for response (10-50ms acceptable)
       │
  ┌────┴────┐
  │ ESP32   │ Response → D-3
  └────┬────┘
       │
  ┌────┴────┐
  │ D-3 TX  │ Packet 2 → ESP32 (if response valid-ish)
  └────┬────┘
       │
  Final validation → ERROR or Success
```

### Captured D-3 Packets

D-3 Battle sends packets like:

- `0x5F9E1`, `0xBF9E1`, `0x4FCF0`, `0x2FCF0` (varies due to sampling alignment)
- Second packet: `0x9FF` (consistent)

> **Note**: The captured values vary slightly due to bit alignment issues in sampling. The actual packets are consistent but our capture isn't perfectly synchronized.

### Test Results Summary

| Test    | Packets Sent             | Delay | Result  | Meaning                  |
| ------- | ------------------------ | ----- | ------- | ------------------------ |
| JOGTEST | Jogress (2 pkts)         | 10ms  | ERROR   | Structure OK, data wrong |
| BATTEST | Battle (4 pkts)          | 25ms  | ERROR   | Structure OK, data wrong |
| SCAN1   | 1 jogress pkt            | 10ms  | ERROR   | Single pkt recognized    |
| SCAN2   | 2 jogress pkts           | 0ms   | Timeout | Too fast, not recognized |
| SCAN3   | Inverted jogress         | 10ms  | Timeout | Wrong structure          |
| SCAN4   | All zeros                | 10ms  | Timeout | Wrong structure          |
| SCAN5   | All ones                 | 10ms  | Timeout | Wrong structure          |
| SCAN6   | Jogress                  | 50ms  | ERROR   | Timing flexible          |
| SCAN7   | Battle (2 pkts)          | 10ms  | ERROR   | Structure OK             |
| SCAN8   | Mixed pkts               | 10ms  | ERROR   | Structure OK             |
| RESP    | XOR-computed             | 10ms  | Timeout | Lost structure           |
| RESP2   | Hybrid (D-3 + structure) | 10ms  | ERROR   | Structure OK             |
| MIRROR  | Echo D-3                 | -     | Timeout | Not valid response       |

### Key Findings

#### What We Learned

1. **Timing Requirements**:

   - 10-50ms delay between packets works
   - 0ms delay causes timeout (too fast)
   - 100μs per bit is correct

2. **Packet Structure Requirements**:

   - Packets must match certain patterns to be "recognized"
   - Jogress/Battle packets ending in `0x01E1`, `0x0781`, etc. are recognized
   - All zeros, all ones, and inverted packets are NOT recognized

3. **Validation**:
   - D-3 recognizes packet structure → continues exchange → ERROR
   - D-3 doesn't recognize structure → Timeout (stays on CONNECTING)
   - Echo of own packet → Not valid, Timeout

#### What Remains Unknown

- [ ] Exact D-3 Battle packet values (different from D-Ark Battle)
- [ ] Challenge-response algorithm (if any)
- [ ] Checksum/validation mechanism
- [ ] Whether D-3 Battle mode works like Jogress (2 packets) or D-Ark Battle (4 packets)

### Conclusions

The D-3 SwanLink Battle protocol is **undocumented** and differs from:

- D-3 Jogress (which joushiikuta has working)
- D-Ark Battle (which uses different packet values)

The physical layer and timing are correct. The issue is finding the correct **packet data values** for D-3 Battle mode.

### Recommendations for Future Research

1. **Capture D-3 to D-3**: Use two D-3s to capture actual Battle traffic
2. **ROM Analysis**: Examine D-3 firmware for packet validation logic
3. **Community Outreach**: Ask in Digimon reverse engineering communities
4. **Systematic Testing**: Try more packet value combinations with the SCAN framework

## References

- [DMComm Electrical Documentation](https://dmcomm.github.io/electrical/)
- [joushiikuta's SwanLink Tool](https://github.com/joushiikuta/Digimon-SwanLink-Tool)
- Original WonderSwan game disassembly (if available)

# D-3 SwanLink Reverse Engineering Tools

Python tools for analyzing SwanLink protocol data.

## Requirements

- Python 3.7+
- No external dependencies (uses standard library only)

## Usage

### Packet Analyzer

```bash
# Show help
python packet_analyzer.py --help

# Analyze a single packet
python packet_analyzer.py --analyze 0x02A00781

# Compare multiple packets
python packet_analyzer.py --compare 0x02A00781 0x2DE00781 0x0F200401

# Parse serial log and extract packets
python packet_analyzer.py --parse-log ../captures/session1.txt

# Show all known packets
python packet_analyzer.py --known

# Generate timing diagram
python packet_analyzer.py --analyze 0x02A00781 --timing
```

## Output Examples

### Packet Analysis

```
╔══════════════════════════════════════════════════════════════╗
║                    PACKET ANALYSIS                           ║
╠══════════════════════════════════════════════════════════════╣
║ Hex:       0x02A00781                                        ║
║ Binary:    00000010 10100000 00000111 10000001               ║
║ Decimal:   44498817                                          ║
╠══════════════════════════════════════════════════════════════╣
║ Byte Breakdown (LSB first, as transmitted):                  ║
║   Byte 0: 0x81 = 10000001 = 129                              ║
║   Byte 1: 0x07 = 00000111 =   7                              ║
║   Byte 2: 0xA0 = 10100000 = 160                              ║
║   Byte 3: 0x02 = 00000010 =   2                              ║
╚══════════════════════════════════════════════════════════════╝
```

### Packet Comparison

```
╔══════════════════════════════════════════════════════════════╗
║                   PACKET COMPARISON                          ║
╠══════════════════════════════════════════════════════════════╣
║ Packet 1: 0x02A00781                                         ║
║ Packet 2: 0x2DE00781                                         ║
╠══════════════════════════════════════════════════════════════╣
║ Bit-by-bit Differences (0 = same, 1 = different):            ║
║ P1 vs P2:  00101111 01000000 00000000 00000000  (6 bits)     ║
╚══════════════════════════════════════════════════════════════╝
```

## Adding New Tools

Additional tools can be added to this directory. Follow the pattern of `packet_analyzer.py` for consistency.

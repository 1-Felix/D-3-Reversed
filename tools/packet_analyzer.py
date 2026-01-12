#!/usr/bin/env python3
"""
D-3 SwanLink Packet Analyzer

Tool for analyzing captured SwanLink packets from the D-3/D-Ark devices.
Helps identify patterns, compare packets, and visualize protocol data.

Usage:
    python packet_analyzer.py --help
    python packet_analyzer.py --compare 0x02A00781 0x2DE00781
    python packet_analyzer.py --analyze 0x02A00781
    python packet_analyzer.py --parse-log serial_output.txt
"""

import argparse
import sys
import re
from dataclasses import dataclass
from typing import List, Optional, Tuple


@dataclass
class Packet:
    """Represents a 32-bit SwanLink packet"""
    value: int
    timestamp: Optional[float] = None
    direction: str = "unknown"  # "tx", "rx", or "unknown"
    
    @classmethod
    def from_hex(cls, hex_str: str) -> 'Packet':
        """Create packet from hex string (e.g., '0x02A00781' or '02A00781')"""
        hex_str = hex_str.strip().lower()
        if hex_str.startswith('0x'):
            hex_str = hex_str[2:]
        return cls(value=int(hex_str, 16))
    
    @classmethod
    def from_binary(cls, bin_str: str) -> 'Packet':
        """Create packet from binary string"""
        bin_str = bin_str.replace(' ', '').replace('0b', '')
        return cls(value=int(bin_str, 2))
    
    def to_hex(self) -> str:
        """Return hex representation"""
        return f"0x{self.value:08X}"
    
    def to_binary(self, grouped: bool = True) -> str:
        """Return binary representation, optionally grouped by byte"""
        binary = f"{self.value:032b}"
        if grouped:
            return ' '.join([binary[i:i+8] for i in range(0, 32, 8)])
        return binary
    
    def get_bytes(self) -> List[int]:
        """Return list of bytes (LSB first, as transmitted)"""
        return [(self.value >> (i * 8)) & 0xFF for i in range(4)]
    
    def get_bit(self, position: int) -> int:
        """Get bit at position (0-31)"""
        return (self.value >> position) & 1


def print_packet_analysis(packet: Packet) -> None:
    """Print detailed analysis of a single packet"""
    print()
    print("+================================================================+")
    print("|                    PACKET ANALYSIS                             |")
    print("+================================================================+")
    print(f"| Hex:       {packet.to_hex():<53}|")
    print(f"| Binary:    {packet.to_binary():<53}|")
    print(f"| Decimal:   {packet.value:<53}|")
    print("+----------------------------------------------------------------+")
    print("| Byte Breakdown (LSB first, as transmitted):                    |")
    
    bytes_list = packet.get_bytes()
    for i, byte in enumerate(bytes_list):
        print(f"|   Byte {i}: 0x{byte:02X} = {byte:08b} = {byte:3d}                               |")
    
    print("+----------------------------------------------------------------+")
    print("| Bit Analysis:                                                  |")
    
    # Analyze common patterns
    lower_byte = packet.value & 0xFF
    print(f"|   Bits 0-7:   0x{lower_byte:02X} = {lower_byte:08b}  (possible header)             |")
    
    mid_byte1 = (packet.value >> 8) & 0xFF
    print(f"|   Bits 8-15:  0x{mid_byte1:02X} = {mid_byte1:08b}  (data field 1)               |")
    
    mid_byte2 = (packet.value >> 16) & 0xFF
    print(f"|   Bits 16-23: 0x{mid_byte2:02X} = {mid_byte2:08b}  (data field 2)               |")
    
    high_byte = (packet.value >> 24) & 0xFF
    print(f"|   Bits 24-31: 0x{high_byte:02X} = {high_byte:08b}  (flags/checksum)             |")
    
    print("+================================================================+")
    print()


def compare_packets(packets: List[Packet]) -> None:
    """Compare multiple packets and highlight differences"""
    if len(packets) < 2:
        print("Need at least 2 packets to compare")
        return
    
    print()
    print("+================================================================+")
    print("|                   PACKET COMPARISON                            |")
    print("+================================================================+")
    
    # Print all packets
    for i, pkt in enumerate(packets):
        print(f"| Packet {i+1}: {pkt.to_hex()}  {pkt.to_binary()[:35]}... |")
    
    print("+----------------------------------------------------------------+")
    print("| Bit-by-bit Differences (0 = same, 1 = different):              |")
    
    # Calculate XOR to find differences
    base = packets[0].value
    for i, pkt in enumerate(packets[1:], 2):
        diff = base ^ pkt.value
        diff_binary = f"{diff:032b}"
        diff_count = bin(diff).count('1')
        
        grouped_diff = ' '.join([diff_binary[j:j+8] for j in range(0, 32, 8)])
        print(f"| P1 vs P{i}:  {grouped_diff}  ({diff_count:2d} bits)     |")
    
    print("+----------------------------------------------------------------+")
    print("| Common Bits (same across all packets):                         |")
    
    # Find bits that are the same in all packets
    all_same = 0xFFFFFFFF
    all_ones = packets[0].value
    all_zeros = ~packets[0].value & 0xFFFFFFFF
    
    for pkt in packets[1:]:
        all_ones &= pkt.value
        all_zeros &= ~pkt.value & 0xFFFFFFFF
    
    common_mask = all_ones | all_zeros
    common_binary = ''.join(['1' if (common_mask >> (31-i)) & 1 else '.' for i in range(32)])
    grouped_common = ' '.join([common_binary[j:j+8] for j in range(0, 32, 8)])
    
    print(f"| Stable:    {grouped_common}                         |")
    print(f"|            (1 = always same, . = varies)                       |")
    
    print("+================================================================+")
    print()


def parse_serial_log(log_content: str) -> List[Packet]:
    """Parse serial output from the ESP32 to extract packets"""
    packets = []
    
    # Look for patterns like "[RX] 0x02A00781" or "Hex: 0x02A00781"
    hex_pattern = r'\[(?:RX|TX)\]\s*0x([A-Fa-f0-9]{8})|Hex:\s*0x([A-Fa-f0-9]{8})'
    
    for match in re.finditer(hex_pattern, log_content):
        hex_str = match.group(1) or match.group(2)
        direction = "rx" if "[RX]" in match.group(0) else "tx" if "[TX]" in match.group(0) else "unknown"
        pkt = Packet.from_hex(hex_str)
        pkt.direction = direction
        packets.append(pkt)
    
    # Also look for binary patterns
    bin_pattern = r'Binary:\s*([01]{8}\s*[01]{8}\s*[01]{8}\s*[01]{8})'
    
    for match in re.finditer(bin_pattern, log_content):
        bin_str = match.group(1)
        pkt = Packet.from_binary(bin_str)
        packets.append(pkt)
    
    return packets


def print_known_packets() -> None:
    """Print all known packets from joushiikuta's research"""
    print()
    print("+================================================================+")
    print("|                   KNOWN SWANLINK PACKETS                       |")
    print("+================================================================+")
    print("| D-3 Jogress Evolution (WonderSwan D1 Tamers response):         |")
    print("+----------------------------------------------------------------+")
    
    jogress = [
        Packet.from_hex("0x02A00781"),
        Packet.from_hex("0x2DE00781"),
    ]
    
    for i, pkt in enumerate(jogress):
        print(f"|   Packet {i+1}: {pkt.to_hex()}  {pkt.to_binary()[:35]} |")
    
    print("+================================================================+")
    print("| D-Ark Battle (WonderSwan Battle Spirit - Impmon response):     |")
    print("+----------------------------------------------------------------+")
    
    battle = [
        Packet.from_hex("0x0F200401"),
        Packet.from_hex("0x3EA00781"),
        Packet.from_hex("0x3DA00681"),
        Packet.from_hex("0x17E00781"),
    ]
    
    for i, pkt in enumerate(battle):
        print(f"|   Packet {i+1}: {pkt.to_hex()}  {pkt.to_binary()[:35]} |")
    
    print("+================================================================+")
    print()


def generate_timing_diagram(packets: List[Packet], bit_width: int = 1) -> None:
    """Generate ASCII timing diagram for packets"""
    print()
    print("+================================================================+")
    print("|                    TIMING DIAGRAM                              |")
    print("+================================================================+")
    
    for i, pkt in enumerate(packets):
        print(f"\nPacket {i+1}: {pkt.to_hex()}")
        print(f"Direction: {pkt.direction}")
        print()
        
        # Create waveform
        high_char = "#"
        low_char = "_"
        
        waveform = ""
        for bit_pos in range(32):
            bit = pkt.get_bit(bit_pos)
            waveform += (high_char if bit else low_char) * bit_width
        
        print(f"     +{'-' * (32 * bit_width)}+")
        print(f" SIG |{waveform}|")
        print(f"     +{'-' * (32 * bit_width)}+")
        
        # Print bit numbers
        print("     ", end="")
        for j in range(32):
            if j % 8 == 0:
                print(f"{j:>{bit_width}}", end="")
            else:
                print(" " * bit_width, end="")
        print()


def main():
    parser = argparse.ArgumentParser(
        description="D-3 SwanLink Packet Analyzer",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
Examples:
  Analyze a single packet:
    python packet_analyzer.py --analyze 0x02A00781

  Compare multiple packets:
    python packet_analyzer.py --compare 0x02A00781 0x2DE00781

  Parse serial log file:
    python packet_analyzer.py --parse-log capture.txt

  Show known packets:
    python packet_analyzer.py --known
        """
    )
    
    parser.add_argument('--analyze', '-a', type=str, 
                        help='Analyze a single packet (hex or binary)')
    parser.add_argument('--compare', '-c', nargs='+', type=str,
                        help='Compare multiple packets')
    parser.add_argument('--parse-log', '-p', type=str,
                        help='Parse serial log file and extract packets')
    parser.add_argument('--known', '-k', action='store_true',
                        help='Show all known SwanLink packets')
    parser.add_argument('--timing', '-t', action='store_true',
                        help='Generate timing diagram for packets')
    
    args = parser.parse_args()
    
    if len(sys.argv) == 1:
        parser.print_help()
        return
    
    if args.known:
        print_known_packets()
    
    if args.analyze:
        pkt = Packet.from_hex(args.analyze)
        print_packet_analysis(pkt)
        if args.timing:
            generate_timing_diagram([pkt])
    
    if args.compare:
        packets = [Packet.from_hex(h) for h in args.compare]
        compare_packets(packets)
        if args.timing:
            generate_timing_diagram(packets)
    
    if args.parse_log:
        try:
            with open(args.parse_log, 'r') as f:
                log_content = f.read()
        except FileNotFoundError:
            print(f"Error: File '{args.parse_log}' not found")
            return
        
        packets = parse_serial_log(log_content)
        print(f"\nFound {len(packets)} packets in log file:\n")
        
        for i, pkt in enumerate(packets):
            print(f"  [{i+1}] {pkt.direction.upper():>2}: {pkt.to_hex()}")
        
        if len(packets) >= 2:
            print("\nRunning comparison...")
            compare_packets(packets)
        elif len(packets) == 1:
            print("\nAnalyzing single packet...")
            print_packet_analysis(packets[0])


if __name__ == "__main__":
    main()

/*
 * D-3 SwanLink Signal Capture
 * 
 * Captures and analyzes signals from the D-3 Digivice side port.
 * Use this to reverse engineer the communication protocol.
 * 
 * Hardware Setup:
 *   GPIO 16 (RX) ← HDMI PIN 13 (from D-3)
 *   GPIO 17 (TX) → HDMI PIN 9  (to D-3)
 *   GND         ↔ HDMI PIN 17
 * 
 * Author: D-3 Reversed Project
 * Based on: joushiikuta/Digimon-SwanLink-Tool
 */

#include <Arduino.h>

// Pin Definitions
#define RX_PIN GPIO_NUM_16      // Receive from D-3
#define TX_PIN GPIO_NUM_17      // Transmit to D-3
#define LED_PIN GPIO_NUM_2      // Built-in LED for status

// Protocol Constants
#define BIT_DURATION_US 100     // Duration per bit in microseconds
#define PACKET_BITS 32          // Bits per packet
#define MAX_PACKETS 10          // Maximum packets to capture per session
#define TIMEOUT_MS 5000         // Timeout for waiting on signal

// Capture Buffer
struct CapturedPacket {
  unsigned long data;
  unsigned long timestamp;
  unsigned long bitDurations[PACKET_BITS];
  bool valid;
};

CapturedPacket capturedPackets[MAX_PACKETS];
int packetCount = 0;

// Timing measurement
unsigned long lastEdgeTime = 0;

// Operating mode
enum CaptureMode {
  MODE_PASSIVE,      // Only capture, don't respond
  MODE_ECHO,         // Echo back received packets
  MODE_JOGRESS,      // Respond with jogress packets
  MODE_BATTLE        // Respond with battle packets
};

CaptureMode currentMode = MODE_PASSIVE;

// Known response packets (from joushiikuta's research)
unsigned long jogress_packets[2] = {
  0b00000010101000000000000111100001,
  0b00101101111000000000000111100001
};

unsigned long battle_packets[4] = {
  0b00001111001000000000000100000001,
  0b00111110101000000000000111100001,
  0b00111101101000000000000110100001,
  0b00010111111000000000000111100001
};

//=============================================================================
// UTILITY FUNCTIONS
//=============================================================================

void printBinary32(unsigned long value) {
  for (int i = 31; i >= 0; i--) {
    Serial.print((value >> i) & 1);
    if (i % 8 == 0 && i > 0) Serial.print(" ");
  }
}

void printPacketInfo(CapturedPacket &pkt, int index) {
  Serial.println();
  Serial.print("═══════════════ PACKET ");
  Serial.print(index + 1);
  Serial.println(" ═══════════════");
  
  Serial.print("Timestamp: ");
  Serial.print(pkt.timestamp);
  Serial.println(" ms");
  
  Serial.print("Binary:    ");
  printBinary32(pkt.data);
  Serial.println();
  
  Serial.print("Hex:       0x");
  if (pkt.data < 0x10000000) Serial.print("0");
  if (pkt.data < 0x1000000) Serial.print("0");
  if (pkt.data < 0x100000) Serial.print("0");
  if (pkt.data < 0x10000) Serial.print("0");
  if (pkt.data < 0x1000) Serial.print("0");
  if (pkt.data < 0x100) Serial.print("0");
  if (pkt.data < 0x10) Serial.print("0");
  Serial.println(pkt.data, HEX);
  
  // Print individual bytes
  Serial.print("Bytes:     [");
  for (int i = 0; i < 4; i++) {
    byte b = (pkt.data >> (i * 8)) & 0xFF;
    if (b < 0x10) Serial.print("0");
    Serial.print(b, HEX);
    if (i < 3) Serial.print(" ");
  }
  Serial.println("] (LSB first)");
  
  Serial.println("════════════════════════════════════════");
}

//=============================================================================
// SIGNAL CAPTURE FUNCTIONS
//=============================================================================

/**
 * Wait for the line to go LOW (D-3 initiating communication)
 */
bool waitForInitiation(unsigned long timeout_ms) {
  unsigned long start = millis();
  
  // Wait for line to go LOW
  while (digitalRead(RX_PIN) == HIGH) {
    if (millis() - start > timeout_ms) {
      return false;
    }
  }
  
  Serial.println("[SIGNAL] Line went LOW - D-3 initiating...");
  
  // Wait for line to go HIGH (transmission starting)
  start = millis();
  while (digitalRead(RX_PIN) == LOW) {
    if (millis() - start > timeout_ms) {
      Serial.println("[TIMEOUT] D-3 never started transmitting");
      return false;
    }
  }
  
  Serial.println("[SIGNAL] Transmission starting!");
  return true;
}

/**
 * Capture a single bit with timing measurement
 */
int captureBit(unsigned long &duration) {
  unsigned long start = micros();
  int state = digitalRead(RX_PIN);
  
  // Wait for state change or timeout
  while (digitalRead(RX_PIN) == state) {
    if (micros() - start > BIT_DURATION_US * 2) {
      break;
    }
  }
  
  duration = micros() - start;
  return state;
}

/**
 * Capture a 32-bit packet
 */
bool capturePacket(CapturedPacket &pkt) {
  pkt.data = 0;
  pkt.timestamp = millis();
  pkt.valid = false;
  
  unsigned long totalStart = micros();
  
  for (int i = 0; i < PACKET_BITS; i++) {
    // Sample at the middle of each bit period
    delayMicroseconds(BIT_DURATION_US / 2);
    
    int bit = digitalRead(RX_PIN);
    pkt.data |= ((unsigned long)bit << i);  // LSB first
    
    // Wait for remainder of bit period
    delayMicroseconds(BIT_DURATION_US / 2);
    
    // Store approximate timing
    pkt.bitDurations[i] = BIT_DURATION_US;
  }
  
  unsigned long totalDuration = micros() - totalStart;
  
  Serial.print("[CAPTURE] Got ");
  Serial.print(PACKET_BITS);
  Serial.print(" bits in ");
  Serial.print(totalDuration);
  Serial.println(" us");
  
  pkt.valid = true;
  return true;
}

/**
 * Capture a raw packet with edge detection
 * More accurate timing capture for analysis
 */
bool capturePacketRaw(CapturedPacket &pkt) {
  pkt.data = 0;
  pkt.timestamp = millis();
  pkt.valid = false;
  
  unsigned long bitStart = micros();
  unsigned long lastSample = bitStart;
  int bitIndex = 0;
  int lastState = digitalRead(RX_PIN);
  
  // Capture based on edge detection
  while (bitIndex < PACKET_BITS) {
    unsigned long now = micros();
    int currentState = digitalRead(RX_PIN);
    
    // Detect edge
    if (currentState != lastState) {
      unsigned long duration = now - bitStart;
      
      // Calculate how many bits this duration represents
      int numBits = (duration + BIT_DURATION_US / 2) / BIT_DURATION_US;
      
      for (int i = 0; i < numBits && bitIndex < PACKET_BITS; i++) {
        pkt.data |= ((unsigned long)lastState << bitIndex);
        pkt.bitDurations[bitIndex] = BIT_DURATION_US;
        bitIndex++;
      }
      
      lastState = currentState;
      bitStart = now;
    }
    
    // Timeout check
    if (now - bitStart > BIT_DURATION_US * 4) {
      // No edge for too long, assume we're done or error
      break;
    }
    
    lastSample = now;
  }
  
  pkt.valid = (bitIndex >= PACKET_BITS);
  return pkt.valid;
}

//=============================================================================
// SIGNAL TRANSMISSION FUNCTIONS
//=============================================================================

/**
 * Send a single packet
 */
void sendPacket(unsigned long packet) {
  Serial.print("[TX] Sending: 0x");
  Serial.println(packet, HEX);
  
  for (int i = 0; i < PACKET_BITS; i++) {
    digitalWrite(TX_PIN, (packet & (1UL << i)) ? HIGH : LOW);
    delayMicroseconds(BIT_DURATION_US);
  }
  digitalWrite(TX_PIN, LOW);  // Return to idle
}

//=============================================================================
// SERIAL COMMAND INTERFACE
//=============================================================================

void processSerialCommand() {
  if (!Serial.available()) return;
  
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  cmd.toUpperCase();
  
  if (cmd == "HELP" || cmd == "?") {
    Serial.println();
    Serial.println("╔══════════════════════════════════════════╗");
    Serial.println("║   D-3 SwanLink Signal Capture - Help     ║");
    Serial.println("╠══════════════════════════════════════════╣");
    Serial.println("║ MODE PASSIVE  - Capture only (default)   ║");
    Serial.println("║ MODE ECHO     - Echo back packets        ║");
    Serial.println("║ MODE JOGRESS  - Respond for jogress      ║");
    Serial.println("║ MODE BATTLE   - Respond for battle       ║");
    Serial.println("║                                          ║");
    Serial.println("║ SEND <hex>    - Send raw packet          ║");
    Serial.println("║ JOGRESS       - Send jogress sequence    ║");
    Serial.println("║ BATTLE        - Send battle sequence     ║");
    Serial.println("║                                          ║");
    Serial.println("║ CLEAR         - Clear captured packets   ║");
    Serial.println("║ SHOW          - Show captured packets    ║");
    Serial.println("║ STATUS        - Show current status      ║");
    Serial.println("╚══════════════════════════════════════════╝");
    Serial.println();
  }
  else if (cmd == "MODE PASSIVE") {
    currentMode = MODE_PASSIVE;
    Serial.println("[MODE] Switched to PASSIVE (capture only)");
  }
  else if (cmd == "MODE ECHO") {
    currentMode = MODE_ECHO;
    Serial.println("[MODE] Switched to ECHO (mirror packets)");
  }
  else if (cmd == "MODE JOGRESS") {
    currentMode = MODE_JOGRESS;
    Serial.println("[MODE] Switched to JOGRESS (auto-respond)");
  }
  else if (cmd == "MODE BATTLE") {
    currentMode = MODE_BATTLE;
    Serial.println("[MODE] Switched to BATTLE (auto-respond)");
  }
  else if (cmd.startsWith("SEND ")) {
    String hexStr = cmd.substring(5);
    hexStr.trim();
    unsigned long packet = strtoul(hexStr.c_str(), NULL, 16);
    Serial.print("[MANUAL] Sending packet: 0x");
    Serial.println(packet, HEX);
    sendPacket(packet);
  }
  else if (cmd == "JOGRESS") {
    Serial.println("[MANUAL] Sending jogress sequence...");
    for (int i = 0; i < 2; i++) {
      delay(10);  // Inter-packet delay
      sendPacket(jogress_packets[i]);
    }
    Serial.println("[MANUAL] Jogress sequence complete");
  }
  else if (cmd == "BATTLE") {
    Serial.println("[MANUAL] Sending battle sequence...");
    for (int i = 0; i < 4; i++) {
      delay(25);  // Inter-packet delay
      sendPacket(battle_packets[i]);
    }
    Serial.println("[MANUAL] Battle sequence complete");
  }
  else if (cmd == "CLEAR") {
    packetCount = 0;
    Serial.println("[CAPTURE] Cleared all captured packets");
  }
  else if (cmd == "SHOW") {
    Serial.println();
    Serial.print("[CAPTURE] Showing ");
    Serial.print(packetCount);
    Serial.println(" captured packets:");
    for (int i = 0; i < packetCount; i++) {
      printPacketInfo(capturedPackets[i], i);
    }
  }
  else if (cmd == "STATUS") {
    Serial.println();
    Serial.println("[STATUS] ──────────────────────────");
    Serial.print("  Mode: ");
    switch (currentMode) {
      case MODE_PASSIVE: Serial.println("PASSIVE"); break;
      case MODE_ECHO: Serial.println("ECHO"); break;
      case MODE_JOGRESS: Serial.println("JOGRESS"); break;
      case MODE_BATTLE: Serial.println("BATTLE"); break;
    }
    Serial.print("  Captured packets: ");
    Serial.println(packetCount);
    Serial.print("  RX Pin state: ");
    Serial.println(digitalRead(RX_PIN) ? "HIGH" : "LOW");
    Serial.println("───────────────────────────────────");
  }
  else if (cmd.length() > 0) {
    Serial.print("[ERROR] Unknown command: ");
    Serial.println(cmd);
    Serial.println("  Type HELP for available commands");
  }
}

//=============================================================================
// MAIN CAPTURE LOOP
//=============================================================================

void captureSession() {
  digitalWrite(LED_PIN, HIGH);
  Serial.println();
  Serial.println("╔══════════════════════════════════════════╗");
  Serial.println("║       CAPTURE SESSION STARTED            ║");
  Serial.println("╚══════════════════════════════════════════╝");
  
  // Determine expected packets based on mode
  int expectedPackets = 2;  // Default for jogress
  if (currentMode == MODE_BATTLE) {
    expectedPackets = 4;
  }
  
  // Capture packets
  for (int i = 0; i < expectedPackets && packetCount < MAX_PACKETS; i++) {
    if (capturePacket(capturedPackets[packetCount])) {
      printPacketInfo(capturedPackets[packetCount], packetCount);
      packetCount++;
      
      // Auto-respond based on mode
      switch (currentMode) {
        case MODE_ECHO:
          delay(10);
          sendPacket(capturedPackets[packetCount - 1].data);
          break;
          
        case MODE_JOGRESS:
          if (i < 2) {
            delay(10);
            sendPacket(jogress_packets[i]);
          }
          break;
          
        case MODE_BATTLE:
          if (i < 4) {
            delay(25);
            sendPacket(battle_packets[i]);
          }
          break;
          
        default:
          break;
      }
    }
  }
  
  Serial.println();
  Serial.println("╔══════════════════════════════════════════╗");
  Serial.println("║       CAPTURE SESSION COMPLETE           ║");
  Serial.println("╚══════════════════════════════════════════╝");
  
  delay(1000);
  digitalWrite(LED_PIN, LOW);
}

//=============================================================================
// SETUP AND LOOP
//=============================================================================

void setup() {
  Serial.begin(115200);
  
  pinMode(RX_PIN, INPUT_PULLDOWN);
  pinMode(TX_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  
  digitalWrite(TX_PIN, LOW);
  digitalWrite(LED_PIN, LOW);
  
  delay(1000);
  
  Serial.println();
  Serial.println("╔══════════════════════════════════════════╗");
  Serial.println("║   D-3 SwanLink Signal Capture v1.0       ║");
  Serial.println("║   Ready to capture signals!              ║");
  Serial.println("╠══════════════════════════════════════════╣");
  Serial.println("║   Type HELP for available commands       ║");
  Serial.println("║   Waiting for D-3 signal...              ║");
  Serial.println("╚══════════════════════════════════════════╝");
  Serial.println();
}

void loop() {
  // Process any serial commands
  processSerialCommand();
  
  // Check for incoming signal (line goes LOW then HIGH)
  if (digitalRead(RX_PIN) == LOW) {
    unsigned long lowStart = millis();
    
    // Wait to confirm it's not noise
    delay(10);
    
    if (digitalRead(RX_PIN) == LOW) {
      Serial.println("[DETECT] Signal detected! Waiting for transmission...");
      
      // Wait for HIGH (transmission start)
      while (digitalRead(RX_PIN) == LOW) {
        if (millis() - lowStart > 1000) {
          Serial.println("[TIMEOUT] Line stayed LOW too long");
          return;
        }
      }
      
      // Start capture session
      captureSession();
    }
  }
  
  delay(1);  // Small delay to prevent tight loop
}

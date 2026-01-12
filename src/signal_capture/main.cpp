/*
 * D-3 SwanLink Signal Capture
 *
 * Captures and analyzes signals from the D-3 Digivice side port.
 * Use this to reverse engineer the communication protocol.
 *
 * Hardware Setup:
 *   GPIO 16 (RX) <- HDMI PIN 13 (from D-3)
 *   GPIO 17 (TX) -> HDMI PIN 9  (to D-3)
 *   GND         <-> HDMI PIN 17
 *
 * Author: D-3 Reversed Project
 * Based on: joushiikuta/Digimon-SwanLink-Tool
 */

#include <Arduino.h>

// Pin Definitions - Matches joushiikuta original!
// Your wiring: GPIO 16 -> HDMI PIN 13, GPIO 17 -> HDMI PIN 9
// joushiikuta: GPIO 16 = RX (HDMI 13), GPIO 17 = TX (HDMI 9)
#define RX_PIN GPIO_NUM_16      // Receive from D-3 (HDMI PIN 13)
#define TX_PIN GPIO_NUM_17      // Transmit to D-3 (HDMI PIN 9)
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

// Auto-detection control
bool autoDetectEnabled = false;  // Start with auto-detect OFF
int lastRxState = LOW;           // Track last pin state for edge detection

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

// DMComm D-3 egg codes (16-bit) converted to potential 32-bit format
// Hope egg from DMComm: V2-8C8F-C80F
// Try different formats
unsigned long hope_egg_packets[2] = {
  0x00008C8F,  // First 16-bit code padded to 32-bit
  0x0000C80F   // Second 16-bit code padded to 32-bit
};

// Combined format: both 16-bit codes in one 32-bit packet
unsigned long hope_egg_combined = 0x8C8FC80F;  // Both codes together

// Forward declaration
void captureSession();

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
  Serial.print("=============== PACKET ");
  Serial.print(index + 1);
  Serial.println(" ===============");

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

  Serial.println("========================================");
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
    Serial.println("+==========================================+");
    Serial.println("|   D-3 SwanLink Signal Capture - Help     |");
    Serial.println("+==========================================+");
    Serial.println("| AUTO          - Toggle auto-detection    |");
    Serial.println("| LISTEN        - Wait for one signal      |");
    Serial.println("|                                          |");
    Serial.println("| MODE PASSIVE  - Capture only (default)   |");
    Serial.println("| MODE ECHO     - Echo back packets        |");
    Serial.println("| MODE JOGRESS  - Respond for jogress      |");
    Serial.println("| MODE BATTLE   - Respond for battle       |");
    Serial.println("|                                          |");
    Serial.println("| SEND <hex>    - Send raw packet          |");
    Serial.println("| JOGRESS       - Send jogress sequence    |");
    Serial.println("| BATTLE        - Send battle sequence     |");
    Serial.println("|                                          |");
    Serial.println("| CLEAR         - Clear captured packets   |");
    Serial.println("| SHOW          - Show captured packets    |");
    Serial.println("| STATUS        - Show current status      |");
    Serial.println("+==========================================+");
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
  else if (cmd == "AUTO") {
    autoDetectEnabled = !autoDetectEnabled;
    Serial.print("[AUTO] Auto-detection is now ");
    Serial.println(autoDetectEnabled ? "ON" : "OFF");
    if (autoDetectEnabled) {
      Serial.println("  Waiting for HIGH->LOW edge...");
      lastRxState = digitalRead(RX_PIN);  // Initialize state
    }
  }
  else if (cmd == "LISTEN") {
    Serial.println("[LISTEN] Waiting for signal (one-shot)...");
    Serial.println("  Press SELECT on D-3 when CONNECTING screen shows.");
    Serial.println("  Waiting for LOW->HIGH edge...");

    // D-3 idles LOW, goes HIGH when transmitting
    // Wait until we see LOW first (should already be LOW)
    while (digitalRead(RX_PIN) == HIGH) { delay(1); }

    // Now wait for the LOW->HIGH edge (D-3 starts transmitting)
    while (digitalRead(RX_PIN) == LOW) {
      if (Serial.available()) {
        Serial.println("[CANCELLED]");
        return;
      }
      delay(1);
    }

    // We just saw the first HIGH! Start capturing immediately!
    Serial.println("[DETECT] Signal detected - capturing now!");

    // Capture raw bits immediately
    CapturedPacket pkt;
    pkt.data = 0;
    pkt.timestamp = millis();
    unsigned long captureStart = micros();

    for (int i = 0; i < PACKET_BITS; i++) {
      int bit = digitalRead(RX_PIN);
      pkt.data |= ((unsigned long)bit << i);
      delayMicroseconds(BIT_DURATION_US);
    }

    unsigned long duration = micros() - captureStart;

    // Print result
    Serial.println();
    Serial.println("=============== CAPTURED PACKET ===============");
    Serial.print("Duration: ");
    Serial.print(duration);
    Serial.println(" us");
    Serial.print("Binary:    ");
    printBinary32(pkt.data);
    Serial.println();
    Serial.print("Hex:       0x");
    Serial.println(pkt.data, HEX);
    Serial.println("================================================");

    // Store it
    if (packetCount < MAX_PACKETS) {
      capturedPackets[packetCount] = pkt;
      packetCount++;
    }
  }
  else if (cmd == "DECODE") {
    Serial.println("[DECODE] Advanced capture with run-length decoding...");
    Serial.println("  Press SELECT on D-3 now!");

    // Wait for first edge
    int initial = digitalRead(RX_PIN);
    unsigned long waitStart = millis();
    while (digitalRead(RX_PIN) == initial) {
      if (millis() - waitStart > 10000) {
        Serial.println("[TIMEOUT] No signal after 10 seconds");
        return;
      }
      if (Serial.available()) {
        Serial.println("[CANCELLED]");
        return;
      }
    }

    Serial.println("[EDGE] Capturing...");

    // Capture at maximum speed for 5ms (enough for 32-bit packet at 100us/bit = 3200us)
    const int MAX_SAMPLES = 4000;
    uint8_t samples[MAX_SAMPLES];
    int sampleCount = 0;
    unsigned long start = micros();

    // Sample as fast as possible without delay
    while (micros() - start < 5000 && sampleCount < MAX_SAMPLES) {
      samples[sampleCount++] = digitalRead(RX_PIN);
    }

    unsigned long captureTime = micros() - start;
    float usPerSample = (float)captureTime / (float)sampleCount;

    Serial.print("Captured ");
    Serial.print(sampleCount);
    Serial.print(" samples in ");
    Serial.print(captureTime);
    Serial.print(" us (~");
    Serial.print(usPerSample, 2);
    Serial.println(" us/sample)");

    // Calculate samples per bit (100us per bit)
    int samplesPerBit = (int)(100.0 / usPerSample + 0.5);
    Serial.print("Expected ~");
    Serial.print(samplesPerBit);
    Serial.println(" samples per bit (100us)");

    // Decode using run-length analysis
    // Count consecutive same-state samples and convert to bits
    Serial.println();
    Serial.println("Run-length analysis:");

    unsigned long decodedData = 0;
    int bitIndex = 0;
    int runStart = 0;

    for (int i = 1; i <= sampleCount && bitIndex < 32; i++) {
      // At end or state change?
      if (i == sampleCount || samples[i] != samples[runStart]) {
        int runLength = i - runStart;
        float runTimeUs = runLength * usPerSample;
        int numBits = (int)(runTimeUs / 100.0 + 0.5);  // Round to nearest bit

        if (numBits > 0 && numBits <= 10) {
          Serial.print("  Run: ");
          Serial.print(runLength);
          Serial.print(" samples = ");
          Serial.print((int)runTimeUs);
          Serial.print(" us = ");
          Serial.print(numBits);
          Serial.print(" bit(s) of ");
          Serial.println(samples[runStart] ? "HIGH" : "LOW");

          // Add bits to decoded data (LSB first)
          for (int b = 0; b < numBits && bitIndex < 32; b++) {
            if (samples[runStart]) {
              decodedData |= (1UL << bitIndex);
            }
            bitIndex++;
          }
        }
        runStart = i;
      }
    }

    Serial.println();
    Serial.print("Decoded ");
    Serial.print(bitIndex);
    Serial.println(" bits:");
    Serial.print("  Binary: ");
    printBinary32(decodedData);
    Serial.println();
    Serial.print("  Hex:    0x");
    Serial.println(decodedData, HEX);
  }
  else if (cmd == "EXCHANGE") {
    Serial.println("[EXCHANGE] Full bidirectional communication test...");
    Serial.println("  Press SELECT on D-3 now!");

    // Match joushiikuta's waiting pattern exactly:
    // Line idles HIGH, goes LOW, then goes HIGH to start transmission

    // Step 1: Wait for line to go LOW (D-3 initiating)
    Serial.println("  Waiting for D-3 to pull LOW...");
    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) {
        Serial.println("[CANCELLED]");
        return;
      }
    }
    Serial.println("  D-3 pulled LOW!");

    // Step 2: Wait for line to go HIGH (transmission starting)
    while (digitalRead(RX_PIN) == LOW) {
      // waiting...
    }

    digitalWrite(LED_PIN, HIGH);
    Serial.println("[EDGE] D-3 started transmitting!");

    // Capture first packet from D-3
    CapturedPacket pkt1;
    pkt1.data = 0;
    pkt1.timestamp = millis();

    for (int i = 0; i < PACKET_BITS; i++) {
      delayMicroseconds(BIT_DURATION_US / 2);
      int bit = digitalRead(RX_PIN);
      pkt1.data |= ((unsigned long)bit << i);
      delayMicroseconds(BIT_DURATION_US / 2);
    }

    Serial.println();
    Serial.println("=== D-3 PACKET 1 ===");
    Serial.print("  Binary: ");
    printBinary32(pkt1.data);
    Serial.println();
    Serial.print("  Hex:    0x");
    Serial.println(pkt1.data, HEX);

    // Small delay before responding
    delay(10);

    // Send response packet - try battle packet 1
    unsigned long response1 = battle_packets[0];  // 0x0F200401
    Serial.println();
    Serial.println("=== SENDING RESPONSE 1 (Battle) ===");
    Serial.print("  Hex:    0x");
    Serial.println(response1, HEX);
    sendPacket(response1);

    // Wait for D-3's second packet
    Serial.println();
    Serial.println("Waiting for D-3 packet 2...");

    unsigned long waitStart = millis();
    while (digitalRead(RX_PIN) == LOW) {
      if (millis() - waitStart > 2000) {
        Serial.println("[TIMEOUT] D-3 did not send packet 2");
        Serial.println("  (The response packet might be wrong)");
        digitalWrite(LED_PIN, LOW);
        return;
      }
    }

    // Capture second packet
    CapturedPacket pkt2;
    pkt2.data = 0;
    pkt2.timestamp = millis();

    for (int i = 0; i < PACKET_BITS; i++) {
      delayMicroseconds(BIT_DURATION_US / 2);
      int bit = digitalRead(RX_PIN);
      pkt2.data |= ((unsigned long)bit << i);
      delayMicroseconds(BIT_DURATION_US / 2);
    }

    Serial.println();
    Serial.println("=== D-3 PACKET 2 ===");
    Serial.print("  Binary: ");
    printBinary32(pkt2.data);
    Serial.println();
    Serial.print("  Hex:    0x");
    Serial.println(pkt2.data, HEX);

    // Send response 2
    delay(10);
    unsigned long response2 = battle_packets[1];  // 0x3EA00781
    Serial.println();
    Serial.println("=== SENDING RESPONSE 2 (Battle) ===");
    Serial.print("  Hex:    0x");
    Serial.println(response2, HEX);
    sendPacket(response2);

    Serial.println();
    Serial.println("[EXCHANGE] Complete! Check D-3 for reaction.");

    // Store packets
    if (packetCount < MAX_PACKETS - 1) {
      capturedPackets[packetCount++] = pkt1;
      capturedPackets[packetCount++] = pkt2;
    }

    digitalWrite(LED_PIN, LOW);
  }
  else if (cmd == "JOGTEST") {
    // Exact replica of joushiikuta's Waiting() function
    Serial.println("[JOGTEST] Joushiikuta-style immediate response...");
    Serial.println("  Connect D-3, select Jogress if available, press SELECT");

    // Wait for line to go LOW then HIGH (joushiikuta's exact pattern)
    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) {
        Serial.println("[CANCELLED]");
        return;
      }
    }
    Serial.println("  D-3 initiated...");

    while (digitalRead(RX_PIN) == LOW) {
      // waiting for line to go HIGH
    }

    digitalWrite(LED_PIN, HIGH);
    Serial.println("  Sending jogress packets!");

    // Send packets in loop exactly like joushiikuta
    for (int i = 0; i < 2; i++) {
      delay(10);  // Small delay (joushiikuta uses SwanLinkRecive which has delay)
      Serial.print("  Sending packet ");
      Serial.print(i + 1);
      Serial.print(": 0x");
      Serial.println(jogress_packets[i], HEX);
      sendPacket(jogress_packets[i]);
    }

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[JOGTEST] Complete! Check D-3 for reaction.");
  }
  else if (cmd == "BATTEST") {
    // D-Ark Battle style: 4 packets with 25ms delay
    Serial.println("[BATTEST] D-Ark Battle style (4 packets)...");
    Serial.println("  Note: This is for D-ARK, may not work on D-3 Battle!");
    Serial.println("  Press SELECT now...");

    // Wait for line to go LOW then HIGH
    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) {
        Serial.println("[CANCELLED]");
        return;
      }
    }
    Serial.println("  Device initiated...");

    while (digitalRead(RX_PIN) == LOW) {
      // waiting for line to go HIGH
    }

    digitalWrite(LED_PIN, HIGH);
    Serial.println("  Sending 4 battle packets!");

    // Send 4 packets with 25ms delay like joushiikuta
    for (int i = 0; i < 4; i++) {
      delay(25);  // joushiikuta uses 25ms for battle
      Serial.print("  Sending packet ");
      Serial.print(i + 1);
      Serial.print(": 0x");
      Serial.println(battle_packets[i], HEX);
      sendPacket(battle_packets[i]);
    }

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[BATTEST] Complete! Check D-3/D-Ark for reaction.");
  }
  else if (cmd == "SCAN1") {
    // Try single packet with different timings
    Serial.println("[SCAN1] Testing single packet response...");
    Serial.println("  This tests if D-3 needs only 1 response packet");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);
    delay(10);
    // Try just the first jogress packet
    Serial.println("  Sending 1 packet: 0x02A00781");
    sendPacket(jogress_packets[0]);

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[SCAN1] Done - check D-3 reaction");
  }
  else if (cmd == "SCAN2") {
    // Try 2 packets with 0ms delay (immediate)
    Serial.println("[SCAN2] Testing 2 packets with NO delay...");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);
    // Send both packets immediately
    Serial.println("  Sending packets immediately!");
    sendPacket(jogress_packets[0]);
    sendPacket(jogress_packets[1]);

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[SCAN2] Done - check D-3 reaction");
  }
  else if (cmd == "SCAN3") {
    // Try inverted packets (some protocols use inverted data)
    Serial.println("[SCAN3] Testing with inverted jogress packets...");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);
    delay(10);
    unsigned long inv1 = ~jogress_packets[0];
    unsigned long inv2 = ~jogress_packets[1];
    Serial.print("  Sending inverted packet 1: 0x");
    Serial.println(inv1, HEX);
    sendPacket(inv1);
    delay(10);
    Serial.print("  Sending inverted packet 2: 0x");
    Serial.println(inv2, HEX);
    sendPacket(inv2);

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[SCAN3] Done - check D-3 reaction");
  }
  else if (cmd == "SCAN4") {
    // Try sending all zeros (null response)
    Serial.println("[SCAN4] Testing NULL response (0x00000000)...");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);
    delay(10);
    Serial.println("  Sending 0x00000000");
    sendPacket(0x00000000);
    delay(10);
    sendPacket(0x00000000);

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[SCAN4] Done - check D-3 reaction");
  }
  else if (cmd == "SCAN5") {
    // Try sending 0xFFFFFFFF (all ones)
    Serial.println("[SCAN5] Testing ALL-ONES response (0xFFFFFFFF)...");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);
    delay(10);
    Serial.println("  Sending 0xFFFFFFFF");
    sendPacket(0xFFFFFFFF);
    delay(10);
    sendPacket(0xFFFFFFFF);

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[SCAN5] Done - check D-3 reaction");
  }
  else if (cmd == "SCAN6") {
    // Try longer delay
    Serial.println("[SCAN6] Testing LONGER delay (50ms)...");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);
    delay(50);  // Longer delay
    Serial.println("  Sending with 50ms delay");
    sendPacket(jogress_packets[0]);
    delay(50);
    sendPacket(jogress_packets[1]);

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[SCAN6] Done - check D-3 reaction");
  }
  else if (cmd == "SCAN7") {
    // Try 2 battle packets (not 4) with 10ms delay
    Serial.println("[SCAN7] Testing 2 BATTLE packets with 10ms delay...");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);
    delay(10);
    Serial.print("  Sending battle[0]: 0x");
    Serial.println(battle_packets[0], HEX);
    sendPacket(battle_packets[0]);
    delay(10);
    Serial.print("  Sending battle[1]: 0x");
    Serial.println(battle_packets[1], HEX);
    sendPacket(battle_packets[1]);

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[SCAN7] Done - check D-3 reaction");
  }
  else if (cmd == "SCAN8") {
    // Try mixing jogress + battle patterns
    Serial.println("[SCAN8] Testing MIXED packets (jogress[0] + battle[1])...");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);
    delay(10);
    Serial.print("  Sending jogress[0]: 0x");
    Serial.println(jogress_packets[0], HEX);
    sendPacket(jogress_packets[0]);
    delay(10);
    Serial.print("  Sending battle[1]: 0x");
    Serial.println(battle_packets[1], HEX);
    sendPacket(battle_packets[1]);

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[SCAN8] Done - check D-3 reaction");
  }
  else if (cmd == "RESP") {
    // Try computed response based on captured packet
    Serial.println("[RESP] Testing computed response...");
    Serial.println("  Will capture D-3 packet and compute response");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);

    // Capture first packet from D-3
    unsigned long rxData = 0;
    for (int i = 0; i < PACKET_BITS; i++) {
      delayMicroseconds(BIT_DURATION_US / 2);
      int bit = digitalRead(RX_PIN);
      rxData |= ((unsigned long)bit << i);
      delayMicroseconds(BIT_DURATION_US / 2);
    }

    Serial.print("  Received: 0x");
    Serial.println(rxData, HEX);

    // Try XOR with jogress pattern to create response
    unsigned long response = rxData ^ jogress_packets[0];
    Serial.print("  Sending XOR response: 0x");
    Serial.println(response, HEX);

    delay(10);
    sendPacket(response);

    // Wait for second packet and respond
    unsigned long waitStart = millis();
    while (digitalRead(RX_PIN) == LOW) {
      if (millis() - waitStart > 500) break;
    }

    if (digitalRead(RX_PIN) == HIGH) {
      unsigned long rxData2 = 0;
      for (int i = 0; i < PACKET_BITS; i++) {
        delayMicroseconds(BIT_DURATION_US / 2);
        int bit = digitalRead(RX_PIN);
        rxData2 |= ((unsigned long)bit << i);
        delayMicroseconds(BIT_DURATION_US / 2);
      }
      Serial.print("  Received 2: 0x");
      Serial.println(rxData2, HEX);

      unsigned long response2 = rxData2 ^ jogress_packets[1];
      Serial.print("  Sending XOR response 2: 0x");
      Serial.println(response2, HEX);
      delay(10);
      sendPacket(response2);
    }

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[RESP] Done - check D-3 reaction");
  }
  else if (cmd == "RESP2") {
    // Try hybrid: use D-3 data in upper bits, jogress structure in lower bits
    Serial.println("[RESP2] Testing hybrid response (D-3 data + jogress structure)...");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);

    // Capture first packet from D-3
    unsigned long rxData = 0;
    for (int i = 0; i < PACKET_BITS; i++) {
      delayMicroseconds(BIT_DURATION_US / 2);
      int bit = digitalRead(RX_PIN);
      rxData |= ((unsigned long)bit << i);
      delayMicroseconds(BIT_DURATION_US / 2);
    }

    Serial.print("  Received: 0x");
    Serial.println(rxData, HEX);

    // Use D-3's upper bits + jogress lower bits (0x01E1 pattern)
    unsigned long response = (rxData & 0xFFFF0000) | 0x000001E1;
    Serial.print("  Sending hybrid response: 0x");
    Serial.println(response, HEX);

    delay(10);
    sendPacket(response);

    // Send second packet with jogress pattern
    delay(10);
    sendPacket(jogress_packets[1]);

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[RESP2] Done - check D-3 reaction");
  }
  else if (cmd == "TRADE") {
    // Trade mode test - try with jogress-style packets
    Serial.println("[TRADE] Trade mode test...");
    Serial.println("  Select Trade on D-3, choose Give/Receive, press SELECT");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated (LOW detected)...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);
    Serial.println("  Trade communication starting!");

    // Capture what D-3 sends
    unsigned long rxData = 0;
    for (int i = 0; i < PACKET_BITS; i++) {
      delayMicroseconds(BIT_DURATION_US / 2);
      int bit = digitalRead(RX_PIN);
      rxData |= ((unsigned long)bit << i);
      delayMicroseconds(BIT_DURATION_US / 2);
    }

    Serial.print("  D-3 Trade Packet 1: 0x");
    Serial.println(rxData, HEX);
    Serial.print("  Binary: ");
    printBinary32(rxData);
    Serial.println();

    // Send jogress packet as response
    delay(10);
    Serial.print("  Sending response: 0x");
    Serial.println(jogress_packets[0], HEX);
    sendPacket(jogress_packets[0]);

    // Wait for packet 2
    unsigned long waitStart = millis();
    while (digitalRead(RX_PIN) == LOW) {
      if (millis() - waitStart > 500) break;
    }

    if (digitalRead(RX_PIN) == HIGH) {
      unsigned long rxData2 = 0;
      for (int i = 0; i < PACKET_BITS; i++) {
        delayMicroseconds(BIT_DURATION_US / 2);
        int bit = digitalRead(RX_PIN);
        rxData2 |= ((unsigned long)bit << i);
        delayMicroseconds(BIT_DURATION_US / 2);
      }
      Serial.print("  D-3 Trade Packet 2: 0x");
      Serial.println(rxData2, HEX);

      delay(10);
      sendPacket(jogress_packets[1]);
    } else {
      Serial.println("  No packet 2 received");
    }

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[TRADE] Done - check D-3 reaction");
  }
  else if (cmd == "TRADE2") {
    // Trade test with matching suffix pattern
    Serial.println("[TRADE2] Trade with matching suffix pattern...");
    Serial.println("  Will use D-3's lower byte in our response!");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);

    // Capture what D-3 sends
    unsigned long rxData = 0;
    for (int i = 0; i < PACKET_BITS; i++) {
      delayMicroseconds(BIT_DURATION_US / 2);
      int bit = digitalRead(RX_PIN);
      rxData |= ((unsigned long)bit << i);
      delayMicroseconds(BIT_DURATION_US / 2);
    }

    Serial.print("  D-3 sent: 0x");
    Serial.println(rxData, HEX);

    // Use jogress upper bits (0x02A0) + D-3's lower 16 bits
    unsigned long response = 0x02A00000 | (rxData & 0x0000FFFF);
    Serial.print("  Sending hybrid: 0x");
    Serial.println(response, HEX);

    delay(10);
    sendPacket(response);

    // Wait for packet 2
    unsigned long waitStart = millis();
    while (digitalRead(RX_PIN) == LOW) {
      if (millis() - waitStart > 500) break;
    }

    if (digitalRead(RX_PIN) == HIGH) {
      unsigned long rxData2 = 0;
      for (int i = 0; i < PACKET_BITS; i++) {
        delayMicroseconds(BIT_DURATION_US / 2);
        int bit = digitalRead(RX_PIN);
        rxData2 |= ((unsigned long)bit << i);
        delayMicroseconds(BIT_DURATION_US / 2);
      }
      Serial.print("  D-3 sent 2: 0x");
      Serial.println(rxData2, HEX);

      // Second response with matching pattern
      unsigned long response2 = 0x2DE00000 | (rxData2 & 0x0000FFFF);
      Serial.print("  Sending hybrid 2: 0x");
      Serial.println(response2, HEX);
      delay(10);
      sendPacket(response2);
    }

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[TRADE2] Done - check D-3 reaction");
  }
  else if (cmd == "TRADE3") {
    // Test with DMComm egg codes
    Serial.println("[TRADE3] Testing DMComm Hope egg codes...");
    Serial.println("  DMComm codes: V2-8C8F-C80F (Hope egg)");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);

    // Capture D-3's packet
    unsigned long rxData = 0;
    for (int i = 0; i < PACKET_BITS; i++) {
      delayMicroseconds(BIT_DURATION_US / 2);
      int bit = digitalRead(RX_PIN);
      rxData |= ((unsigned long)bit << i);
      delayMicroseconds(BIT_DURATION_US / 2);
    }
    Serial.print("  D-3 sent: 0x");
    Serial.println(rxData, HEX);

    // Send DMComm Hope egg packet 1
    delay(10);
    Serial.print("  Sending egg pkt 1: 0x");
    Serial.println(hope_egg_packets[0], HEX);
    sendPacket(hope_egg_packets[0]);

    // Send packet 2 immediately
    delay(10);
    Serial.print("  Sending egg pkt 2: 0x");
    Serial.println(hope_egg_packets[1], HEX);
    sendPacket(hope_egg_packets[1]);

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[TRADE3] Done - check D-3 reaction");
  }
  else if (cmd == "TRADE4") {
    // Test with combined 32-bit egg packet
    Serial.println("[TRADE4] Testing COMBINED 32-bit egg packet...");
    Serial.println("  Sending 0x8C8FC80F (both 16-bit codes in one 32-bit packet)");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);

    // Capture D-3's packet
    unsigned long rxData = 0;
    for (int i = 0; i < PACKET_BITS; i++) {
      delayMicroseconds(BIT_DURATION_US / 2);
      int bit = digitalRead(RX_PIN);
      rxData |= ((unsigned long)bit << i);
      delayMicroseconds(BIT_DURATION_US / 2);
    }
    Serial.print("  D-3 sent: 0x");
    Serial.println(rxData, HEX);

    // Send combined 32-bit egg packet
    delay(10);
    Serial.print("  Sending combined: 0x");
    Serial.println(hope_egg_combined, HEX);
    sendPacket(hope_egg_combined);

    delay(1000);
    digitalWrite(LED_PIN, LOW);
    Serial.println("[TRADE4] Done - check D-3 reaction");
  }
  else if (cmd == "TRADECAP") {
    // Trade capture only - no response, just watch
    Serial.println("[TRADECAP] Capture Trade packets (no response)...");
    Serial.println("  Select Trade on D-3, press SELECT");
    Serial.println("  We will just capture, NOT respond");

    while (digitalRead(RX_PIN) == HIGH) {
      if (Serial.available()) { Serial.println("[CANCELLED]"); return; }
    }
    Serial.println("  D-3 initiated...");
    while (digitalRead(RX_PIN) == LOW) {}

    digitalWrite(LED_PIN, HIGH);

    // Capture for 10 seconds
    unsigned long captureStart = millis();
    int packetNum = 0;

    while (millis() - captureStart < 10000) {
      if (digitalRead(RX_PIN) == HIGH) {
        unsigned long rxData = 0;
        for (int i = 0; i < PACKET_BITS; i++) {
          delayMicroseconds(BIT_DURATION_US / 2);
          int bit = digitalRead(RX_PIN);
          rxData |= ((unsigned long)bit << i);
          delayMicroseconds(BIT_DURATION_US / 2);
        }
        packetNum++;
        Serial.print("  Packet ");
        Serial.print(packetNum);
        Serial.print(" at ");
        Serial.print(millis() - captureStart);
        Serial.print("ms: 0x");
        Serial.println(rxData, HEX);

        // Wait for line to go LOW again
        while (digitalRead(RX_PIN) == HIGH && (millis() - captureStart < 10000)) {}
      }
    }

    digitalWrite(LED_PIN, LOW);
    Serial.print("[TRADECAP] Captured ");
    Serial.print(packetNum);
    Serial.println(" packets");
  }
  else if (cmd == "MIRROR") {
    Serial.println("[MIRROR] Echo mode - will mirror D-3 packets back...");
    Serial.println("  Press SELECT on D-3 now!");

    int packetNum = 0;
    unsigned long lastPackets[4] = {0};

    // Wait for first edge from D-3
    while (digitalRead(RX_PIN) == LOW) {
      if (Serial.available()) {
        Serial.println("[CANCELLED]");
        return;
      }
    }

    digitalWrite(LED_PIN, HIGH);

    // Capture and echo up to 4 packets
    for (int round = 0; round < 4; round++) {
      Serial.println();
      Serial.print("=== ROUND ");
      Serial.print(round + 1);
      Serial.println(" ===");

      // Capture packet from D-3
      unsigned long packet = 0;
      for (int i = 0; i < PACKET_BITS; i++) {
        delayMicroseconds(BIT_DURATION_US / 2);
        int bit = digitalRead(RX_PIN);
        packet |= ((unsigned long)bit << i);
        delayMicroseconds(BIT_DURATION_US / 2);
      }

      lastPackets[round] = packet;

      Serial.print("  RX: 0x");
      Serial.println(packet, HEX);
      Serial.print("  Binary: ");
      printBinary32(packet);
      Serial.println();

      // Echo it back
      delay(10);
      Serial.print("  TX (echo): 0x");
      Serial.println(packet, HEX);
      sendPacket(packet);

      // Wait for next packet or timeout
      unsigned long waitStart = millis();
      while (digitalRead(RX_PIN) == LOW) {
        if (millis() - waitStart > 500) {
          Serial.println();
          Serial.println("[END] D-3 stopped sending");
          goto mirror_done;
        }
      }
    }

    mirror_done:
    Serial.println();
    Serial.println("[MIRROR] Complete. Captured packets:");
    for (int i = 0; i < 4; i++) {
      if (lastPackets[i] != 0) {
        Serial.print("  Packet ");
        Serial.print(i + 1);
        Serial.print(": 0x");
        Serial.println(lastPackets[i], HEX);
      }
    }

    digitalWrite(LED_PIN, LOW);
  }
  else if (cmd == "RAWCAP") {
    Serial.println("[RAWCAP] Raw edge-triggered capture for 5ms...");
    Serial.println("  Press SELECT on D-3 now!");

    // Wait for first edge
    int initial = digitalRead(RX_PIN);
    while (digitalRead(RX_PIN) == initial) {
      if (Serial.available()) {
        Serial.println("[CANCELLED]");
        return;
      }
    }

    Serial.println("[EDGE] Capturing raw transitions...");

    // Capture raw samples at maximum speed for 5ms
    const int MAX_SAMPLES = 500;
    uint8_t samples[MAX_SAMPLES];
    unsigned long times[MAX_SAMPLES];
    int sampleCount = 0;
    unsigned long start = micros();

    while (micros() - start < 5000 && sampleCount < MAX_SAMPLES) {
      samples[sampleCount] = digitalRead(RX_PIN);
      times[sampleCount] = micros() - start;
      sampleCount++;
      delayMicroseconds(10);  // ~100kHz sample rate
    }

    // Print results
    Serial.println();
    Serial.print("Captured ");
    Serial.print(sampleCount);
    Serial.println(" samples:");

    // Print as waveform (compressed)
    Serial.print("Waveform: ");
    for (int i = 0; i < sampleCount && i < 200; i++) {
      Serial.print(samples[i] ? "1" : "0");
      if (i % 50 == 49) {
        Serial.println();
        Serial.print("          ");
      }
    }
    Serial.println();

    // Count transitions and measure timing
    int trans = 0;
    Serial.println("Transition timings (us):");
    int transCount = 0;
    for (int i = 1; i < sampleCount; i++) {
      if (samples[i] != samples[i-1]) {
        trans++;
        if (transCount < 20) {
          Serial.print("  Edge ");
          Serial.print(trans);
          Serial.print(" at ");
          Serial.print(times[i]);
          Serial.print(" us (");
          Serial.print(samples[i] ? "LOW->HIGH" : "HIGH->LOW");
          Serial.println(")");
          transCount++;
        }
      }
    }
    Serial.print("Total transitions: ");
    Serial.println(trans);

    // Calculate average bit duration
    if (trans > 1) {
      unsigned long totalTime = times[sampleCount-1];
      Serial.print("Total capture time: ");
      Serial.print(totalTime);
      Serial.println(" us");
      Serial.print("Estimated bit duration: ~");
      Serial.print(totalTime / max(1, trans));
      Serial.println(" us per transition");
    }
  }
  else if (cmd == "STATUS") {
    Serial.println();
    Serial.println("[STATUS] ----------------------------------");
    Serial.print("  Auto-detect: ");
    Serial.println(autoDetectEnabled ? "ON" : "OFF");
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
    Serial.println("-------------------------------------------");
  }
  else if (cmd == "MONITOR") {
    Serial.println("[MONITOR] Sampling RX pin for 2 seconds...");
    Serial.println("  (Initiate D-3 SwanLink now!)");
    unsigned long start = millis();
    int samples = 0;
    int highs = 0;
    int transitions = 0;
    int lastState = digitalRead(RX_PIN);

    while (millis() - start < 2000) {
      int state = digitalRead(RX_PIN);
      samples++;
      if (state == HIGH) highs++;
      if (state != lastState) {
        transitions++;
        lastState = state;
      }
      delayMicroseconds(50);
    }

    Serial.println();
    Serial.print("  Total samples: ");
    Serial.println(samples);
    Serial.print("  HIGH samples: ");
    Serial.print(highs);
    Serial.print(" (");
    Serial.print((highs * 100) / samples);
    Serial.println("%)");
    Serial.print("  Transitions: ");
    Serial.println(transitions);
    Serial.print("  Current state: ");
    Serial.println(digitalRead(RX_PIN) ? "HIGH" : "LOW");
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
  Serial.println("+==========================================+");
  Serial.println("|       CAPTURE SESSION STARTED            |");
  Serial.println("+==========================================+");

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
  Serial.println("+==========================================+");
  Serial.println("|       CAPTURE SESSION COMPLETE           |");
  Serial.println("+==========================================+");

  delay(1000);
  digitalWrite(LED_PIN, LOW);
}

//=============================================================================
// SETUP AND LOOP
//=============================================================================

void setup() {
  Serial.begin(115200);

  // Matches joushiikuta's setup exactly:
  // GPIO 16 = RX (INPUT_PULLDOWN), GPIO 17 = TX (OUTPUT)
  pinMode(RX_PIN, INPUT_PULLDOWN);
  pinMode(TX_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  digitalWrite(TX_PIN, LOW);
  digitalWrite(LED_PIN, LOW);

  delay(1000);

  Serial.println();
  Serial.println("+==========================================+");
  Serial.println("|   D-3 SwanLink Signal Capture v1.1       |");
  Serial.println("|   Ready to capture signals!              |");
  Serial.println("+==========================================+");
  Serial.println("|   Type HELP for available commands       |");
  Serial.println("|   Type LISTEN to wait for signal         |");
  Serial.println("|   Type AUTO to enable auto-detection     |");
  Serial.println("+==========================================+");
  Serial.println();

  // Initialize RX state tracking
  lastRxState = digitalRead(RX_PIN);
}

void loop() {
  // Process any serial commands
  processSerialCommand();

  // Only check for signals if auto-detect is enabled
  if (autoDetectEnabled) {
    int currentRxState = digitalRead(RX_PIN);

    // Detect HIGH->LOW edge (D-3 initiating)
    if (lastRxState == HIGH && currentRxState == LOW) {
      Serial.println("[DETECT] Signal detected! Waiting for transmission...");

      unsigned long lowStart = millis();

      // Wait for HIGH (transmission start)
      while (digitalRead(RX_PIN) == LOW) {
        if (millis() - lowStart > 1000) {
          Serial.println("[TIMEOUT] Line stayed LOW too long");
          lastRxState = digitalRead(RX_PIN);
          return;
        }
      }

      // Start capture session
      captureSession();
    }

    lastRxState = currentRxState;
  }

  delay(10);  // Small delay to prevent tight loop
}

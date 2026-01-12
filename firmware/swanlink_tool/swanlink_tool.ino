/*
 * D-3 SwanLink Interactive Tool
 * 
 * Full-featured tool for communicating with D-3/D-Ark devices.
 * Supports jogress evolution, battle simulation, and custom packets.
 * 
 * Hardware Setup:
 *   GPIO 16 (RX) ← HDMI PIN 13 (from D-3)
 *   GPIO 17 (TX) → HDMI PIN 9  (to D-3)
 *   GPIO 15      → Switch → GND (mode selection)
 *   GND         ↔ HDMI PIN 17
 * 
 * Switch ON (GPIO 15 LOW):  D-Ark Battle Mode
 * Switch OFF (GPIO 15 HIGH): D-3 Jogress Mode
 * 
 * Author: D-3 Reversed Project
 * Based on: joushiikuta/Digimon-SwanLink-Tool
 */

#include <Arduino.h>

//=============================================================================
// PIN DEFINITIONS
//=============================================================================

#define SW_PIN  GPIO_NUM_15     // Mode switch
#define RX_PIN  GPIO_NUM_16     // Receive from D-3
#define TX_PIN  GPIO_NUM_17     // Transmit to D-3
#define LED_PIN GPIO_NUM_2      // Built-in LED for status

//=============================================================================
// PROTOCOL CONSTANTS
//=============================================================================

#define BIT_DURATION_US 100     // Duration per bit in microseconds
#define PACKET_BITS 32          // Bits per packet
#define JOGRESS_DELAY_MS 10     // Delay before jogress reply
#define BATTLE_DELAY_MS 25      // Delay before battle reply

//=============================================================================
// KNOWN PACKETS
//=============================================================================

// D-3 Jogress Evolution packets (emulating WonderSwan D1 Tamers)
unsigned long jogress_response[2] = {
  0b00000010101000000000000111100001,  // 0x02A00781
  0b00101101111000000000000111100001   // 0x2DE00781
};

// D-Ark Battle packets (emulating WonderSwan Battle Spirit - Impmon)
unsigned long battle_response[4] = {
  0b00001111001000000000000100000001,  // 0x0F200401
  0b00111110101000000000000111100001,  // 0x3EA00781
  0b00111101101000000000000110100001,  // 0x3DA00681
  0b00010111111000000000000111100001   // 0x17E00781
};

// Captured packets storage
unsigned long received_packets[4] = {0};

//=============================================================================
// COMMUNICATION FUNCTIONS
//=============================================================================

/**
 * Send a 32-bit packet to the D-3
 * Transmits LSB first at 100μs per bit
 */
void swanLinkSend(unsigned long packet) {
  Serial.print("  [TX] 0x");
  Serial.println(packet, HEX);
  
  for (int i = 0; i < PACKET_BITS; i++) {
    digitalWrite(TX_PIN, (packet & (1UL << i)) ? HIGH : LOW);
    delayMicroseconds(BIT_DURATION_US);
  }
  digitalWrite(TX_PIN, LOW);  // Return to idle state
}

/**
 * Receive a 32-bit packet from the D-3
 * Samples at the center of each bit period
 */
unsigned long swanLinkReceive() {
  unsigned long packet = 0;
  
  for (int i = 0; i < PACKET_BITS; i++) {
    delayMicroseconds(BIT_DURATION_US / 2);  // Wait to center of bit
    
    if (digitalRead(RX_PIN) == HIGH) {
      packet |= (1UL << i);
    }
    
    delayMicroseconds(BIT_DURATION_US / 2);  // Wait for remainder
  }
  
  Serial.print("  [RX] 0x");
  Serial.println(packet, HEX);
  
  return packet;
}

/**
 * Wait for receive with timeout (placeholder for future implementation)
 */
unsigned long swanLinkReceiveWithWait(unsigned char wait_ms) {
  delay(wait_ms);
  return swanLinkReceive();
}

//=============================================================================
// MODE DETECTION
//=============================================================================

/**
 * Check if jogress mode is selected
 * Switch ON (pulled LOW) = Battle mode
 * Switch OFF (pulled HIGH via pullup) = Jogress mode
 */
bool isJogress() {
  return digitalRead(SW_PIN) == HIGH;
}

/**
 * Print current mode to serial
 */
void printMode() {
  if (isJogress()) {
    Serial.println("Mode: D-3 JOGRESS");
  } else {
    Serial.println("Mode: D-Ark BATTLE");
  }
}

//=============================================================================
// JOGRESS HANDLER
//=============================================================================

/**
 * Handle D-3 Jogress Evolution communication
 * Exchanges 2 packet pairs with the D-3
 */
void handleJogress() {
  // Wait for line to go LOW (D-3 initiating)
  while (digitalRead(RX_PIN) == HIGH) {
    if (!isJogress()) return;  // Mode changed
  }
  
  Serial.println();
  Serial.println("═══════════════════════════════════════");
  Serial.println("  D-3 JOGRESS MODE - Signal detected!");
  Serial.println("═══════════════════════════════════════");
  
  // Wait for line to go HIGH (transmission starting)
  while (digitalRead(RX_PIN) == LOW) {
    if (!isJogress()) return;  // Mode changed
  }
  
  digitalWrite(LED_PIN, HIGH);
  Serial.println("  Communication started!");
  Serial.println();
  
  // Exchange 2 packet pairs
  for (int i = 0; i < 2; i++) {
    Serial.print("Packet pair ");
    Serial.print(i + 1);
    Serial.println(":");
    
    // Receive from D-3
    received_packets[i] = swanLinkReceiveWithWait(JOGRESS_DELAY_MS);
    
    // Send response
    swanLinkSend(jogress_response[i]);
    
    Serial.println();
  }
  
  Serial.println("═══════════════════════════════════════");
  Serial.println("  JOGRESS COMPLETE!");
  Serial.println("═══════════════════════════════════════");
  Serial.println();
  
  delay(1000);
  digitalWrite(LED_PIN, LOW);
}

//=============================================================================
// BATTLE HANDLER
//=============================================================================

/**
 * Handle D-Ark Battle communication
 * Exchanges 4 packet pairs with the D-Ark
 */
void handleBattle() {
  // Wait for line to go LOW (D-Ark initiating)
  while (digitalRead(RX_PIN) == HIGH) {
    if (isJogress()) return;  // Mode changed
  }
  
  Serial.println();
  Serial.println("═══════════════════════════════════════");
  Serial.println("  D-Ark BATTLE MODE - Signal detected!");
  Serial.println("═══════════════════════════════════════");
  
  // Wait for line to go HIGH (transmission starting)
  while (digitalRead(RX_PIN) == LOW) {
    if (isJogress()) return;  // Mode changed
  }
  
  digitalWrite(LED_PIN, HIGH);
  Serial.println("  Communication started!");
  Serial.println();
  
  // Exchange 4 packet pairs
  for (int i = 0; i < 4; i++) {
    Serial.print("Packet pair ");
    Serial.print(i + 1);
    Serial.println(":");
    
    // Receive from D-Ark
    received_packets[i] = swanLinkReceiveWithWait(BATTLE_DELAY_MS);
    
    // Send response
    swanLinkSend(battle_response[i]);
    
    Serial.println();
  }
  
  Serial.println("═══════════════════════════════════════");
  Serial.println("  BATTLE COMPLETE!");
  Serial.println("  Note: Victory is not guaranteed!");
  Serial.println("═══════════════════════════════════════");
  Serial.println();
  
  delay(1000);
  digitalWrite(LED_PIN, LOW);
}

//=============================================================================
// SERIAL COMMAND HANDLER
//=============================================================================

void processSerialCommands() {
  if (!Serial.available()) return;
  
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  cmd.toUpperCase();
  
  if (cmd == "HELP" || cmd == "?") {
    Serial.println();
    Serial.println("╔══════════════════════════════════════════╗");
    Serial.println("║   D-3 SwanLink Tool - Command Reference  ║");
    Serial.println("╠══════════════════════════════════════════╣");
    Serial.println("║ STATUS    - Show current mode and state  ║");
    Serial.println("║ JOGRESS   - Manually trigger jogress     ║");
    Serial.println("║ BATTLE    - Manually trigger battle      ║");
    Serial.println("║ SEND <hex>- Send custom packet           ║");
    Serial.println("║ SHOW      - Show last received packets   ║");
    Serial.println("║ PACKETS   - Show all known packets       ║");
    Serial.println("╚══════════════════════════════════════════╝");
    Serial.println();
  }
  else if (cmd == "STATUS") {
    Serial.println();
    Serial.print("Mode Switch: ");
    Serial.println(isJogress() ? "JOGRESS (OFF/HIGH)" : "BATTLE (ON/LOW)");
    Serial.print("RX Pin: ");
    Serial.println(digitalRead(RX_PIN) ? "HIGH" : "LOW");
    Serial.print("LED: ");
    Serial.println(digitalRead(LED_PIN) ? "ON" : "OFF");
    Serial.println();
  }
  else if (cmd == "JOGRESS") {
    Serial.println("Manually sending jogress response packets...");
    for (int i = 0; i < 2; i++) {
      delay(JOGRESS_DELAY_MS);
      swanLinkSend(jogress_response[i]);
    }
    Serial.println("Complete.");
  }
  else if (cmd == "BATTLE") {
    Serial.println("Manually sending battle response packets...");
    for (int i = 0; i < 4; i++) {
      delay(BATTLE_DELAY_MS);
      swanLinkSend(battle_response[i]);
    }
    Serial.println("Complete.");
  }
  else if (cmd.startsWith("SEND ")) {
    String hexStr = cmd.substring(5);
    hexStr.trim();
    unsigned long packet = strtoul(hexStr.c_str(), NULL, 16);
    Serial.print("Sending packet: 0x");
    Serial.println(packet, HEX);
    swanLinkSend(packet);
  }
  else if (cmd == "SHOW") {
    Serial.println("Last received packets:");
    for (int i = 0; i < 4; i++) {
      Serial.print("  [");
      Serial.print(i);
      Serial.print("] 0x");
      Serial.println(received_packets[i], HEX);
    }
  }
  else if (cmd == "PACKETS") {
    Serial.println();
    Serial.println("Known Jogress Packets:");
    for (int i = 0; i < 2; i++) {
      Serial.print("  [");
      Serial.print(i);
      Serial.print("] 0x");
      Serial.println(jogress_response[i], HEX);
    }
    Serial.println();
    Serial.println("Known Battle Packets:");
    for (int i = 0; i < 4; i++) {
      Serial.print("  [");
      Serial.print(i);
      Serial.print("] 0x");
      Serial.println(battle_response[i], HEX);
    }
    Serial.println();
  }
}

//=============================================================================
// SETUP AND MAIN LOOP
//=============================================================================

void setup() {
  Serial.begin(115200);
  
  // Configure pins
  pinMode(SW_PIN, INPUT_PULLUP);
  pinMode(RX_PIN, INPUT_PULLDOWN);
  pinMode(TX_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  
  // Initialize outputs
  digitalWrite(TX_PIN, LOW);
  digitalWrite(LED_PIN, LOW);
  
  delay(1000);
  
  // Print startup message
  Serial.println();
  Serial.println("╔══════════════════════════════════════════╗");
  Serial.println("║      D-3 SwanLink Tool v1.0              ║");
  Serial.println("║      Ready for communication!            ║");
  Serial.println("╠══════════════════════════════════════════╣");
  Serial.println("║  Switch ON  = D-Ark Battle Mode          ║");
  Serial.println("║  Switch OFF = D-3 Jogress Mode           ║");
  Serial.println("║                                          ║");
  Serial.println("║  Type HELP for available commands        ║");
  Serial.println("╚══════════════════════════════════════════╝");
  Serial.println();
  
  printMode();
  Serial.println("Waiting for device connection...");
  Serial.println();
}

void loop() {
  // Process any serial commands
  processSerialCommands();
  
  // Handle based on mode switch
  if (isJogress()) {
    handleJogress();
  } else {
    handleBattle();
  }
  
  delay(100);  // Small delay between checks
}

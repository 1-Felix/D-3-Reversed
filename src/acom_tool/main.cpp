/*
  DMComm: a project using Arduino to communicate with Digimon toys
  Copyright (c) 2014,2017,2018,2020,2021 BladeSabre

  Ported for ESP32 - D-3 Reversed Project
  Updated with proper High-Z (Input/Output) switching
*/

#include <Arduino.h>
#include "dmcomm_build_info.h"

//=============================================================================
// ESP32 PIN CONFIGURATION (User's Setup)
//=============================================================================
// R1 (4.7k) connects GPIO 25 to Junction
// R2 (5.7k total) connects Junction to GND
// GPIO 34 connects to Junction for monitoring
// D-3 Signal connects to Junction
// D-3 Ground connects to GND

const byte led_pin = 2; // Onboard LED on ESP32 DevKit
const byte dm_pin_out = 25; // Output Pin
const byte dm_pin_Ain = 34; // Analog Input
const byte probe_pin = 255; // Not used

//=============================================================================
// GLOBALS & CONSTANTS
//=============================================================================

const unsigned int tick_length = 200;
const unsigned long listen_timeout = 3000000;
const unsigned int gofirst_repeat_ms = 5000;
const unsigned int serial_timeout_ms = 6000;
const unsigned int inactive_delay_ms = 250;
const unsigned int ended_capture_ms = 500;

const byte command_buffer_size = 64;
const int log_length = 1000;

// Log Protocol Bytes
const byte log_prefix_low   = 0b00000000;
const byte log_prefix_high  = 0b01000000;
const byte log_prefix_again = 0b10000000;
const byte log_prefix_other = 0b11000000;
const byte log_max_count    = 0b00111111;
const byte log_count_bits   = 6;
const byte log_prefix_tick_overrun = 0xF0;
const byte log_max_ticks_missed = 0x0F;

const byte log_opp_enter_wait = 0xC0;
const byte log_opp_init_pulldown = 0xC1;
const byte log_opp_start_bit_high = 0xC2;
const byte log_opp_start_bit_low = 0xC3;
const byte log_opp_bits_begin_high = 0xC4;
const byte log_opp_got_bit_0 = 0xC5;
const byte log_opp_got_bit_1 = 0xC6;
const byte log_opp_exit_ok = 0xC8;
const byte log_opp_exit_fail = 0xC9;

const byte log_self_enter_delay = 0xE0;
const byte log_self_init_pulldown = 0xE1;
const byte log_self_start_bit_high = 0xE2;
const byte log_self_start_bit_low = 0xE3;
const byte log_self_send_bit_0 = 0xE5;
const byte log_self_send_bit_1 = 0xE6;
const byte log_self_release = 0xE7;

byte logBuf[log_length];
int logIndex;
byte prevSensorLevel;
long ticksSame;
enum circuitTypes {dcom, acom, uncom} circuitType;
enum debugModes {debug_off, debug_digital, debug_analog} debugMode;
byte currentPacketIndex;
byte triggerPacketIndex;

struct dm_times_t {
    int8_t timing_id;
    byte logic_high, logic_low;
    boolean invert_bit_read;
    byte sensor_threshold;
    unsigned long pre_high, pre_low;
    unsigned long start_high, start_low, bit1_high, bit1_low, bit0_high, bit0_low, send_recovery;
    unsigned long bit1_high_min;
    unsigned long timeout_reply, timeout_bits, timeout_bit;
} dm_times;

// Forward Decls
void serialPrintHex(unsigned int number, byte numDigits);
int8_t hex2val(int8_t hexdigit);
int8_t val2hex(int8_t value);
byte scaleSensorValue(unsigned int sensorValue);

//=============================================================================
// GPIO HELPERS (Simulating Open Drain / OE)
//=============================================================================

void ledOn() { digitalWrite(led_pin, HIGH); }
void ledOff() { digitalWrite(led_pin, LOW); }

void busDriveLow() {
    pinMode(dm_pin_out, OUTPUT);
    digitalWrite(dm_pin_out, dm_times.logic_low);
}

void busDriveHigh() {
    pinMode(dm_pin_out, OUTPUT);
    digitalWrite(dm_pin_out, dm_times.logic_high);
}

void busRelease() {
    // Disable output -> High Impedance (Input mode)
    pinMode(dm_pin_out, INPUT);
    // Optional: write HIGH to set internal pullup?
    // Usually A-Com relies on external resistors.
}

//=============================================================================
// TIMING SETUP
//=============================================================================

void initDmTimes(int8_t timingID) {
    dm_times.timing_id = timingID;
    dm_times.timeout_reply = 100000;
    dm_times.timeout_bits = 200000;
    if (timingID == 'V') {
        dm_times.logic_high = HIGH;
        dm_times.logic_low = LOW;
        dm_times.invert_bit_read = false;
        dm_times.pre_high = 3000;
        dm_times.pre_low = 59000;
        dm_times.start_high = 2083;
        dm_times.start_low = 917;
        dm_times.bit1_high = 2667;
        dm_times.bit1_low = 1667;
        dm_times.bit0_high = 1000;
        dm_times.bit0_low = 3167;
        dm_times.send_recovery = 400;
        dm_times.bit1_high_min = 1833;
        dm_times.timeout_bit = 5000;
    } else if (timingID == 'X') {
        dm_times.logic_high = HIGH;
        dm_times.logic_low = LOW;
        dm_times.invert_bit_read = false;
        dm_times.pre_high = 3000;
        dm_times.pre_low = 60000;
        dm_times.start_high = 2200;
        dm_times.start_low = 1600;
        dm_times.bit1_high = 4000;
        dm_times.bit1_low = 1600;
        dm_times.bit0_high = 1600;
        dm_times.bit0_low = 4000;
        dm_times.send_recovery = 400;
        dm_times.bit1_high_min = 2600;
        dm_times.timeout_bit = 7000;
    } else {
        //assuming 'Y'
        dm_times.logic_high = LOW;
        dm_times.logic_low = HIGH;
        dm_times.invert_bit_read = true;
        dm_times.pre_high = 5000;
        dm_times.pre_low = 40000;
        dm_times.start_high = 11000;
        dm_times.start_low = 6000;
        dm_times.bit1_high = 1400;
        dm_times.bit1_low = 4400;
        dm_times.bit0_high = 4000;
        dm_times.bit0_low = 1600;
        dm_times.send_recovery = 200;
        dm_times.bit1_high_min = 3000;
        dm_times.timeout_bit = 20000;
    }
    if (timingID == 'Y') {
        dm_times.sensor_threshold = 25; //1.3V approx
    } else {
        dm_times.sensor_threshold = 30; // ~1.5V
    }
}

//=============================================================================
// VOLTAGE REPORTING
//=============================================================================

void reportVoltage(unsigned int sensorValue) {
    float sensorValueF, Vmin, Vmax;
    sensorValueF = sensorValue;
    Serial.print(sensorValue);
    Serial.print(F(" units = "));

    // ESP32 12-bit ADC (0-4095) -> 3.3V
    Vmin = sensorValueF * 3.3 / 4095.0;
    Serial.print(Vmin, 1);
    Serial.print('V');

    // Warning if near rail (might indicate wiring issue or too high pullup)
    if (Vmin > 3.0) {
        Serial.print(F(" WARNING"));
    }
    Serial.print('\n');
}

void scanVoltages(boolean doReport) {
    unsigned int sensorValue;
    byte enabledHigh, enabledLow, disabledHigh, disabledLow;
    const byte level2V = 39; // ~2V on 6-bit scale (39/64 * 3.3 = 2.01V)

    Serial.println(F("Reference: 3.3V (ESP32)"));

    // Enabled High
    busDriveHigh();
    if (doReport) delay(40); else delayMicroseconds(2500);
    sensorValue = analogRead(dm_pin_Ain);
    // Before next step, drive low? The original code drives LOW here.
    busDriveLow();
    enabledHigh = scaleSensorValue(sensorValue);
    if (doReport) {
        Serial.print(F("Enabled high (40ms): "));
        reportVoltage(sensorValue);
    }

    // Enabled Low
    delay(40);
    sensorValue = analogRead(dm_pin_Ain);
    enabledLow = scaleSensorValue(sensorValue);
    if (doReport) {
        Serial.print(F("Enabled low (40ms): "));
        reportVoltage(sensorValue);
    }

    // Disabled Low (High-Z)
    busRelease(); // Release line
    delay(40);
    sensorValue = analogRead(dm_pin_Ain);
    disabledLow = scaleSensorValue(sensorValue);
    if (doReport) {
        Serial.print(F("Disabled low (40ms): "));
        reportVoltage(sensorValue);
    }

    // Disabled High
    // Original toggles output High then release?
    // Original: digitalWrite(dm_pin_out, HIGH); delay(100); sensorValue = ...
    // But with OE High (Disabled). So Out is High but Driver Disabled.
    // This charges the line capacitance?
    // We can simulate by driving high briefly then release.
    busDriveHigh();
    delay(1);
    busRelease();
    delay(100);

    sensorValue = analogRead(dm_pin_Ain);
    disabledHigh = scaleSensorValue(sensorValue);
    if (doReport) {
        Serial.print(F("Disabled high (100ms): "));
        reportVoltage(sensorValue);
    }

    // Analysis
    if (disabledLow >= level2V) {
        circuitType = dcom;
    } else {
        circuitType = acom;
        if (disabledLow > 0) circuitType = uncom;
        int8_t diff = enabledHigh - disabledHigh;
        if (diff > 1 || diff < -1) circuitType = uncom;
    }
    if (enabledHigh < level2V || disabledHigh < level2V || enabledLow > 0) {
        circuitType = uncom;
    }

    if (doReport) {
        if (circuitType == dcom) Serial.println(F("D-Com detected"));
        else if (circuitType == acom) Serial.println(F("A-Com detected"));
        else Serial.println(F("Circuit not recognised"));
    }
}

//=============================================================================
// LOGGING
//=============================================================================

void addLogByte(byte b) {
    if (currentPacketIndex >= triggerPacketIndex && logIndex < log_length) {
        logBuf[logIndex] = b;
        logIndex ++;
    }
}

void addLogTime() {
    if (ticksSame == 0) return;
    if (debugMode == debug_analog) {
        addLogByte(prevSensorLevel);
        ticksSame --;
    } else {
        byte log_prefix = (prevSensorLevel == LOW) ? log_prefix_low : log_prefix_high;
        addLogByte((ticksSame & log_max_count) | log_prefix);
        ticksSame >>= log_count_bits;
    }
    while (ticksSame > 0) {
        addLogByte((ticksSame & log_max_count) | log_prefix_again);
        ticksSame >>= log_count_bits;
    }
}

void addLogEvent(byte b) {
    addLogTime();
    addLogByte(b);
}

byte scaleSensorValue(unsigned int sensorValue) {
    return (byte)(sensorValue / 64); // 12-bit to 6-bit
}

byte doTick(boolean first=false) {
    static unsigned long prev_micros = 0;
    static int ticks = 0;
    unsigned int sensorValue;
    byte sensorLevelScaled;
    byte sensorLevelDigital;
    byte sensorLevelForLog;
    byte ticksMissed = 0;

    sensorValue = analogRead(dm_pin_Ain);

    while (ticksMissed <= log_max_ticks_missed && micros() - prev_micros > tick_length) {
        prev_micros += tick_length;
        ticks ++;
        ticksMissed ++;
    }
    if (ticksMissed <= log_max_ticks_missed) {
        while(micros() - prev_micros < tick_length);
        prev_micros += tick_length;
        ticks ++;
    } else {
        prev_micros = micros();
    }
    if (ticksMissed != 0 && !first) {
        if (ticksMissed > log_max_ticks_missed) ticksMissed = 0;
        addLogEvent(log_prefix_tick_overrun | ticksMissed);
    }
    // Probe pin toggle (optional debug)
    if (ticks % 2 == 0) { /*digitalWrite(probe_pin, LOW);*/ }
    else { /*digitalWrite(probe_pin, HIGH);*/ }

    sensorLevelScaled = scaleSensorValue(sensorValue);
    if (sensorLevelScaled >= dm_times.sensor_threshold) sensorLevelDigital = HIGH;
    else sensorLevelDigital = LOW;

    if (debugMode == debug_analog) sensorLevelForLog = sensorLevelScaled;
    else sensorLevelForLog = sensorLevelDigital;

    if (sensorLevelForLog != prevSensorLevel) {
        addLogTime();
        ticksSame = 1;
    } else {
        ticksSame ++;
    }
    prevSensorLevel = sensorLevelForLog;

    if (sensorLevelDigital == HIGH) return dm_times.logic_high;
    else return dm_times.logic_low;
}

void startLog() {
    logIndex = 0;
    ticksSame = 0;
    currentPacketIndex = 0;
}

void delayByTicks(unsigned long delay_micros) {
    unsigned long delay_ticks = delay_micros / tick_length;
    unsigned long i;
    for (i = 0; i < delay_ticks; i ++) doTick();
}

//=============================================================================
// RECEIVE / SEND
//=============================================================================

unsigned long busWaitTime(byte level, unsigned long timeout) {
    unsigned long timeStart = micros();
    unsigned long time;
    byte logicLevel;
    do {
        logicLevel = doTick();
        time = micros() - timeStart;
    } while (logicLevel != level && time <= timeout);
    return time;
}

boolean busWait(byte level, unsigned long timeout) {
    unsigned long time = busWaitTime(level, timeout);
    return (time > timeout);
}

byte rcvBit(unsigned int * bits) {
    unsigned long time;
    unsigned long timeout = dm_times.timeout_bit;
    boolean bit0 = false;
    time = busWaitTime(LOW, timeout);
    if (time > timeout) return 1;
    if (time > dm_times.bit1_high_min) bit0 = true;
    if (dm_times.invert_bit_read) bit0 = !bit0;
    (*bits) >>= 1;
    if (bit0) {
        addLogEvent(log_opp_got_bit_1);
        (*bits) |= 0x8000;
    } else {
        addLogEvent(log_opp_got_bit_0);
    }
    if (busWait(HIGH, timeout)) return 2;
    return 0;
}

int8_t hex2val(int8_t hexdigit) {
    if (hexdigit >= '0' && hexdigit <= '9') return hexdigit - 0x30;
    if (hexdigit >= 'a' && hexdigit <= 'f') return hexdigit - 0x57;
    if (hexdigit >= 'A' && hexdigit <= 'F') return hexdigit - 0x37;
    return -1;
}

int8_t val2hex(int8_t value) {
    value &= 0xF;
    if (value > 9) return value + 0x37;
    else return value + 0x30;
}

void serialPrintHex(unsigned int number, byte numDigits) {
    const byte maxDigits = 4;
    int8_t i;
    int8_t digits[maxDigits];
    if (numDigits > maxDigits) numDigits = maxDigits;
    for (i = 0; i < numDigits; i ++) {
        digits[i] = val2hex((byte)number);
        number /= 0x10;
    }
    for (i = numDigits - 1; i >= 0; i --) Serial.write(digits[i]);
}

int rcvPacketGet(unsigned int * bits, unsigned long timeout1) {
    byte i, r;
    if (timeout1 == 0) timeout1 = dm_times.timeout_reply;
    addLogEvent(log_opp_enter_wait);
    if (busWait(LOW, timeout1)) {
        addLogEvent(log_opp_exit_fail);
        Serial.print(F("t "));
        return -4;
    }
    currentPacketIndex ++;
    addLogEvent(log_opp_init_pulldown);
    if (busWait(HIGH, dm_times.timeout_bits)) {
        addLogEvent(log_opp_exit_fail);
        Serial.print(F("t:-3 "));
        return -3;
    }
    addLogEvent(log_opp_start_bit_high);
    if (busWait(LOW, dm_times.timeout_bit)) {
        addLogEvent(log_opp_exit_fail);
        Serial.print(F("t:-2 "));
        return -2;
    }
    addLogEvent(log_opp_start_bit_low);
    if (busWait(HIGH, dm_times.timeout_bit)) {
        addLogEvent(log_opp_exit_fail);
        Serial.print(F("t:-1 "));
        return -1;
    }
    addLogEvent(log_opp_bits_begin_high);
    for (i = 0; i < 16; i ++) {
        r = rcvBit(bits);
        if (r == 2 && i == 15) {
            Serial.print(F("r:"));
            serialPrintHex(*bits, 4);
            Serial.print(F("t "));
            addLogEvent(log_opp_exit_fail);
            return 16;
        } else if (r != 0) {
            r = i + r - 1;
            Serial.print(F("t:"));
            Serial.print(i, DEC);
            Serial.print(':');
            serialPrintHex((*bits) >> (16-r), 4);
            Serial.print(' ');
            addLogEvent(log_opp_exit_fail);
            return r;
        }
    }
    Serial.print(F("r:"));
    serialPrintHex(*bits, 4);
    Serial.print(' ');
    addLogEvent(log_opp_exit_ok);
    return 0;
}

int rcvPacket(unsigned long timeout1) {
    unsigned int bits;
    return rcvPacketGet(&bits, timeout1);
}

void sendBit(unsigned int bit) {
    addLogEvent(bit ? log_self_send_bit_1 : log_self_send_bit_0);
    delayByTicks(bit ? dm_times.bit1_high : dm_times.bit0_high);
    busDriveLow();
    delayByTicks(bit ? dm_times.bit1_low : dm_times.bit0_low);
    busDriveHigh();
}

void sendPacket(unsigned int bits) {
    byte i;
    Serial.print(F("s:"));
    serialPrintHex(bits, 4);
    Serial.print(' ');
    currentPacketIndex ++;
    addLogEvent(log_self_enter_delay);
    delayByTicks(dm_times.pre_high);

    addLogEvent(log_self_init_pulldown);
    busDriveLow();
    delayByTicks(dm_times.pre_low);

    addLogEvent(log_self_start_bit_high);
    busDriveHigh();
    delayByTicks(dm_times.start_high);

    addLogEvent(log_self_start_bit_low);
    busDriveLow();
    delayByTicks(dm_times.start_low);

    busDriveHigh();
    for (i = 0; i < 16; i ++) {
        sendBit(bits & 1);
        bits >>= 1;
    }
    delayByTicks(dm_times.send_recovery);

    addLogEvent(log_self_release);
    busRelease();
}

int makePacket(unsigned int * bitsNew, int8_t * checksum, unsigned int bitsRcvd, byte * buffer) {
    int8_t digits[4];
    int8_t dCur, dCurChk = -1, chkTarget = -1;
    int bufCur = 1;
    byte b1, b2;
    int8_t val1, val2;
    if (buffer[0] == '\0') return 0;
    if (buffer[0] != '-') return -1;
    for (dCur = 3; dCur >= 0; dCur --) {
        digits[dCur] = bitsRcvd & 0xF;
        bitsRcvd >>= 4;
    }
    for (dCur = 0; dCur < 4; dCur ++) {
        b1 = buffer[bufCur];
        if (b1 == '\0') return -1;
        bufCur ++;
        b2 = buffer[bufCur];
        val1 = hex2val(b1);
        val2 = hex2val(b2);
        if (b1 == '@' || b1 == '^') {
            if (val2 == -1) return -1;
            if (b1 == '@') { dCurChk = dCur; chkTarget = val2; }
            else { digits[dCur] ^= val2; }
            bufCur ++;
        } else {
            if (val1 == -1) return -1;
            digits[dCur] = val1;
        }
        if (b1 != '@') {
            (*checksum) += digits[dCur];
            (*checksum) &= 0xF;
        }
    }
    if (dCurChk != -1) {
        digits[dCurChk] = (chkTarget - (*checksum)) & 0xF;
        (*checksum) = chkTarget;
    }
    (*bitsNew) = 0;
    for (dCur = 0; dCur < 4; dCur ++) {
        (*bitsNew) <<= 4;
        (*bitsNew) |= digits[dCur];
    }
    return bufCur;
}

void commListen() {
    int result;
    result = rcvPacket(listen_timeout);
    ledOff();
    while (result == 0 || result >= 13) result = rcvPacket(0);
    delayByTicks((long)ended_capture_ms * 1000);
    ledOn();
    Serial.println();
}

void commBasic(boolean goFirst, byte * buffer) {
    unsigned int bitsRcvd = 0;
    unsigned int bitsToSend = 0;
    int8_t checksum = 0;
    int bufCur = 2;
    int result;
    if (!goFirst) {
        if (rcvPacketGet(&bitsRcvd, listen_timeout)) { Serial.println(); return; }
    }
    ledOff();
    while (1) {
        result = makePacket(&bitsToSend, &checksum, bitsRcvd, buffer + bufCur);
        if (result == 0) break;
        if (result == -1) { Serial.print(F("s:?")); break; }
        bufCur += result;
        sendPacket(bitsToSend);
        if (rcvPacketGet(&bitsRcvd, 0)) break;
    }
    delayByTicks((long)ended_capture_ms * 1000);
    ledOn();
    Serial.println();
}

//=============================================================================
// TRIGGER & SERIAL
//=============================================================================

void setupTrigger(int8_t packetNumChr, int8_t AB) {
    int8_t packetNum = hex2val(packetNumChr);
    boolean OK = (packetNum >= 1);
    triggerPacketIndex = packetNum * 2 - 1;
    if (AB == 'a' || AB == 'A') {} // do nothing
    else if (AB == 'b' || AB == 'B') triggerPacketIndex ++;
    else OK = false;
    if (!OK) triggerPacketIndex = 0;
}

void serialPrintTrigger() {
    Serial.write(val2hex((triggerPacketIndex + 1) / 2));
    if (triggerPacketIndex != 0) {
        if (triggerPacketIndex % 2 == 0) Serial.write('B');
        else Serial.write('A');
    }
}

byte serialRead(byte * buffer) {
    unsigned long timeStart;
    unsigned long time;
    int incomingInt;
    byte incomingByte;
    byte i = 0;
    if (Serial.available() == 0) return 0;
    timeStart = millis();
    do {
        do {
            incomingInt = Serial.read();
            time = millis() - timeStart;
            if (time > serial_timeout_ms) { Serial.println(F("too late")); return 0; }
        } while (incomingInt == -1);
        incomingByte = incomingInt;
        if (incomingByte != '\r' && incomingByte != '\n') {
            buffer[i] = incomingByte;
            i += 1;
        }
    } while (incomingByte != '\r' && incomingByte != '\n' && i < command_buffer_size - 1);
    buffer[i] = '\0';
    return i;
}


//=============================================================================
// MAIN LOOP
//=============================================================================

void setup() {
    Serial.begin(115200);
    pinMode(led_pin, OUTPUT);

    // Set up pins
    pinMode(dm_pin_Ain, INPUT);
    // Pin 25 starts as Input (High-Z) or Output Low?
    // Init DmTimes 'V' sets Logic High = HIGH, Logic Low = LOW.
    // BusRelease sets Pin 25 to INPUT.

    ledOn();
    initDmTimes('V');
    busRelease();

    Serial.println(F("[DMComm Port Ready]"));
}

void loop() {
    static boolean active = false;
    static int8_t timingID = 'V';
    static boolean listenOnly;
    static boolean goFirst;
    static byte numPackets;
    static byte buffer[command_buffer_size];
    int i;
    bool info = false;

    i = serialRead(buffer);
    if (i > 0) {
        // INFO COMMAND
        if ((buffer[0] == 'i' || buffer[0] == 'I') && buffer[1] == '\0') {
            Serial.println(F(DMCOMM_BUILD_INFO));
            info = true;
        } else {
            // ECHO INTENT
            Serial.print(F("got "));
            Serial.print(i, DEC);
            Serial.print(F(" bytes: "));
            Serial.write(buffer, i);
            Serial.print(F(" -> "));
        }

        // TEST VOLTAGES
        if (buffer[0] == 't' || buffer[0] == 'T') {
            Serial.println(F("[test voltages]"));
            scanVoltages(true);
        }

        // DEBUG CONFIG
        if ((buffer[0] == 'd' || buffer[0] == 'D') && i >= 2) {
            if (buffer[1] == '0') { Serial.print(F("debug off ")); debugMode = debug_off; }
            else if (buffer[1] == '1') { Serial.print(F("debug digital ")); debugMode = debug_digital; }
            else if (buffer[1] == '2') { Serial.print(F("debug analog ")); debugMode = debug_analog; }
        }

        // PROTOCOL SELECT (V, X, Y)
        active = true;
        if (buffer[0] == 'v' || buffer[0] == 'V') { timingID = 'V'; Serial.print('V'); }
        else if (buffer[0] == 'x' || buffer[0] == 'X') { timingID = 'X'; Serial.print('X'); }
        else if (buffer[0] == 'y' || buffer[0] == 'Y') { timingID = 'Y'; Serial.print('Y'); }
        else { timingID = 'V'; active = false; }

        if (i < 2 || (i < 5 && buffer[1] != '0')) active = false; // Packet checks

        // MODE (Listen/Send)
        if (active) {
            if (buffer[1] == '0') { listenOnly = true; goFirst = false; Serial.print('0'); }
            else if (buffer[1] == '1') { listenOnly = false; goFirst = true; Serial.print('1'); }
            else if (buffer[1] == '2') { listenOnly = false; goFirst = false; Serial.print('2'); }
            else { active = false; Serial.print('?'); }
        }

        if (i < 7 && !listenOnly) active = false; // Check for packet data

        if (active && !listenOnly) {
            numPackets = 0;
            for(i = 2; buffer[i] != '\0'; i ++) if (buffer[i] == '-') numPackets ++;
            Serial.print(F("-[")); Serial.print(numPackets); Serial.print(F(" packets]"));
        }
        Serial.println();
        if (active && goFirst) delay(gofirst_repeat_ms);
    }

    // EXECUTE
    startLog();
    initDmTimes(timingID);
    busRelease();

    // Fix for "goFirst" mode:
    // If we are initiating (goFirst=true), we don't wait for the line to go HIGH.
    // We just start!
    boolean lineActive = (doTick(true) == HIGH);

    if (active && (goFirst || lineActive)) {
        if (listenOnly) commListen();
        else commBasic(goFirst, buffer);

        if (goFirst) delay(gofirst_repeat_ms);
    } else {
        delay(inactive_delay_ms);
    }
}

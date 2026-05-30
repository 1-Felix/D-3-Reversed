# The D-3 Engineering Manual: DMComm 16-bit Communications

This manual breaks down the "Why" and "How" of our D-3 connection project. We will cover the fundamental physics, the digital logic, and the software engineering required to bridge a modern ESP32 with a vintage 2000s toy.

> **Note:** This implementation is inspired by the [DMComm Project](https://dmcomm.github.io/) by BladeSabre.

---

## Chapter 1: The Physics of Voltage ⚡

### 1.1 The Challenge: Safe Signal Levels

The **ESP32** operates at **3.3 Volts**.
The **D-3 Digivice** operates at a lower voltage (likely 1.5V batteries, with logic around **1.8V - 2.0V**).

**The Problem:** If we send a full 3.3V signal into the D-3, we risk over-volting its delicate processor, potentially burning it out. We need to "step down" the voltage.

### 1.2 The Solution: The Voltage Divider

To reduce voltage safely, we used a **Resistor Voltage Divider**.
Imagine water flowing through a pipe. If you squeeze the pipe (add resistance), the pressure (voltage) drops after the squeeze.

**The Circuit:**

- **Source ($V_{in}$):** ESP32 output (3.3V)
- **R1 (Top Resistor):** 4.7kΩ
- **R2 (Bottom Resistor):** 5.7kΩ (Connected to Ground)

**The Math (Ohm's Law):**
The formula for the voltage in the middle ($V_{out}$) is:
$$ V*{out} = V*{in} \times \frac{R2}{R1 + R2} $$

Let's plug in our numbers:
$$ V*{out} = 3.3V \times \frac{5700}{4700 + 5700} $$
$$ V*{out} = 3.3V \times \frac{5700}{10400} $$
$$ V\_{out} = 3.3V \times 0.548 \approx \mathbf{1.81V} $$

**Result:** We successfully turned a dangerous 3.3V signal into a perfect 1.8V signal for the D-3!

---

## Chapter 2: The Digital Logic 🧠

### 2.1 Communication Topology: Half-Duplex

- **Simplex:** One way only (Radio Broadcast).
- **Full-Duplex:** Two separate lanes, talking at the same time (Telephone).
- **Half-Duplex:** One shared lane, taking turns (Walkie Talkie).

The D-3 uses **Half-Duplex**. Both the ESP32 and the D-3 share the _same wires_. If both talk at once, the data collides and corrupts.

### 2.2 The "Open-Drain" System

How do two devices share a wire without electrical short-circuits? (e.g., Device A drives 3.3V, Device B connects to Ground -> SHORT!).

They use a system called **Open Drain** (or Open Collector).
Think of the wire as a rope held up by a weak spring (or resistor).

1.  **Idle (1):** Everyone lets go. The spring pulls the rope HIGH (or Low in our specific inverted circuit).
2.  **Active (0):** To signal, a device yanks the rope DOWN.
3.  **Conflict Free:** If two people yank the rope down at the same time... nothing breaks! The rope just stays down.

**Our A-Com Implementation:**
We actually use a **Pull-Down** variant.

- **Idle:** Resistors pull the voltage to **0V**.
- **Active:** We "drive" the voltage up to **1.8V**.
- **Listening:** We turn our pin into an **Input** (High Impedance), effectively disconnecting from the circuit so the D-3 can drive the voltage up or down without fighting us.

---

## Chapter 3: Bit-Banging (Software as Hardware) 💾

The ESP32 doesn't have a built-in "Digimon" hardware module. It speaks UART, SPI, I2C, etc. It does _not_ speak "Digimon V-Protocol".
So, we have to simulate the hardware using software. This is called **Bit-Banging**.

### 3.1 The Protocol Timing

A "Bit" (0 or 1) is defined by time.

- **Logic 1:** High for ~3ms, Low for ~1ms.
- **Logic 0:** High for ~1ms, Low for ~3ms.

### 3.2 The Code Logic

Our loop (`main.cpp`) acts like a highly precise metronome ticking every 200 microseconds (`tick_length`).

```cpp
// Pseudocode for sending a '1'
setPin(HIGH);
wait(3000); // 3ms
setPin(LOW);
wait(1000); // 1ms
```

The `dmcomm` library manages these precise waits.

---

## Chapter 4: The Debugging Case Study 🐛

### 4.1 The Bug

When we first ran the code, nothing happened. The ESP32 sat silent.

### 4.2 The Diagnosis

The original firmware was designed for a "Polite" system.

- **Rule:** "Wait for the line to be IDLE (High) before sending."
- **Our Reality:** Our Pull-Down resistors keep the line LOW (Active/Busy) by default.

The ESP32 thought: "Oh, someone is talking (Line is Low)! I will wait my turn."
It waited forever.

### 4.3 The Fix

We patched the `main.cpp` logic to bypass this check when we initiate the conversation (`V1` mode).

```cpp
// Before:
if (active && doTick() == HIGH) { talk(); } // Wait for High

// After:
if (active && (goFirst || doTick() == HIGH)) { talk(); } // Talk immediately if I'm first!
```

This small logic change broke the stalemate and allowed the Egg Injection to proceed.

---

## Summary

You have built a sophisticated embedded system!

1.  **Hardware:** Adapted voltage levels using Ohm's Law.
2.  **Logic:** Handled shared-line arbitration using Open-Drain concepts.
3.  **Software:** Implemented a custom protocol driver using Bit-Banging.
4.  **Debug:** Analyzed specific state-machine failures and patched the logic.

Verified and Field-Tested: **Successful Hope Egg Injection.** 🏆

# A-Com Setup & Start Guide (Pronged Connection)

This guide will help you build the A-Com interface on your breadboard to enable Battle and Trade functionality via the D-3's top prongs.

## 🛠 Required Components

- **ESP32 NodeMCU** (You have this)
- **400-Pin Breadboard** (You have this)
- **Dupont Wires** (You have this)
- **Resistors** (Ordered: 4.7k Ω and 1k Ω)
- **Connectors** (Cardboard/Dupont "Gabel" as discussed)

## 📐 Circuit Diagram (Breadboard Layout)

Connect the components as follows:

```text
       [ ESP32 ]                    [ Breadboard / Resistors ]            [ D-3 PRONGS ]
       _________                    __________________________            ______________
      |         |                  |                          |          |              |
      |   D25   |---[ Dupont ]-----|---[ R1: 4.7k Ω ]---+-----|--[ Pin ]-->  SIGNAL PRONG
      | (Out)   |                  |                    |     |          |              |
      |         |                  |                    |     |          |              |
      |   D34   |---[ Dupont ]-----|--------------------+     |          |              |
      | (In)    |                  |                    |     |          |              |
      |         |                  |                    |     |          |              |
      |   GND   |---[ Dupont ]--+--|---[ R2: 5.7k Ω ]---+     |          |              |
      |_________|               |  |  (4.7k + 1k in series)   |          |              |
                                |  |__________________________|          |              |
                                |                                        |              |
                                +---[ Dupont ]--------------------[ Pin ]-->  GND PRONG
```

### Path Details:

1. **Signal Out (D25)** -> R1 (4.7k) -> Junction Point.
2. **Signal In (D34)** -> Junction Point.
3. **Junction Point** -> D-3 Signal Prong (Left one usually).
4. **Junction Point** -> R2 (4.7k + 1k in series) -> GND.
5. **ESP32 GND** -> D-3 Ground Prong (Right one usually).

> [!TIP] > **To make R2 (5.7k Ω):** Connect a 4.7k resistor and a 1k resistor in series (one after the other) on the breadboard.

---

## 🪜 Step-by-Step Assembly (Beginner Guide)

Follow these steps carefully. If you've never used a breadboard, remember: **All holes in a vertical column (numbered 1-30) are connected together.**

### Step 1: Place the ESP32

1. Plug your **ESP32 NodeMCU** into the breadboard so it straddles the middle gap (the "canyon").
2. Make sure the pins are firmly pressed into the holes.

### Step 2: Wiring Ground (GND)

1. Take a **Dupont wire** (Male-to-Male).
2. Plug one end into the **GND pin** on your ESP32.
3. Plug the other end into a **completely empty row** at the bottom of the breadboard (e.g., **Row 30**). This is now your "Ground Row".

### Step 3: The Resistor Network (The "Move Away from the Chip" Part)

We want to build the circuit in the empty space below the ESP32 to avoid shorting any pins.

1. **Setup R1 (Signal Out):**

   - Take a **4.7k Ω resistor**.
   - Plug one end into the ESP32 pin **D25**.
   - Plug the other end into a fresh, empty row (e.g., **Row 25**). This is your **Junction Row**.

2. **Setup R2 (The Series Combo):**

   - We need 5.7k Ω total.
   - Plug one end of a **4.7k Ω resistor** into the **Junction Row (Row 25)**.
   - Plug the other end into a nearby empty row (e.g., **Row 27**).
   - Plug one end of a **1k Ω resistor** into **Row 27**.
   - Plug the other end into your **Ground Row (Row 30)**.

3. **Setup Monitoring:**
   - Take a Dupont wire from ESP32 pin **D34**.
   - Plug the other end into the **Junction Row (Row 25)**.

### Step 4: Connecting to the D-3

Now we need to get the signals from the breadboard to the D-3 prongs.

1. **Signal Cable:**

   - Take a Dupont wire and plug it into the **Junction Row (Row 25)**.
   - This tip goes to the **D-3 Signal Prong**.

2. **Ground Cable:**
   - Take a Dupont wire and plug it into the **Ground Row (Row 30)**.
   - This tip goes to the **D-3 Ground Prong**.

---

## 📦 Building the "D-3 Connector" (No-Solder Hack)

Since you don't have a special connector, build this **"Connector Gabel"**:

1. **Cardboard:** Cut a small rectangle of cardboard (ca. 2 cm x 1 cm).
2. **Measurement:** Use your D-3. The two prongs are exactly **12mm** apart.
3. **Insert Pins:** Take two Male-to-Male Dupont wires. Poke the metal ends through the cardboard so they are 12mm apart.
4. **Stability:** You can use a bit of tape or a drop of glue to keep the pins from sliding out.
5. **Usage:** Now you have a steady handle! Just press the two pins onto the D-3 prongs.

---

## 🚦 Basic Test Checklist

- [ ] ESP32 is powered via USB.
- [ ] Row 25 (Junction) has: Resistor R1, Resistor R2, D34 monitor wire, and the D-3 Signal wire.
- [ ] Row 30 (GND) has: ESP32 GND wire, Resistor R2 end, and the D-3 GND wire.
- [ ] These rows (25, 27, 30) are NOT connected to the ESP32's legs directly (except via the wires we placed).

**Done!** You are now ready for the A-Com firmware once your resistors arrive.

---

## 🚀 How to Start

### 1. Build the "Dupont-Gabel"

- Take two Male-to-Male Dupont wires.
- Cut a small piece of cardboard (about 2cm x 1cm).
- Poke the two metal ends through the cardboard with exactly **12mm distance**.
- Label one "Signal" and one "GND".

### 2. Software Setup

Once your resistors arrive, we will:

- Update your `main.cpp` to support the **16-bit A-Com protocol**.
- Implement the **timing pulses** (Start bit, Bit 1, Bit 0) which are much slower (~4ms per bit).
- Use **AnalogRead on Pin D34** to detect when the D-3 is talking.

### 3. First Test (Egg Injection)

The easiest way to verify the circuit is injecting a "Hope Egg":

1. Open the **Trade -> Receive** menu on your D-3.
2. The D-3 will show "CONNECTING...".
3. We will trigger the ESP32 to send the `V2-8C8F-C80F` code.
4. If successful, your D-3 will play a melody and show the new Egg!

---

## ⚔️ Battle & Trade Plans

- **Battle:** We will use the V2-Battle codes. The ESP32 will act as a "Dummy Partner" with high stats.
- **Trade:** We can simulate any Digi-Egg or even specific Digimon if the version supports it.

Keep this guide handy! We will implement the code as soon as you have the hardware ready.

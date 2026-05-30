# DMComm 16-bit Setup Guide (Top Prongs Interface)

This guide covers the hardware setup for the DMComm 16-bit interface, which connects to the D-3's top metal prongs. **Egg Injection is verified working.** Battle and Trade are not yet tested.

> [!NOTE]
> This implementation is inspired by and derived from the [DMComm Project](https://dmcomm.github.io/) by BladeSabre.

---

## Required Components

| Component      | Quantity | Notes                          |
| -------------- | -------- | ------------------------------ |
| ESP32 DevKit   | 1        | Any variant with D25, D34, GND |
| Breadboard     | 1        | 400-pin mini breadboard works  |
| 4.7kΩ Resistor | 2        | For R1 and part of R2          |
| 1kΩ Resistor   | 1        | For R2 series combo            |
| Dupont Wires   | 5+       | Male-to-male                   |

### Optional

- Crocodile/Alligator Clips - For easier D-3 prong connection
- Cardboard + 2 pins - DIY "Connector Gabel" (12mm spacing)

---

## Circuit Diagram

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

### Signal Path Summary

1. **ESP32 D25** → R1 (4.7kΩ) → **Junction**
2. **ESP32 D34** → **Junction** (for voltage monitoring)
3. **Junction** → D-3 Signal Prong
4. **Junction** → R2 (5.7kΩ) → GND
5. **ESP32 GND** → D-3 Ground Prong

> [!TIP] > **To make R2 (5.7kΩ):** Connect a 4.7kΩ and 1kΩ resistor in series on the breadboard.

---

## Step-by-Step Assembly

### Step 1: Place the ESP32

Plug your ESP32 into the breadboard, straddling the center gap.

### Step 2: Wire Ground

Connect a Dupont wire from ESP32 **GND** to an empty row at the bottom (e.g., Row 30). This is your "Ground Row".

### Step 3: Build the Resistor Network

1. **R1 (Signal Out):**

   - 4.7kΩ resistor from **D25** to an empty row (e.g., Row 25 = "Junction Row")

2. **R2 (Pull-down):**

   - 4.7kΩ resistor from Junction Row (25) to an intermediate row (e.g., Row 27)
   - 1kΩ resistor from Row 27 to Ground Row (30)

3. **Monitor Wire:**
   - Dupont wire from **D34** to Junction Row (25)

### Step 4: Connect to D-3

1. **Signal Cable:** Junction Row (25) → D-3 Signal Prong (usually left)
2. **Ground Cable:** Ground Row (30) → D-3 Ground Prong (usually right)

> [!IMPORTANT]
> If the first test fails, **swap the two D-3 prong connections** and try again.

---

## Building the "Connector Gabel" (No-Solder Hack)

1. Cut a small rectangle of cardboard (2cm × 1cm)
2. Measure the D-3 prong spacing: exactly **12mm**
3. Poke two Dupont wire pins through the cardboard at 12mm distance
4. Secure with tape if needed
5. Press the pins onto the D-3 prongs for a stable connection

---

## Usage

### 1. Upload Firmware

```bash
pio run --target upload --environment acom_tool
```

### 2. Open Serial Monitor

```bash
pio device monitor --baud 115200
```

### 3. Voltage Test

Type `t` and press Enter. Expected output:

```
Enabled high (40ms): ~1.7V
Enabled low (40ms): 0.0V
```

### 4. Inject Hope Egg

1. D-3: Menu → Communication → Digimon → Trade → **Empty Box**
2. Connect pins to prongs
3. Type: `V1-8C8F-C80F` → Enter
4. D-3 should play a melody and display the new Egg!

---

## Troubleshooting

| Issue                    | Solution                                        |
| ------------------------ | ----------------------------------------------- |
| "Circuit not recognised" | Normal for our circuit - ignore                 |
| Nothing happens on V1    | Swap D-3 prong connections                      |
| Timeout after `s:8C8F`   | Success! D-3 received the egg but doesn't reply |
| Looping output           | Type `x` to stop auto-retry                     |

---

## Credits

This implementation is based on the [DMComm Project](https://dmcomm.github.io/) by BladeSabre (MIT License).

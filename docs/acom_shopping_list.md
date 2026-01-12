# A-Com Shopping List (German Amazon)

## What You Already Have ✅

- 400 pin mini breadboard
- Dupont wires
- ESP32 NodeMCU

## What You Need to Buy

### 1. Resistor Kit (Essential)

**Search:** "Widerstand Sortiment" or "Resistor Assortment Kit"

Recommended values needed:

- **4.7K Ω** (4K7) - main resistor
- **1K Ω** - for R2 series combination
- **10K Ω** - optional for testing

**Example products:**

- "Elegoo 525 Stück Widerstände Set" (~9€)
- "AZDelivery 525 Widerstand Sortiment" (~8€)

### 2. Crocodile/Alligator Clips (For D-3 Prongs)

**Search:** "Krokodilklemmen Kabel" or "Alligator Clips"

Needed: Small clips to connect to D-3's prongs

**Example products:**

- "Test Kabel mit Krokodilklemmen" (~6€)
- "10x Krokodilklemmen mit Kabel" (~5€)

### 3. Optional: IC Test Clips (Better Grip)

**Search:** "IC Test Clip" or "Clip Lead"

These grip better on small prongs.

---

## Basic A-Com Circuit

```
                    R1 (4.7K)
ESP32 GPIO ────────/\/\/\/\──┬──── D-3 Prong (Signal)
                             │
                    R2 (5.7K)│
GND ───────────────/\/\/\/\──┴──── D-3 Prong (Ground)

R2 = 4.7K + 1K in series = 5.7K
```

## GPIO Assignments (ESP32)

- GPIO 25: A-Com output (with R1)
- GPIO 34: A-Com analog input
- GND: Common ground

## Estimated Total Cost

- Resistor kit: ~8-10€
- Crocodile clips: ~5-7€
- **Total: ~15€**

## Next Steps After Purchase

1. Build circuit on breadboard
2. Modify firmware for 16-bit A-Com protocol
3. Test with DMComm egg codes (V2-8C8F-C80F)

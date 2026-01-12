# Development Environment Setup

Complete guide for setting up ESP32 development on Windows with DOIT ESP32 DEVKIT V1.

## Option 1: PlatformIO (Recommended)

PlatformIO provides the best development experience with VS Code integration.

### Installation

1. **Install VS Code** (if not already installed)

   - Download from https://code.visualstudio.com/

2. **Install PlatformIO Extension**

   - Open VS Code
   - Go to Extensions (Ctrl+Shift+X)
   - Search for "PlatformIO IDE"
   - Click Install
   - Restart VS Code when prompted

3. **Open Project**
   - File → Open Folder → Select `D-3-Reversed`
   - Wait for PlatformIO to initialize (may take a few minutes first time)

### Usage

#### Build & Upload

- **Ctrl+Shift+P** → "Tasks: Run Task" → Select task
- Or use the PlatformIO toolbar at the bottom of VS Code:
  - ✓ Build
  - → Upload
  - 🔌 Serial Monitor

#### Available Tasks (Ctrl+Shift+B)

| Task                            | Description                            |
| ------------------------------- | -------------------------------------- |
| Upload & Monitor Signal Capture | Build, upload, and open serial monitor |
| Upload & Monitor SwanLink Tool  | Build, upload, and open serial monitor |
| Monitor Serial (COM3)           | Just open serial monitor               |
| Clean                           | Clean build files                      |

#### Keyboard Shortcuts

- **Ctrl+Shift+B** - Run default build task (Upload & Monitor Signal Capture)
- **Ctrl+Shift+P** → "PlatformIO: Build" - Build only
- **Ctrl+Shift+P** → "PlatformIO: Upload" - Upload to device

---

## Option 2: Arduino IDE

If you prefer Arduino IDE:

### Installation

1. **Install Arduino IDE 2.x**

   - Download from https://www.arduino.cc/en/software

2. **Add ESP32 Board Support**

   - File → Preferences
   - Add to "Additional Board Manager URLs":
     ```
     https://espressif.github.io/arduino-esp32/package_esp32_index.json
     ```
   - Tools → Board → Boards Manager
   - Search "esp32" and install "esp32 by Espressif Systems"

3. **Configure Board**
   - Tools → Board → ESP32 Arduino → "DOIT ESP32 DEVKIT V1"
   - Tools → Port → COM3
   - Tools → Upload Speed → 921600

### Usage

1. Open `firmware/signal_capture/signal_capture.ino`
2. Click ✓ to verify (compile)
3. Click → to upload
4. Tools → Serial Monitor (set to 115200 baud)

---

## Hardware Setup Verification

### Check COM Port

1. Open Device Manager (Win+X → Device Manager)
2. Expand "Ports (COM & LPT)"
3. Look for "Silicon Labs CP210x USB to UART Bridge (COM3)"
   - If not COM3, update `platformio.ini` with correct port

### Driver Installation

If the ESP32 doesn't appear:

1. **CP2102 Driver** (most common)

   - Download from: https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers

2. **CH340 Driver** (some clones)
   - Download from: http://www.wch-ic.com/downloads/CH341SER_ZIP.html

---

## Serial Monitor Tips

### PlatformIO Monitor

```bash
# Basic monitor
pio device monitor --port COM3 --baud 115200

# With timestamp and colors
pio device monitor --port COM3 --baud 115200 --filter time --filter colorize
```

### Built-in Commands (when using signal_capture firmware)

Type these in Serial Monitor:

| Command           | Description                       |
| ----------------- | --------------------------------- |
| `HELP`            | Show all commands                 |
| `STATUS`          | Show current mode and pin states  |
| `MODE PASSIVE`    | Capture only                      |
| `MODE JOGRESS`    | Auto-respond with jogress packets |
| `MODE BATTLE`     | Auto-respond with battle packets  |
| `SEND 0x02A00781` | Send custom packet                |
| `SHOW`            | Show captured packets             |
| `CLEAR`           | Clear capture buffer              |

---

## Troubleshooting

### Upload Failed: "No serial data received"

1. Hold BOOT button on ESP32
2. Click Upload
3. Release BOOT when upload starts

### COM Port Not Found

1. Try different USB cable (some are charge-only)
2. Try different USB port
3. Reinstall drivers

### Build Errors

```bash
# Clean and rebuild
pio run --target clean
pio run
```

### Permission Denied on COM Port

- Close any other program using COM3 (Arduino IDE, other terminal, etc.)

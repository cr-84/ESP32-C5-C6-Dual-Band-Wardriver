# Library Installation Guide

This guide will help you install all required libraries for the ESP32 Wardriver project.

## Step 1: Install Arduino IDE

Download and install Arduino IDE:
- **Option 1**: Arduino IDE 1.8.19 - https://www.arduino.cc/en/software
- **Option 2**: Arduino IDE 2.x (newer) - https://www.arduino.cc/en/software

## Step 2: Install ESP32 Board Support

1. Open Arduino IDE
2. Go to **File → Preferences** (Mac: Arduino → Preferences)
3. In "Additional Board Manager URLs", add:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
4. Click **OK**
5. Go to **Tools → Board → Boards Manager**
6. Search for "esp32"
7. Install **"esp32" by Espressif Systems** (version 3.0.0 or later for C5/C6 support)
8. Wait for installation to complete

## Step 3: Install Required Libraries

### Method A: Using Library Manager (Recommended)

1. Go to **Sketch → Include Library → Manage Libraries**
2. Search and install each library:

#### For ESP32-C6 Master:

| Library Name | Author | Version | Notes |
|--------------|--------|---------|-------|
| Arduino_GFX | Moon On Our Nation | Latest | For LCD display |
| Adafruit NeoPixel | Adafruit | Latest | For RGB LED status |
| TinyGPSPlus | Mikal Hart | Latest | For GPS parsing |

Note: WiFi, HTTPClient, SD, SPI, WebServer, and SoftwareSerial libraries are built-in with ESP32 core.

#### For ESP32-C5 Slave:

| Library Name | Author | Version | Notes |
|--------------|--------|---------|-------|
| (None required) | - | - | All libraries built-in |

Note: WiFi and BLE libraries are built-in with ESP32 core.

### Method B: Manual Installation

If Library Manager doesn't work:

1. Download libraries from GitHub:
   - Arduino_GFX: https://github.com/moononournation/Arduino_GFX
   - Adafruit_NeoPixel: https://github.com/adafruit/Adafruit_NeoPixel
   - TinyGPSPlus: https://github.com/mikalhart/TinyGPSPlus

2. Extract ZIP files

3. Copy to Arduino libraries folder:
   - **Windows**: `Documents\Arduino\libraries\`
   - **Mac**: `~/Documents/Arduino/libraries/`
   - **Linux**: `~/Arduino/libraries/`

4. Restart Arduino IDE

## Step 4: No Additional Configuration Needed!

The Arduino_GFX library is configured directly in the code, so there's no need to edit any library configuration files. All pin definitions are in `config.h` and the display is initialized in `wardriver_c6_master.ino`.

### Verify Installation

After installing the libraries, verify they're available:
1. Go to **Sketch → Include Library**
2. Check that you see:
   - Arduino_GFX_Library
   - Adafruit NeoPixel
   - TinyGPSPlus

If you see all three, you're ready to compile and upload!
  tft.fillScreen(TFT_BLUE);
  delay(500);
}
```

## Step 5: Verify Installation

### Check ESP32 Board Support

1. Go to **Tools → Board**
2. Look for "ESP32 Arduino" section
3. Verify you see:
   - **ESP32C6 Dev Module**
   - **ESP32C5 Dev Module**

If not visible, reinstall ESP32 board support (ensure version 3.0.0+).

### Check Libraries

1. Go to **Sketch → Include Library**
2. Verify these appear in the list:
   - TFT_eSPI
   - TinyGPSPlus
   - SD (built-in)
   - WiFi (built-in)
   - HTTPClient (built-in)

### Test Compilation

1. Open `wardriver_c6_master.ino`
2. Select **Tools → Board → ESP32 Arduino → ESP32C6 Dev Module**
3. Click **Verify** (checkmark icon)
4. Should compile without errors

## Step 6: Board Settings

### ESP32-C6 Master Settings
```
Board: "ESP32C6 Dev Module"
Upload Speed: "921600"
USB CDC On Boot: "Enabled"
CPU Frequency: "160MHz (WiFi)"
Flash Mode: "QIO"
Flash Size: "4MB (32Mb)"
Partition Scheme: "Default 4MB with spiffs"
Core Debug Level: "None"
Erase All Flash Before Sketch Upload: "Disabled"
```

### ESP32-C5 Slave Settings
```
Board: "ESP32C5 Dev Module"
Upload Speed: "921600"
USB CDC On Boot: "Enabled"
CPU Frequency: "160MHz (WiFi)"
Flash Mode: "QIO"
Flash Size: "4MB (32Mb)"
Partition Scheme: "Default 4MB with spiffs"
Core Debug Level: "None"
Erase All Flash Before Sketch Upload: "Disabled"
```

## Troubleshooting

### "Board not found" or "Port not found"

**Mac**:
```bash
# Install USB driver if needed
brew install --cask silicon-labs-vcp-driver
```

**Windows**:
- Install CH340/CP2102 drivers from manufacturer

**Linux**:
```bash
# Add user to dialout group
sudo usermod -a -G dialout $USER
# Logout and login again
```

### Library conflicts

If you have errors like "multiple libraries found":
1. Remove duplicate libraries from:
   - Arduino libraries folder
   - Sketch libraries folder
2. Keep only one version (latest)

### Compilation errors

If you get compilation errors:
- Ensure all required libraries are installed
- Check ESP32 board package is version 3.0.0 or higher
- Try cleaning build folder: **Sketch → Show Sketch Folder**, delete "build" folder
- Restart Arduino IDE

### ESP32-C5/C6 boards not showing

- Ensure ESP32 board package version is 3.0.0 or higher
- Update to latest version in Board Manager
- Restart Arduino IDE

### Upload failures

- Check correct port selected
- Try lower upload speed (460800)
- Press and hold BOOT button while uploading
- Check USB cable (must be data cable, not charge-only)

## Additional Resources

- ESP32 Arduino Core: https://github.com/espressif/arduino-esp32
- Arduino_GFX Library: https://github.com/moononournation/Arduino_GFX
- TinyGPSPlus Examples: https://github.com/mikalhart/TinyGPSPlus/tree/master/examples
- WiGLE API Docs: https://api.wigle.net/

## Quick Reference: Library Versions (Tested)

| Library | Version | Date |
|---------|---------|------|
| ESP32 Core | 3.0.5+ | Oct 2024 |
| Arduino_GFX | 1.4.9+ | Latest |
| Adafruit NeoPixel | 1.12.3+ | Latest |
| TinyGPSPlus | 1.0.3+ | Latest |

---


Once all libraries are installed, you're ready to upload the code! Proceed to the main README.md for upload instructions.

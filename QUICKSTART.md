# Quick Start Guide

Get your wardriver up and running in 10 steps!

## Prerequisites
- [ ] Waveshare ESP32-C6 with LCD
- [ ] ESP32-C5 DevKit
- [ ] NEO-6M GPS module
- [ ] MicroSD card (formatted FAT32)
- [ ] Protoboard and wires
- [ ] USB cables (2x)
- [ ] Arduino IDE installed
- [ ] WiFi credentials ready

## Step 1: Hardware Assembly (30 minutes)

Follow the wiring diagram in `WIRING.md`:

1. **Power rails**: Connect 3.3V and GND to both ESPs and GPS
2. **Serial C6↔C5**: C6 GPIO 0 (RX) → C5 GPIO 4 (TX), C6 GPIO 1 (TX) → C5 GPIO 5 (RX)
3. **GPS to C6**: GPS TX → C6 GPIO 2 (RX), GPS RX → C6 GPIO 3 (TX)
4. **Insert SD card** into C6 Waveshare board
5. **Double-check all connections**

## Step 2: Install Software (20 minutes)

Follow `LIBRARIES.md` for detailed instructions:

1. Install Arduino IDE
2. Add ESP32 board support (version 3.0+)
3. Install libraries:
   - Arduino_GFX
   - Adafruit NeoPixel
   - TinyGPSPlus
4. No display configuration needed (done in code)

## Step 3: Configure WiFi (Optional - 5 minutes)

**Note**: WiFi is only needed for the web interface to download files. The device works completely standalone without WiFi!

If you want web interface access, edit these lines in `wardriver_c6_master.ino` (around line 48):

```cpp
const char* HOME_SSID = "YourActualHomeSSID";        // Your WiFi name
const char* HOME_PASSWORD = "YourActualHomePassword"; // Your WiFi password
```

## Step 4: Add Device Whitelist (Optional)

To exclude your own devices from being recorded:

```cpp
String WHITELIST_MACS = "AA:BB:CC:DD:EE:FF,11:22:33:44:55:66";
```

Find your device MAC addresses:
- **Phone**: Settings → About → WiFi MAC Address
- **Router**: Usually on label or admin panel
- **Computer**: `ifconfig` (Mac/Linux) or `ipconfig /all` (Windows)

Format: uppercase, colon-separated, comma-delimited

## Step 5: Upload to ESP32-C6 (5 minutes)

1. Connect C6 via USB
2. Open `wardriver_c6_master/wardriver_c6_master.ino`
3. Select **Tools → Board → ESP32C6 Dev Module**
4. Select **Tools → Port → [Your C6 Port]**
5. Click **Upload** (→ button)
6. Wait for "Done uploading"

**Troubleshooting**: If upload fails, hold BOOT button while clicking Upload.

## Step 6: Upload to ESP32-C5 (5 minutes)

1. Disconnect C6, connect C5 via USB
2. Open `wardriver_c5_slave/wardriver_c5_slave.ino`
3. Select **Tools → Board → ESP32C5 Dev Module**
4. Select **Tools → Port → [Your C5 Port]**
5. Click **Upload** (→ button)
6. Wait for "Done uploading"

## Step 7: First Boot (2 minutes)

1. Disconnect USB cables
2. Connect power to your protoboard (USB or battery)
3. Both devices should power on
4. **C6 LCD should display**:
   - "Wardriver v1.0"
   - "Initializing..."
   - Attempts WiFi connection
   - Shows "Ready! Press BOOT to start"

## Step 8: GPS Fix (1-5 minutes)

1. Take GPS outdoors or near window
2. Wait for GPS to acquire satellites
3. **Cold start**: 30-60 seconds
4. **Warm start**: 10-30 seconds
5. GPS LED on NEO-6M should blink when searching

## Step 9: Start Recording

1. Press **BOOT button** on C6
2. LCD changes to "RECORDING" (green)
3. Walk/drive around
4. Watch counters increment:
   - WiFi 2.4GHz count
   - WiFi 5GHz count
   - Bluetooth count
   - GPS satellite count

## Step 10: Stop & Download

1. Press **BOOT button** again to stop
2. LCD shows "Session Saved!"
3. **Download files**:
   - **Option A**: Access web interface (if WiFi configured) at IP shown on LCD
   - **Option B**: Remove SD card and copy files
4. **Upload to WiGLE**: Go to wigle.net and manually upload your CSV files

---

## First Test Checklist

Before going wardriving, test everything:

### LCD Test
- [ ] Backlight on
- [ ] Text readable
- [ ] Shows "Ready" message

### GPS Test
```
Expected on LCD:
GPS: X sats (where X > 3)
```
- [ ] GPS gets fix outdoors
- [ ] Satellite count shows on LCD
- [ ] Takes less than 2 minutes

### WiFi Scan Test
```
Expected on LCD after starting:
WiFi:
  2.4GHz: [increasing number]
  5GHz: [increasing number]
```
- [ ] WiFi counts increase
- [ ] Both 2.4GHz and 5GHz detected
- [ ] Serial monitor shows WiFi data

### Bluetooth Test
```
Expected on LCD:
Bluetooth:
  BLE: [increasing number]
```
- [ ] BLE count increases
- [ ] Detects nearby devices

### SD Card Test
- [ ] SD card detected on boot
- [ ] CSV file created when recording starts
- [ ] File grows during recording
- [ ] Can read file on computer

### Serial Communication Test

Open Serial Monitor for each board:

**C6 (Master)**:
```
SD Card initialized
Bluetooth initialized
Recording started
```

**C5 (Slave)**:
```
GPS: 37.123456, -122.123456 Sats: 8
TX: {W|AA:BB:CC:DD:EE:FF|MyNetwork|-45|6|2437|[WPA2-PSK][ESS]}
```

## Normal Operation

### Starting a Session
1. Power on
2. Wait for "Ready" screen
3. Ensure GPS has fix (outdoors)
4. Press BOOT to start
5. Begin wardriving

### During Session
- LCD updates every second
- No user interaction needed
- GPS should maintain 4+ satellites
- Counters steadily increase

### Stopping a Session
1. Press BOOT to stop
2. Wait for "Session Saved" confirmation
3. Safe to power off

### Downloading Files
**Option A: Web Interface (if WiFi configured)**
1. Return home (within WiFi range)
2. Power on device
3. Note IP address shown on LCD
4. Open browser to that IP
5. Download CSV files

**Option B: Direct SD Card Access**
1. Power off device
2. Remove SD card
3. Insert into computer
4. Copy `.csv` files

### Uploading to WiGLE
1. Go to https://wigle.net
2. Login to your account
3. Click Uploads → Choose File
4. Select your CSV file
5. Click Upload
6. WiGLE processes WiFi and Bluetooth separately

## Typical Session Results

**30-minute urban drive**:
- 2.4GHz WiFi: 500-2000 networks
- 5GHz WiFi: 200-800 networks
- Bluetooth: 50-200 devices
- File size: 100-500 KB

**Performance**:
- Scan rate: ~3-5 networks/second
- GPS update: 1 Hz (once per second)
- Battery life: 4-8 hours (depends on battery)

## Tips for Best Results

1. **GPS Placement**: Keep antenna with clear sky view
2. **Driving Speed**: <35 mph for best GPS accuracy
3. **Dense Areas**: More networks in urban areas
4. **Battery**: Fully charge before long sessions
5. **SD Card**: Use quality card, 8GB+ recommended
6. **Whitelist**: Add your home/work networks

## Common Issues

| Problem | Solution |
|---------|----------|
| LCD blank | Check backlight pin, verify display config |
| No GPS fix | Go outdoors, wait 2 minutes, check wiring |
| WiFi not scanning | Verify C5 powered, check serial connection |
| SD card error | Reformat FAT32, check CS pin connection |
| BLE not working | Ensure C5 powered and running |
| Web interface not accessible | Verify WiFi credentials, check IP on LCD |

## Next Steps

- **View data**: Open CSV files in Excel/Notepad
- **WiGLE account**: Check uploaded data at wigle.net
- **Optimize**: Adjust scan delays in config.h
- **Enhance**: Add features from README Future Enhancements

## Support

For detailed information:
- Hardware wiring: `WIRING.md`
- Library setup: `LIBRARIES.md`
- Full documentation: `README.md`
- WiGLE CSV format: `WiggleCsv.txt`

---

**You're ready to wardrive!** 🚗📡

Remember to comply with local laws regarding WiFi scanning and data collection.

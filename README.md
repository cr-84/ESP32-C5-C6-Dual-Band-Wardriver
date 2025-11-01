# ESP32 Dual-Band WiFi + Bluetooth Wardriver

A dual-ESP32 wardriving system for scanning WiFi (2.4GHz/5GHz) and Bluetooth Low Energy networks with GPS logging and web-based file management.

## Hardware Components

### Master Device - ESP32-C6
- **Board**: Waveshare ESP32-C6 with 1.47" LCD Display (172x320 ST7789)
- **Attached**: NEO-6M GPS Module (SoftwareSerial on GPIO 2/3)
- **Features**: 
  - Built-in microSD card reader
  - 172x320 color LCD display
  - WS2812B-0807 NeoPixel RGB LED (GPIO 8)
  - Boot button for control (GPIO 9)
- **Responsibilities**:
  - GPS data acquisition and parsing (NEO-6M)
  - LCD status display with live stats
  - CSV file storage on SD card (WiGLE format v1.6)
  - Web server for file download/management
  - NeoPixel GPS status indicator (red=no fix, green=valid fix)
  - Data validation and CSV formatting
  - Receive WiFi/BLE data from C5 slave via serial

### Slave Device - ESP32-C5
- **Board**: ESP32-C5 DevKit
- **Responsibilities**:
  - Dual-band WiFi scanning (2.4GHz + 5GHz)
  - Bluetooth Low Energy (BLE) device scanning
  - Serial communication with master (115200 baud)

## Hardware Connections

### ESP32-C6 (Master) Connections

| Component | Pin | Notes |
|-----------|-----|-------|
| LCD CS | GPIO 14 | ST7789 display |
| LCD DC | GPIO 15 | |
| LCD RST | GPIO 21 | |
| LCD Backlight | GPIO 22 | |
| SD Card CS | GPIO 4 | microSD card reader |
| SPI SCK | GPIO 7 | Shared LCD/SD |
| SPI MOSI | GPIO 6 | Shared LCD/SD |
| SPI MISO | GPIO 5 | Shared LCD/SD |
| NeoPixel | GPIO 8 | WS2812B-0807 RGB LED |
| Serial RX (from C5) | GPIO 0 | Connect to C5 TX (GPIO 4) |
| Serial TX (to C5) | GPIO 1 | Connect to C5 RX (GPIO 5) |
| GPS RX (from NEO-6M) | GPIO 2 | Connect to NEO-6M TX (SoftwareSerial) |
| GPS TX (to NEO-6M) | GPIO 3 | Connect to NEO-6M RX (SoftwareSerial) |
| Boot Button | GPIO 9 | Built-in, start/stop recording |

### ESP32-C5 (Slave) Connections

| Component | Pin | Notes |
|-----------|-----|-------|
| Serial RX (from C6) | GPIO 5 | Connect to C6 TX (GPIO 1) |
| Serial TX (to C6) | GPIO 4 | Connect to C6 RX (GPIO 0) |

### Power Connections
- Both ESP32s: USB power (5V regulated to 3.3V on-board)
- NEO-6M GPS: 3.3V and GND from C6
- Common ground required between all devices

## Software Setup

### Required Arduino Libraries

#### For ESP32-C6 Master:
```
- Arduino_GFX (for ST7789 display - replaces TFT_eSPI)
- Adafruit_NeoPixel (for RGB LED status indicator)
- TinyGPS++ (for GPS parsing)
- SoftwareSerial (for GPS communication - built-in)
- SD (built-in)
- SPI (built-in)
- WiFi (built-in)
- WebServer (built-in)
- set (C++ STL, built-in)
```

#### For ESP32-C5 Slave:
```
- WiFi (built-in for dual-band scanning)
- BLEDevice (built-in ESP32-BLE-Arduino)
- BLEUtils (built-in)
- BLEScan (built-in)
- BLEAdvertisedDevice (built-in)
```

**Note**: ESP32-C6 doesn't support the BLE Arduino library, so all Bluetooth scanning is handled by the C5.

### Installation Steps

1. **Install Arduino IDE** (2.x recommended)

2. **Install ESP32 Board Support**:
   - Add to Board Manager URLs: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
   - Install "esp32" by Espressif Systems (version 3.x for C5/C6 support)

3. **Install Required Libraries**:
   - Sketch → Include Library → Manage Libraries
   - Search and install:
     - `Arduino_GFX` by Moon On Our Nation
     - `Adafruit NeoPixel` by Adafruit
     - `TinyGPSPlus` by Mikal Hart

4. **Configure WiFi Credentials (Optional)**:
   If you want to access the web interface for downloading CSV files, edit `wardriver_c6_master/wardriver_c6_master.ino` lines ~48-50:
   ```cpp
   const char* HOME_SSID = "YourHomeSSID";      // Change this
   const char* HOME_PASSWORD = "YourPassword";   // Change this
   String WHITELIST_MACS = "";  // Optional: comma-separated MAC addresses to exclude
   ```
   **Note**: WiFi is only needed for the web interface. The device works standalone without WiFi.

5. **No Display Configuration Needed**:
   - Arduino_GFX is configured in code, no external setup files required
   - All pin definitions in `config.h`

## Upload Process

### ESP32-C6 Master
1. Connect Waveshare ESP32-C6 via USB
2. Open `wardriver_c6_master/wardriver_c6_master.ino`
3. Select Board: **ESP32C6 Dev Module**
4. Select correct COM Port
5. Click Upload

### ESP32-C5 Slave
1. Connect ESP32-C5 DevKit via USB
2. Open `wardriver_c5_slave/wardriver_c5_slave.ino`
3. Select Board: **ESP32C5 Dev Module**
4. Select correct COM Port
5. Click Upload

## Operation

### Startup Sequence
1. Power on both devices via USB
2. **C6 displays color test** (Red → Green → Blue on NeoPixel for 6 seconds)
3. C6 initializes display, SD card, and WiFi
4. C6 attempts to connect to home WiFi for web server
5. If connected, displays IP address on screen and web interface
6. C6 displays "Ready! Press BOOT to start" 
7. **NeoPixel shows GPS status**: Red (no fix) or Green (valid fix with pulsing effect)
8. C5 initializes GPS, WiFi, and BLE scanners

### Recording Session
1. Press **BOOT button** on C6 to start recording
2. LCD displays **unique device counts** during recording:
   - Recording status (green "REC" + elapsed time)
   - WiFi counts (unique 2.4GHz / 5GHz devices)
   - Bluetooth count (unique BLE devices)
   - GPS status (satellites + fix indicator)
3. When idle (not recording), displays **total detection counts**
4. C5 continuously scans WiFi/BLE and sends all detections to C6
5. C6 writes **all detections** to CSV (including duplicates for signal strength analysis)
6. Press **BOOT button** again to stop recording
7. Session saved as `/wigle_[timestamp].csv` on SD card

### Display Information
**During Recording (shows unique devices):**
```
WARDRIVER v1.0         REC
                       0h 15m

--- WiFi ---       -- Bluetooth --     --- GPS ---
2.4GHz: 45         Devices: 12         5 sats
 5GHz: 18          (unique MACs)       VALID
```

**When Idle (shows total detections):**
```
WARDRIVER v1.0         STOP
                       BOOT=GO

--- WiFi ---       -- Bluetooth --     --- GPS ---
2.4GHz: 234        Devices: 89         0 sats
 5GHz: 56          (all detections)    NO FIX
```

### NeoPixel Status Indicator
- **Pulsing Red**: No GPS fix (< 3 satellites or invalid coordinates)
- **Pulsing Green**: Valid GPS fix (3+ satellites with coordinates)
- Enhanced validation checks for coordinate accuracy

### Web Interface
When C6 connects to home WiFi, access the web interface:
1. Note IP address shown on LCD display
2. Browse to `http://[IP_ADDRESS]` from any device on same network
3. **Features**:
   - View all CSV files with file size and timestamps
   - Download individual CSV files
   - Delete individual files
   - **Delete All Files** button (with confirmation)
   - Real-time device stats (WiFi/Bluetooth counts, GPS status)
   - File sorting by most recent first

### Data Format
All data saved in **WiGLE CSV Format v1.6**:

**Pre-header:**
```
WigleWifi-1.6,appRelease=1.0,model=ESP32-C6-C5,release=1.0.0,device=wardriver,display=1.47in-LCD,board=ESP32-C6,brand=Waveshare,star=Sol,body=3,subBody=0
```

**CSV Header:**
```
MAC,SSID,AuthMode,FirstSeen,Channel,Frequency,RSSI,CurrentLatitude,CurrentLongitude,AltitudeMeters,AccuracyMeters,RCOIs,MfgrId,Type
```

**WiFi Entry Example:**
```
62:22:32:A3:AD:42,UI Home Wifi,[WPA2-PSK][ESS],2025-10-28 00:01:23,1,2412,-45,-35.41968536,149.13725281,662.30,4.55,,,WIFI
```

**Bluetooth Entry Example:**
```
CC:7B:5C:87:C4:AE,ShellyPlus1-CC7B5C87C4AC,Misc [LE],2025-10-28 00:01:23,0,,-54,-35.41968536,149.13725281,662.30,4.55,,2985,BT
```

**Data Sanitization:**
- Pipe characters (`|`) replaced with underscores in SSIDs/names
- Commas, quotes, newlines stripped for CSV safety
- Message delimiters (`{`, `}`) replaced with parentheses
- SSIDs truncated to 32 characters

### Uploading to WiGLE
**Manual Upload:**
1. Download CSV files from the web interface or remove SD card
2. Go to https://wigle.net/
3. Login → Uploads → Choose File → Upload
4. WiGLE processes WiFi and Bluetooth data separately

**Expected Results:**
- WiFi networks added to database with GPS coordinates
- Bluetooth (BT) devices added with location data
- Duplicate detections used for signal strength mapping

## Whitelist Feature
To exclude your own devices from being recorded in CSV files:
1. Find MAC addresses of your devices
2. Add to `WHITELIST_MACS` in code (comma-separated, uppercase)
3. Example: `"AA:BB:CC:DD:EE:FF,11:22:33:44:55:66"`
4. Whitelisted devices won't be written to CSV

## File Structure
```
wigle/
├── .env                          # Configuration file
├── WiggleCsv.txt                # Format specification
├── config.h                      # Shared configuration
├── wardriver_c6_master/
│   ├── wardriver_c6_master.ino  # Master code
│   └── config.h                 # Copy of config
└── wardriver_c5_slave/
    ├── wardriver_c5_slave.ino   # Slave code
    └── config.h                 # Copy of config
```

## Troubleshooting

### GPS Not Getting Fix
- Ensure GPS has clear view of sky (near window or outdoors)
- Wait 30-60 seconds for cold start fix
- **Correct wiring**: GPS TX → C6 GPIO 2, GPS RX → C6 GPIO 3
- Verify 3.3V power and common ground
- **NeoPixel indicator**: Red = no fix, Green = valid fix
- Serial monitor shows: "GPS Update: Sats=X Lat=Y Lon=Z => gpsValid=TRUE/FALSE"

### SD Card Not Detected
- Format SD card as **FAT32** (exFAT not supported)
- Check CS pin: **GPIO 4** (SD_CS)
- Verify SPI connections match config.h
- Serial monitor shows: "SD card initialized" or error message
- Test with different SD card if issues persist

### Serial Communication Issues
- **Baud rate**: 115200 on both devices
- **Correct crossover**: C6 GPIO 1 (TX) → C5 GPIO 5 (RX), C6 GPIO 0 (RX) ← C5 GPIO 4 (TX)
- Common ground between C6 and C5
- Serial monitor on C6 shows: "WiFi OK:", "BLE OK:", "GPS Update:" messages
- If no messages, check wiring and C5 is powered/running
- **USB Programming**: Both boards can be programmed without disconnecting serial wires

### LCD Not Working
- Arduino_GFX configured in code automatically
- Check SPI pins: SCK=7, MOSI=6, MISO=5, CS=14, DC=15, RST=21, BL=22
- Backlight: GPIO 22 (set HIGH in code)
- Display dimensions: 172x320, ST7789 driver

### NeoPixel Wrong Colors
- WS2812B-0807 configured as NEO_RGB (not NEO_GRB)
- Startup shows: Red → Green → Blue test sequence (6 seconds)
- If colors are wrong, check NEO_RGB vs NEO_GRB setting

### Web Interface Not Accessible
- Check LCD for displayed IP address
- Verify device is on same WiFi network
- HOME_SSID and HOME_PASSWORD must be correct
- Serial monitor shows: "Connected! IP address: X.X.X.X"
- Try accessing from browser: `http://[IP_ADDRESS]`

### CSV Files Corrupted
- Data sanitization removes pipe characters from SSIDs/names
- Check serial monitor for "ERROR:" messages during parsing
- Validation rejects invalid MAC addresses or RSSI values
- If corruption persists, check C5 serial output for malformed messages

## Features Summary

### ✅ Working Features
- ✓ Dual-band WiFi scanning (2.4GHz + 5GHz)
- ✓ Bluetooth Low Energy (BLE) device scanning
- ✓ GPS coordinate acquisition (NEO-6M on C5)
- ✓ Real-time LCD display with stats
- ✓ NeoPixel GPS status indicator (red/green pulsing)
- ✓ SD card CSV storage (WiGLE format v1.6)
- ✓ Web interface for file download/management
- ✓ Delete individual or all CSV files
- ✓ MAC address whitelist (exclude own devices)
- ✓ Data validation and sanitization
- ✓ Unique device counting during recording
- ✓ Boot button start/stop control
- ✓ Serial message protocol with validation

### 🔧 Configuration Options
- Home WiFi credentials for web server
- Device whitelist (MAC addresses to exclude)
- Pin definitions in config.h
- Display update intervals
- GPS validation thresholds

### 📊 Display Modes
- **Recording**: Shows unique device counts (MACs seen once)
- **Idle**: Shows total detection counts (all signal readings)
- **Web Interface**: File management, downloads, device stats

## Future Enhancements

- [ ] Battery level monitoring and display
- [ ] Real-time map visualization via web interface
- [ ] Export statistics (devices per hour, heatmaps)
- [ ] Multi-session CSV merging
- [ ] Configurable scan intervals
- [ ] BLE manufacturer data parsing
- [ ] WiFi 6 (802.11ax) support
- [ ] Offline tile-based maps
- [ ] Cloud sync for multi-device wardiving

## Known Issues

- GPS may take 30-60s for cold start fix
- Serial buffer overflow possible with dense WiFi environments
- SD card write speed limits max scan rate
- Some WiFi capabilities may still contain corruption in dense areas
- Web interface requires same network access

## Project Structure
```
wigle/
├── README.md                     # This file
├── QUICKSTART.md                 # Quick setup guide
├── WIRING.md                     # Detailed wiring diagrams
├── LIBRARIES.md                  # Library installation guide
├── PROJECT.md                    # Project overview
├── WiggleCsv.txt                # WiGLE format specification
├── config.h                      # Shared pin/config definitions
├── wardriver_c6_master/
│   ├── wardriver_c6_master.ino  # Master device code
│   └── config.h                 # Config copy (symlinked)
└── wardriver_c5_slave/
    ├── wardriver_c5_slave.ino   # Slave device code
    └── config.h                 # Config copy (symlinked)
```

## Credits

- **WiGLE.net** - Network database and CSV format specification
- **ESP32 Arduino Core** by Espressif Systems
- **Arduino_GFX** by Moon On Our Nation (display driver)
- **Adafruit NeoPixel** by Adafruit (RGB LED library)
- **TinyGPS++** by Mikal Hart (GPS parsing)

## License

This project is provided as-is for educational and wardriving purposes. 

**Important Notes:**
- Ensure compliance with local laws regarding WiFi/Bluetooth scanning
- Respect privacy - use whitelist to exclude your own devices
- WiGLE data is public - don't upload sensitive network information
- GPS coordinates are included in uploads

## Support & Debugging

**For issues:**
1. Check wiring against pin tables in this README
2. Verify library versions (Arduino IDE Library Manager)
3. Monitor Serial output (115200 baud) for detailed debugging
4. Check SD card: FAT32 format, proper CS pin (GPIO 7)
5. GPS fix: NeoPixel green = working, red = no fix
6. Web interface: LCD shows IP address when connected

**Serial Debugging Output:**
- C6 shows: WiFi OK, BLE OK, GPS Update messages
- C5 shows: WiFi scanning, BLE scanning, GPS status
- Enable detailed logging by uncommenting debug Serial.println() calls

---

**Version**: 2.0  
**Last Updated**: October 2025  
**Compatible with**: WiGLE CSV Format v1.6  
**Hardware**: ESP32-C6 (Waveshare) + ESP32-C5 DevKit + NEO-6M GPS

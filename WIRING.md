# Wardriver Wiring Diagram

## Power Distribution
```
USB/18650 → 3.3V Regulator → 3.3V Rail
                           ↓
                          GND Rail

3.3V Rail connects to:
- ESP32-C6 3.3V
- ESP32-C5 3.3V
- NEO-6M GPS VCC

GND Rail connects to:
- ESP32-C6 GND
- ESP32-C5 GND  
- NEO-6M GPS GND
```

## ESP32-C6 to ESP32-C5 Serial Communication
```
ESP32-C6 GPIO 0 (RX) ←→ ESP32-C5 GPIO 4 (TX)
ESP32-C6 GPIO 1 (TX) ←→ ESP32-C5 GPIO 5 (RX)

Baud rate: 115200
```

## NEO-6M GPS to ESP32-C6
```
ESP32-C6 GPIO 2 (RX) ←→ NEO-6M TX
ESP32-C6 GPIO 3 (TX) ←→ NEO-6M RX

Baud rate: 9600
Uses SoftwareSerial library
```

## ESP32-C6 Waveshare Board (Built-in Connections)
```
The following are built-in to the Waveshare board:
- LCD Display (SPI)
- microSD Card Reader (SPI)
- Boot Button (GPIO 9)

If your board differs, verify these pin assignments:
- LCD_CS:   GPIO 10
- LCD_DC:   GPIO 8
- LCD_RST:  GPIO 14
- LCD_BL:   GPIO 2
- SD_CS:    GPIO 21
- SPI_SCK:  GPIO 4
- SPI_MOSI: GPIO 6
- SPI_MISO: GPIO 5
```

## Complete Protoboard Layout
```
         ┌────────────────────────────────┐
         │     USB or 18650 Battery       │
         └───────────┬────────────────────┘
                     │
                ┌────▼─────┐
                │  3.3V    │
                │Regulator │
                └────┬─────┘
         ┌───────────┴──────────┬──────────┐
         │                      │          │
    ┌────▼────┐           ┌────▼────┐ ┌──▼──┐
    │ ESP32-  │◄─Serial──►│ ESP32-  │ │NEO  │
    │   C6    │           │   C5    │◄┤-6M  │
    │(Master) │           │ (Slave) │ │GPS  │
    └────┬────┘           └─────────┘ └─────┘
         │
    ┌────▼────┐
    │  1.47"  │
    │   LCD   │
    └─────────┘
         │
    ┌────▼────┐
    │ microSD │
    │  Card   │
    └─────────┘
```

## Pin Summary Table

### ESP32-C6 (Master)
| GPIO | Function | Connects To |
|------|----------|-------------|
| 0    | Serial1 RX | C5 GPIO 4 (TX) |
| 1    | Serial1 TX | C5 GPIO 5 (RX) |
| 2    | GPS RX (SoftwareSerial) | NEO-6M TX |
| 3    | GPS TX (SoftwareSerial) | NEO-6M RX |
| 4    | SD CS | SD Card |
| 5    | SPI MISO | LCD & SD Card |
| 6    | SPI MOSI | LCD & SD Card |
| 7    | SPI SCK | LCD & SD Card |
| 8    | NeoPixel | WS2812B RGB LED |
| 9    | Boot Button | Built-in Button |
| 14   | LCD CS | Waveshare LCD |
| 15   | LCD DC | Waveshare LCD |
| 21   | LCD RST | Waveshare LCD |
| 22   | LCD Backlight | Waveshare LCD |

### ESP32-C5 (Slave)
| GPIO | Function | Connects To |
|------|----------|-------------|
| 4    | Serial1 TX | C6 GPIO 0 (RX) |
| 5    | Serial1 RX | C6 GPIO 1 (TX) |

### NEO-6M GPS
| Pin | Connects To |
|-----|-------------|
| VCC | 3.3V (from C6) |
| GND | GND Rail |
| TX  | C6 GPIO 2 (RX) |
| RX  | C6 GPIO 3 (TX) |

## Important Notes

1. **Serial Crossover**: TX always connects to RX and vice versa
2. **Common Ground**: All devices must share a common ground
3. **Power**: Ensure 3.3V regulator can handle all devices (~500mA minimum)
4. **GPS Antenna**: Position GPS with clear view of sky
5. **SD Card**: Format as FAT32 before use
6. **USB Programming**: Both boards can be programmed without disconnecting serial wires
7. **GPS on C6**: NEO-6M uses SoftwareSerial on C6 (GPIO 2/3) to avoid UART conflicts

## Testing Checklist

- [ ] 3.3V present on all VCC pins
- [ ] All grounds connected
- [ ] Serial crossover correct (TX→RX, RX→TX)
- [ ] GPS LED blinking (indicates searching for satellites)
- [ ] LCD backlight on
- [ ] SD card detected on boot
- [ ] Serial monitor shows communication between devices
- [ ] GPS fix acquired (may take 30-60 seconds outdoors)

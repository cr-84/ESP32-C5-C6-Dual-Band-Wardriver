#ifndef CONFIG_H
#define CONFIG_H

// ===== Hardware Pin Definitions =====

// C6 Master - Waveshare ESP32-C6 1.47" LCD (based on hardware chart)
#define C6_BOOT_BUTTON 9        // Boot button for start/stop recording
#define C6_LCD_CS      14       // LCD_CS (IO14)
#define C6_LCD_DC      15       // LCD_DC (IO15) 
#define C6_LCD_RST     21       // LCD_RST (IO21)
#define C6_LCD_BL      22       // LCD_BL (IO22)
#define C6_SD_CS       4        // SD_CS (IO4)
#define C6_SPI_SCK     7        // LCD_CLK/SD_SCLK (IO7)
#define C6_SPI_MOSI    6        // LCD_DIN/SD_MOSI (IO6)
#define C6_SPI_MISO    5        // SD_MISO (IO5)

// Serial Communication between C6 and C5
#define C6_SERIAL_RX   0        // RX - Connect to C5 TX (GPIO 4)
#define C6_SERIAL_TX   1        // TX - Connect to C5 RX (GPIO 5)
#define SERIAL_BAUD    115200   // Serial baud rate for C6<->C5 communication

// GPS on C6 Master - SoftwareSerial on GPIO 2/3
#define C6_GPS_RX      2        // RX - Connect to GPS TX
#define C6_GPS_TX      3        // TX - Connect to GPS RX  
#define C6_GPS_BAUD    9600     // NEO-6M default baud rate

// C5 Configuration
#define C5_SERIAL_RX   5        // RX - Connect to C6 TX (GPIO 1)
#define C5_SERIAL_TX   4        // TX - Connect to C6 RX (GPIO 0)


// ===== Communication Protocol =====
#define MSG_START_CHAR     '{'
#define MSG_END_CHAR       '}'
#define MSG_DELIM          '|'

// Message types from C5 to C6
#define MSG_TYPE_WIFI      'W'
#define MSG_TYPE_BLE       'B'
#define MSG_TYPE_GPS       'G'
#define MSG_TYPE_STATUS    'S'

// Message format examples:
// WiFi: {W|MAC|SSID|RSSI|Channel|Freq|Capabilities}
// BLE:  {B|MAC|Name|RSSI|Capabilities|MfgrId}
// GPS:  {G|Lat|Lon|Alt|Accuracy|Satellites}
// Status: {S|2.4GHz_Count|5GHz_Count}

// ===== Wigle CSV Format =====
#define WIGLE_VERSION "WigleWifi-1.6"
#define WIGLE_APP_RELEASE "1.0"
#define WIGLE_MODEL "ESP32-C6-C5"
#define WIGLE_RELEASE "1.0.0"
#define WIGLE_DEVICE "wardriver"
#define WIGLE_DISPLAY "1.47in-LCD"
#define WIGLE_BOARD "ESP32-C6"
#define WIGLE_BRAND "Waveshare"
#define WIGLE_STAR "Sol"
#define WIGLE_BODY "3"
#define WIGLE_SUBBODY "0"

// ===== Configuration =====
#define MAX_SSID_LENGTH    32
#define MAX_MAC_LENGTH     18
#define MAX_CAP_LENGTH     64
#define SCAN_DELAY_MS      100   // Continuous scanning with minimal delay
#define WIFI_CONNECT_TIMEOUT 10000
#define MAX_WHITELIST      20

// LCD Display Settings
#define LCD_WIDTH          172
#define LCD_HEIGHT         320
#define LCD_ROTATION       1
#define TEXT_SIZE          2
#define LCD_BACKGROUND     0x0000  // Black
#define LCD_TEXT_COLOR     0xFFFF  // White
#define LCD_HIGHLIGHT      0x07E0  // Green

// File Settings
#define MAX_FILENAME       64
#define CSV_BUFFER_SIZE    512

#endif // CONFIG_H

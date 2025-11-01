/*
 * ESP32-C6 Wardriver Master
 * 
 * Hardware: Waveshare ESP32-C6 with 1.47" LCD and microSD
 * 
 * Responsibilities:
 * - LCD display of stats
 * - SD card CSV storage (WiGLE format)
 * - Web server for file download/management
 * - Boot button start/stop control
 * - GPS data acquisition from NEO-6M
 * - Receive WiFi/BLE data from C5 slave via serial
 * 
 * NOTE: ESP32-C6 does NOT support the BLE Arduino library, so all Bluetooth
 * scanning is handled by the C5 slave and sent via serial to this master.
 */

#include <WiFi.h>
#include <WebServer.h>
#include <SPI.h>
#include <SD.h>
#include <Arduino_GFX_Library.h>
#include <Adafruit_NeoPixel.h>
#include <TinyGPS++.h>
#include <set>  // For tracking unique devices
// BLE not supported on ESP32-C6, handled by C5 slave
#include "config.h"

// ===== GPS =====
TinyGPSPlus gps;
// Use EspSoftwareSerial for GPS to avoid UART conflict
#include <SoftwareSerial.h>
SoftwareSerial gpsSerial;

// ===== Display Setup =====
// Using Arduino_GFX for ESP32-C6 compatibility
// ST7789 1.47" 172x320 IPS display (Waveshare variant)
Arduino_DataBus *bus = new Arduino_ESP32SPI(C6_LCD_DC, C6_LCD_CS, C6_SPI_SCK, C6_SPI_MOSI, C6_SPI_MISO);
Arduino_GFX *gfx = new Arduino_ST7789(bus, C6_LCD_RST, 1 /* rotation */, true /* IPS */, 172 /* width */, 320 /* height */, 34 /* col_offset1 */, 0 /* row_offset1 */, 34 /* col_offset2 */, 0 /* row_offset2 */);

// ===== NeoPixel Setup =====
#define NEOPIXEL_PIN 8
#define NEOPIXEL_COUNT 1
// WS2812B-0807 datasheet check - try RGB order instead of GRB
Adafruit_NeoPixel pixel(NEOPIXEL_COUNT, NEOPIXEL_PIN, NEO_RGB + NEO_KHZ800);

// ===== Configuration =====
// TODO: Replace with your actual WiFi credentials before uploading!
const char* HOME_SSID = "YourHomeWiFi";                 // Your home WiFi network name
const char* HOME_PASSWORD = "YourWiFiPassword";         // Your home WiFi password
String WHITELIST_MACS = "";  // Comma-separated MAC addresses to exclude from CSV (e.g., "AA:BB:CC:DD:EE:FF,11:22:33:44:55:66")

// ===== Global Objects =====
File csvFile;
WebServer server(80);

// ===== State Variables =====
bool recording = false;
bool buttonPressed = false;
unsigned long lastButtonPress = 0;
unsigned long sessionStartTime = 0;
String sessionStartDateTime = "";
String currentFilename = "";

// GPS Data
float currentLat = 0.0;
float currentLon = 0.0;
float currentAlt = 0.0;
float currentAccuracy = 0.0;
int gpsSatellites = 0;
bool gpsValid = false;

// Counters
uint32_t wifi24Count = 0;
uint32_t wifi5Count = 0;
uint32_t bleCount = 0;
uint32_t totalNetworks = 0;

// Unique device tracking (for display during recording)
std::set<String> uniqueWiFi24;
std::set<String> uniqueWiFi5;
std::set<String> uniqueBLE;

// Serial message buffer
String serialBuffer = "";

// ===== Function Declarations =====
void setupDisplay();
void setupSD();
void setupWebServer();
void updateDisplay();
void updateNeoPixel();
void handleButton();
void startRecording();
void stopRecording();
void processSerialData();
void updateGPS();
void writeToCSV(String data);
void createNewCSVFile();
void writeCSVHeader();
void handleRoot();
void handleDownload();
void handleDelete();
void handleDeleteAll();
void handleNotFound();
String listCSVFiles();
bool isWhitelisted(String mac);
String getTimestamp();

// ===== Setup =====
void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(1000);
    Serial.println("\n=== ESP32-C6 Wardriver Master ===");
    
    Serial1.begin(SERIAL_BAUD, SERIAL_8N1, C6_SERIAL_RX, C6_SERIAL_TX);
    
    gpsSerial.begin(C6_GPS_BAUD, SWSERIAL_8N1, C6_GPS_RX, C6_GPS_TX, false);
    
    pinMode(C6_BOOT_BUTTON, INPUT_PULLUP);
    
    pixel.begin();
    pixel.setBrightness(128);
    pixel.setPixelColor(0, pixel.Color(0, 0, 0));
    pixel.show();
    
    setupDisplay();
    
    gfx->fillScreen(BLACK);
    gfx->setCursor(80, 60);
    gfx->setTextColor(GREEN);
    gfx->setTextSize(2);
    gfx->println("Wardriver");
    gfx->setCursor(80, 85);
    gfx->setTextSize(1);
    gfx->setTextColor(CYAN);
    gfx->println("Initializing...");
    
    setupSD();
    delay(500);
    
    // Setup web server for CSV downloads
    gfx->setCursor(80, 100);
    gfx->println("Starting web server...");
    setupWebServer();
    delay(500);
    
    gfx->fillScreen(BLACK);
    gfx->setCursor(60, 70);
    gfx->setTextSize(2);
    gfx->setTextColor(GREEN);
    gfx->println("Ready!");
    gfx->setCursor(40, 95);
    gfx->setTextSize(1);
    gfx->setTextColor(YELLOW);
    gfx->println("Press BOOT to start");
    Serial.println("Setup complete! Waiting for button press...");
    delay(2000);
    
    updateDisplay();
}

// ===== Main Loop =====
void loop() {
    handleButton();
    updateNeoPixel();
    
    // Always update GPS
    updateGPS();
    
    // Handle web server requests
    server.handleClient();
    
    // Process serial data from C5 (WiFi/BLE)
    processSerialData();
    
    if (recording) {
        updateDisplay();
    } else {
        // Update display less frequently when not recording (every 2 seconds)
        static unsigned long lastIdleUpdate = 0;
        if (millis() - lastIdleUpdate > 2000) {
            updateDisplay();
            lastIdleUpdate = millis();
        }
    }
    
    delay(10);
}

// ===== Display Functions =====
void setupDisplay() {
    Serial.println("Initializing LCD...");
    Serial.print("LCD_BL Pin: ");
    Serial.println(C6_LCD_BL);
    Serial.print("LCD_CS Pin: ");
    Serial.println(C6_LCD_CS);
    Serial.print("LCD_DC Pin: ");
    Serial.println(C6_LCD_DC);
    Serial.print("LCD_RST Pin: ");
    Serial.println(C6_LCD_RST);
    
    pinMode(C6_LCD_BL, OUTPUT);
    digitalWrite(C6_LCD_BL, HIGH);
    Serial.println("Backlight ON");
    
    gfx->begin();
    Serial.println("GFX begun");
    
    // Rotation already set in constructor
    Serial.println("Rotation: 1 (landscape)");
    
    Serial.print("Display width: ");
    Serial.println(gfx->width());
    Serial.print("Display height: ");
    Serial.println(gfx->height());
    
    gfx->fillScreen(BLACK);
    Serial.println("Screen cleared - LCD setup complete");
}

void updateDisplay() {
    static unsigned long lastUpdate = 0;
    if (millis() - lastUpdate < 2000) return;  // Update every 2 seconds instead of 1
    lastUpdate = millis();
    
    gfx->fillScreen(BLACK);
    gfx->setTextSize(1);  // Smaller text for landscape layout
    
    // Header - Top Left (moved down 10px)
    gfx->setCursor(5, 15);
    gfx->setTextColor(CYAN);
    gfx->println("WARDRIVER v1.0");
    
    // Status - Top Right
    gfx->setCursor(180, 5);
    if (recording) {
        gfx->setTextColor(GREEN);
        gfx->print("REC");
        unsigned long elapsed = (millis() - sessionStartTime) / 1000;
        gfx->setCursor(180, 15);
        gfx->setTextColor(WHITE);
        gfx->print(elapsed / 3600);
        gfx->print("h ");
        gfx->print((elapsed % 3600) / 60);
        gfx->print("m");
    } else {
        gfx->setTextColor(RED);
        gfx->println("STOP");
        gfx->setCursor(180, 15);
        gfx->setTextColor(YELLOW);
        gfx->println("BOOT=GO");
    }
    
    // Left Column - WiFi Stats
    gfx->setCursor(5, 30);
    gfx->setTextColor(WHITE);
    gfx->println("--- WiFi ---");
    gfx->setCursor(5, 45);
    gfx->print("2.4GHz: ");
    if (recording) {
        gfx->println(uniqueWiFi24.size());  // Show unique count when recording
    } else {
        gfx->println(wifi24Count);  // Show total count when idle
    }
    gfx->setCursor(5, 60);
    gfx->print(" 5GHz: ");
    if (recording) {
        gfx->println(uniqueWiFi5.size());  // Show unique count when recording
    } else {
        gfx->println(wifi5Count);  // Show total count when idle
    }
    
    // Middle Column - Bluetooth Stats
    gfx->setCursor(110, 30);
    gfx->println("-- Bluetooth --");
    gfx->setCursor(110, 45);
    gfx->print("Devices: ");
    if (recording) {
        gfx->println(uniqueBLE.size());  // Show unique count when recording
    } else {
        gfx->println(bleCount);  // Show total count when idle
    }
    
    // Right Column - GPS Status
    gfx->setCursor(210, 30);
    gfx->println("--- GPS ---");
    gfx->setCursor(210, 45);
    if (gpsValid) {
        gfx->setTextColor(GREEN);
        gfx->print(gpsSatellites);
        gfx->println(" sats");
        gfx->setCursor(210, 60);
        gfx->setTextColor(WHITE);
        gfx->print(currentLat, 4);
        gfx->setCursor(210, 75);
        gfx->print(currentLon, 4);
    } else {
        gfx->setTextColor(RED);
        gfx->println("NO FIX");
    }
    
    // Bottom Bar - Total Networks (safe area, not touching bottom edge)
    gfx->fillRect(0, 130, 320, 20, BLUE);
    gfx->setCursor(5, 133);
    gfx->setTextSize(2);
    gfx->setTextColor(YELLOW);
    gfx->print("TOTAL: ");
    gfx->print(totalNetworks);
}

void updateNeoPixel() {
    static unsigned long lastPulse = 0;
    static int brightness = 0;
    static int direction = 5;
    static bool lastDebugState = false;
    static unsigned long lastDebugTime = 0;
    
    if (millis() - lastPulse < 20) return; // Update every 20ms for smooth pulse
    lastPulse = millis();
    
    brightness += direction;
    if (brightness >= 255 || brightness <= 0) {
        direction = -direction;
    }
    
    // Enhanced GPS validation - be more lenient with coordinates
    bool actualGpsValid = (gpsSatellites >= 3 && currentLat != 0.0 && currentLon != 0.0);
    
    // Also consider GPS valid if we have reasonable coordinates (not exactly 0)
    if (!actualGpsValid && gpsSatellites >= 3) {
        actualGpsValid = (abs(currentLat) > 0.001 && abs(currentLon) > 0.001);
    }
    
    // Debug output every 5 seconds or when state changes
    if (millis() - lastDebugTime > 5000 || lastDebugState != actualGpsValid) {
        Serial.print("NeoPixel DEBUG: sats=");
        Serial.print(gpsSatellites);
        Serial.print(" lat=");
        Serial.print(currentLat, 8);
        Serial.print(" lon=");
        Serial.print(currentLon, 8);
        Serial.print(" gpsValid=");
        Serial.print(gpsValid);
        Serial.print(" actualValid=");
        Serial.print(actualGpsValid);
        Serial.print(" => ");
        Serial.println(actualGpsValid ? "GREEN" : "RED");
        lastDebugState = actualGpsValid;
        lastDebugTime = millis();
    }
    
    // Use the enhanced validation for NeoPixel
    if (actualGpsValid) {
        // Green pulse when GPS has fix
        pixel.setPixelColor(0, pixel.Color(0, brightness, 0));
    } else {
        // Red pulse when no GPS fix
        pixel.setPixelColor(0, pixel.Color(brightness, 0, 0));
    }
    pixel.show();
}

// ===== SD Card Functions =====
void setupSD() {
    Serial.println("Initializing SD card...");
    Serial.print("SD_CS Pin: ");
    Serial.println(C6_SD_CS);
    Serial.print("SPI SCK: ");
    Serial.println(C6_SPI_SCK);
    Serial.print("SPI MISO: ");
    Serial.println(C6_SPI_MISO);
    Serial.print("SPI MOSI: ");
    Serial.println(C6_SPI_MOSI);
    
    SPI.begin(C6_SPI_SCK, C6_SPI_MISO, C6_SPI_MOSI, C6_SD_CS);
    
    if (!SD.begin(C6_SD_CS, SPI)) {
        gfx->println("SD Card FAILED!");
        Serial.println("SD Card initialization failed!");
        Serial.println("Check:");
        Serial.println("  1. SD card inserted?");
        Serial.println("  2. SD card formatted FAT32?");
        Serial.println("  3. Wiring correct?");
        Serial.println("Continuing without SD...");
        delay(3000);
        return;
    }
    
    gfx->println("SD Card OK");
    Serial.println("SD Card initialized successfully");
    
    uint64_t cardSize = SD.cardSize() / (1024 * 1024);
    Serial.printf("SD Card Size: %lluMB\n", cardSize);
}

void createNewCSVFile() {
    char filename[32];
    sprintf(filename, "/wigle_%lu.csv", millis());
    currentFilename = String(filename);
    
    Serial.print("Attempting to create CSV file: ");
    Serial.println(currentFilename);
    
    // Check if SD card is available
    if (!SD.exists("/")) {
        Serial.println("ERROR: SD card not accessible!");
        return;
    }
    
    csvFile = SD.open(currentFilename, FILE_WRITE);
    if (csvFile) {
        Serial.println("CSV file opened successfully, writing header...");
        writeCSVHeader();
        csvFile.close();
        Serial.println("Created CSV: " + currentFilename);
        
        // Verify file was created
        if (SD.exists(currentFilename)) {
            Serial.println("Verified CSV file exists on SD card");
        } else {
            Serial.println("ERROR: CSV file not found after creation!");
        }
    } else {
        Serial.println("ERROR: Failed to create CSV file - SD card may be full or corrupted!");
        currentFilename = "";
    }
}

void writeCSVHeader() {
    if (!csvFile) return;
    
    // Pre-header
    csvFile.print(WIGLE_VERSION);
    csvFile.print(",appRelease=");
    csvFile.print(WIGLE_APP_RELEASE);
    csvFile.print(",model=");
    csvFile.print(WIGLE_MODEL);
    csvFile.print(",release=");
    csvFile.print(WIGLE_RELEASE);
    csvFile.print(",device=");
    csvFile.print(WIGLE_DEVICE);
    csvFile.print(",display=");
    csvFile.print(WIGLE_DISPLAY);
    csvFile.print(",board=");
    csvFile.print(WIGLE_BOARD);
    csvFile.print(",brand=");
    csvFile.print(WIGLE_BRAND);
    csvFile.print(",star=");
    csvFile.print(WIGLE_STAR);
    csvFile.print(",body=");
    csvFile.print(WIGLE_BODY);
    csvFile.print(",subBody=");
    csvFile.println(WIGLE_SUBBODY);
    
    // Header
    csvFile.println("MAC,SSID,AuthMode,FirstSeen,Channel,Frequency,RSSI,CurrentLatitude,CurrentLongitude,AltitudeMeters,AccuracyMeters,RCOIs,MfgrId,Type");
}

void writeToCSV(String data) {
    if (currentFilename.length() == 0) {
        Serial.println("ERROR: No CSV file open for writing!");
        return;
    }
    
    csvFile = SD.open(currentFilename, FILE_APPEND);
    if (csvFile) {
        csvFile.println(data);
        csvFile.close();
        // Serial.println("Wrote to CSV: " + data.substring(0, 30) + "...");  // Debug line
    } else {
        Serial.print("ERROR: Failed to open CSV file for writing: ");
        Serial.println(currentFilename);
    }
}

// ===== Button Handling =====
void handleButton() {
    bool buttonState = !digitalRead(C6_BOOT_BUTTON);
    
    if (buttonState && !buttonPressed && (millis() - lastButtonPress > 500)) {
        buttonPressed = true;
        lastButtonPress = millis();
        
        if (recording) {
            stopRecording();
        } else {
            startRecording();
        }
    }
    
    if (!buttonState) {
        buttonPressed = false;
    }
}

void startRecording() {
    recording = true;
    sessionStartTime = millis();
    sessionStartDateTime = getTimestamp();  // Capture start date/time
    
    Serial.print("Recording started at: ");
    Serial.println(sessionStartDateTime);
    Serial.print("GPS Status - Valid: ");
    Serial.print(gpsValid ? "YES" : "NO");
    Serial.print(" | Sats: ");
    Serial.print(gpsSatellites);
    Serial.print(" | Lat: ");
    Serial.print(currentLat, 6);
    Serial.print(" Lon: ");
    Serial.println(currentLon, 6);
    
    // Reset counters
    wifi24Count = 0;
    wifi5Count = 0;
    bleCount = 0;
    totalNetworks = 0;
    
    // Clear unique device tracking sets
    uniqueWiFi24.clear();
    uniqueWiFi5.clear();
    uniqueBLE.clear();
    
    createNewCSVFile();
    
    Serial.println("Sending START command to C5");
    Serial1.println("{CMD|START}");  // Tell C5 to start
    updateDisplay();
}

void stopRecording() {
    recording = false;
    
    Serial.println("Recording stopped");
    Serial1.println("{CMD|STOP}");  // Tell C5 to stop
    
    updateDisplay();
    
    // Show save confirmation
    gfx->fillScreen(BLACK);
    gfx->setCursor(10, 10);
    gfx->setTextColor(GREEN);
    gfx->setTextSize(2);
    gfx->println("Session Saved!");
    gfx->println("");
    gfx->setTextColor(WHITE);
    gfx->print("Networks: ");
    gfx->println(totalNetworks);
    delay(3000);
    updateDisplay();
}

// ===== GPS Functions =====
void updateGPS() {
    static unsigned long lastGPSDebug = 0;
    static int bytesReceived = 0;
    
    while (gpsSerial.available() > 0) {
        char c = gpsSerial.read();
        bytesReceived++;
        gps.encode(c);
        
        if (gps.location.isUpdated()) {
            currentLat = gps.location.lat();
            currentLon = gps.location.lng();
            currentAlt = gps.altitude.meters();
            gpsSatellites = gps.satellites.value();
            
            // Estimate accuracy based on HDOP
            if (gps.hdop.isValid()) {
                currentAccuracy = gps.hdop.hdop() * 5.0;
            } else {
                currentAccuracy = 50.0;
            }
            
            // Update GPS valid flag
            gpsValid = (gpsSatellites >= 3 && currentLat != 0.0 && currentLon != 0.0);
            
            Serial.print("GPS FIX! Lat: ");
            Serial.print(currentLat, 6);
            Serial.print(" Lon: ");
            Serial.print(currentLon, 6);
            Serial.print(" Sats: ");
            Serial.print(gpsSatellites);
            Serial.print(" Valid: ");
            Serial.println(gpsValid ? "YES" : "NO");
        }
    }
    
    // Debug output every 10 seconds
    if (millis() - lastGPSDebug > 10000) {
        Serial.println("\n========== GPS STATUS ==========");
        Serial.print("GPS bytes received in last 10s: ");
        Serial.println(bytesReceived);
        Serial.print("Chars processed: ");
        Serial.println(gps.charsProcessed());
        Serial.print("Valid sentences: ");
        Serial.println(gps.passedChecksum());
        Serial.print("Failed checksums: ");
        Serial.println(gps.failedChecksum());
        Serial.print("Current location: ");
        Serial.print(currentLat, 6);
        Serial.print(", ");
        Serial.println(currentLon, 6);
        Serial.println("================================");
        bytesReceived = 0;
        lastGPSDebug = millis();
    }
}

// ===== Serial Communication =====
void processSerialData() {
    static unsigned long lastDebug = 0;
    static int messagesReceived = 0;
    static int bytesReceived = 0;
    
    while (Serial1.available()) {
        char c = Serial1.read();
        bytesReceived++;
        
        if (c == MSG_START_CHAR) {
            serialBuffer = "";
        } else if (c == MSG_END_CHAR) {
            if (serialBuffer.length() > 0) {
                messagesReceived++;
                Serial.print("RX: ");
                Serial.println(serialBuffer);
                parseMessage(serialBuffer);
            }
            serialBuffer = "";
        } else if (serialBuffer.length() < 200) {  // Prevent buffer overflow
            serialBuffer += c;
        } else {
            Serial.println("ERROR: Serial buffer overflow, resetting");
            serialBuffer = "";
        }
    }
    
    // Debug output every 5 seconds
    if (millis() - lastDebug > 5000) {
        Serial.print("Serial1: Bytes=");
        Serial.print(bytesReceived);
        Serial.print(" Messages=");
        Serial.println(messagesReceived);
        messagesReceived = 0;
        bytesReceived = 0;
        lastDebug = millis();
    }
}

void parseMessage(String msg) {
    // Validate basic message structure
    if (msg.length() < 3) {
        Serial.println("ERROR: Message too short");
        return;
    }
    
    // Check for minimum delimiters based on message type
    int pipeCount = 0;
    for (int i = 0; i < msg.length(); i++) {
        if (msg.charAt(i) == '|') pipeCount++;
    }
    
    char type = msg.charAt(0);
    
    // Validate message type and delimiter count
    bool validMessage = false;
    if (type == MSG_TYPE_WIFI && pipeCount >= 6) validMessage = true;
    else if (type == MSG_TYPE_BLE && pipeCount >= 5) validMessage = true;
    else if (type == MSG_TYPE_GPS && pipeCount >= 5) validMessage = true;
    else if (type == MSG_TYPE_STATUS && pipeCount >= 2) validMessage = true;
    
    if (!validMessage) {
        Serial.print("ERROR: Invalid message - Type: ");
        Serial.print(type);
        Serial.print(" Pipes: ");
        Serial.print(pipeCount);
        Serial.print(" Msg: ");
        Serial.println(msg);
        return;
    }
    
    Serial.print("Parsing valid message type: ");
    Serial.println(type);
    
    if (type == MSG_TYPE_WIFI) {
        // Format: W|MAC|SSID|RSSI|Channel|Freq|Capabilities (6 delimiters, 7 fields)
        int idx[6];
        idx[0] = msg.indexOf('|');
        for (int i = 1; i < 6; i++) {
            idx[i] = msg.indexOf('|', idx[i-1] + 1);
        }
        
        // Validate all delimiters found
        for (int i = 0; i < 6; i++) {
            if (idx[i] == -1) {
                Serial.print("ERROR: WiFi missing delimiter ");
                Serial.print(i);
                Serial.print(" in: ");
                Serial.println(msg);
                return;
            }
        }
        
        String mac = msg.substring(idx[0] + 1, idx[1]);
        String ssid = msg.substring(idx[1] + 1, idx[2]);
        String rssi = msg.substring(idx[2] + 1, idx[3]);
        String channel = msg.substring(idx[3] + 1, idx[4]);
        String freq = msg.substring(idx[4] + 1, idx[5]);
        String capabilities = msg.substring(idx[5] + 1);
        
        // Validate MAC address format
        if (mac.length() != 17) {
            Serial.print("ERROR: Invalid MAC: ");
            Serial.println(mac);
            return;
        }
        
        // Validate RSSI range
        int rssiVal = rssi.toInt();
        if (rssiVal > 0 || rssiVal < -100) {
            Serial.print("ERROR: Invalid RSSI: ");
            Serial.println(rssiVal);
            return;
        }
        
        Serial.print("WiFi OK: ");
        Serial.print(mac);
        Serial.print(" [");
        Serial.print(ssid);
        Serial.print("] ");
        Serial.println(rssiVal);
        
        // Check whitelist
        if (isWhitelisted(mac)) return;
        
        // Clean SSID for CSV compatibility
        String cleanSSID = ssid;
        cleanSSID.replace(",", " ");
        cleanSSID.replace("\"", "'");
        cleanSSID.replace("\n", "");
        cleanSSID.replace("\r", "");
        if (cleanSSID.length() > 32) {
            cleanSSID = cleanSSID.substring(0, 32);
        }
        
        // Build clean CSV line for WiGLE format
        // MAC,SSID,AuthMode,FirstSeen,Channel,Frequency,RSSI,CurrentLatitude,CurrentLongitude,AltitudeMeters,AccuracyMeters,RCOIs,MfgrId,Type
        String csvLine = mac + "," + cleanSSID + "," + capabilities + "," + getTimestamp() + "," + 
                        channel + "," + freq + "," + rssi + "," + String(currentLat, 8) + "," +
                        String(currentLon, 8) + "," + String(currentAlt, 2) + "," + 
                        String(currentAccuracy, 2) + ",,,WIFI";
        
        // Only write to CSV if recording is active
        if (recording) {
            writeToCSV(csvLine);
        }
        
        // Update counters (total counts)
        int freqInt = freq.toInt();
        if (freqInt > 0 && freqInt < 3000) {
            wifi24Count++;
            uniqueWiFi24.insert(mac);  // Track unique MAC
        } else if (freqInt >= 5000) {
            wifi5Count++;
            uniqueWiFi5.insert(mac);  // Track unique MAC
        }
        totalNetworks++;
        
    } else if (type == MSG_TYPE_BLE) {
        // Format: B|MAC|Name|RSSI|Capabilities|MfgrId (5 delimiters, 6 fields)
        int idx[5];
        idx[0] = msg.indexOf('|');
        for (int i = 1; i < 5; i++) {
            idx[i] = msg.indexOf('|', idx[i-1] + 1);
        }
        
        // Validate all delimiters found
        for (int i = 0; i < 5; i++) {
            if (idx[i] == -1) {
                Serial.print("ERROR: BLE missing delimiter ");
                Serial.print(i);
                Serial.print(" in: ");
                Serial.println(msg);
                return;
            }
        }
        
        String mac = msg.substring(idx[0] + 1, idx[1]);
        String name = msg.substring(idx[1] + 1, idx[2]);
        String rssi = msg.substring(idx[2] + 1, idx[3]);
        String capabilities = msg.substring(idx[3] + 1, idx[4]);
        String mfgrId = msg.substring(idx[4] + 1);
        
        // Validate MAC address format
        if (mac.length() != 17) {
            Serial.print("ERROR: Invalid BLE MAC: ");
            Serial.println(mac);
            return;
        }
        
        // Validate RSSI range
        int rssiVal = rssi.toInt();
        if (rssiVal > 0 || rssiVal < -100) {
            Serial.print("ERROR: Invalid BLE RSSI: ");
            Serial.println(rssiVal);
            return;
        }
        
        Serial.print("BLE OK: ");
        Serial.print(mac);
        if (name.length() > 0) {
            Serial.print(" [");
            Serial.print(name);
            Serial.print("]");
        }
        Serial.print(" ");
        Serial.println(rssiVal);
        
        // Check whitelist
        if (isWhitelisted(mac)) {
            Serial.println("BLE device whitelisted, skipping");
            return;
        }
        
        // Clean name for CSV compatibility
        String cleanName = name;
        cleanName.replace(",", " ");
        cleanName.replace("\"", "'");
        cleanName.replace("\n", "");
        cleanName.replace("\r", "");
        if (cleanName.length() > 32) {
            cleanName = cleanName.substring(0, 32);
        }
        
        // Build clean CSV line for BLE in WiGLE format
        // MAC,SSID,AuthMode,FirstSeen,Channel,Frequency,RSSI,CurrentLatitude,CurrentLongitude,AltitudeMeters,AccuracyMeters,RCOIs,MfgrId,Type
        
        // WiGLE BLE format per official spec at https://api.wigle.net/csvFormat.html
        // - Capabilities: "Misc [LE]" for BLE devices (exactly as shown in WiGLE example)
        // - Channel: 0 for Bluetooth devices
        // - Frequency: blank (empty) or Bluetooth "Device Type" code
        // - Type: BLE for Bluetooth Low Energy devices
        String bleCapabilities = "Misc [LE]";
        String bleChannel = "0";
        String bleFrequency = "";  // Empty as per WiGLE example
        
        String csvLine = mac + "," + cleanName + "," + bleCapabilities + "," + getTimestamp() + "," + 
                        bleChannel + "," + bleFrequency + "," + rssi + "," + String(currentLat, 8) + "," +
                        String(currentLon, 8) + "," + String(currentAlt, 2) + "," + 
                        String(currentAccuracy, 2) + ",," + mfgrId + ",BT";
        
        // Only write to CSV if recording is active
        if (recording) {
            writeToCSV(csvLine);
        }
        
        bleCount++;
        uniqueBLE.insert(mac);  // Track unique MAC
        totalNetworks++;
        Serial.print("BLE Counters: BLE=");
        Serial.print(bleCount);
        Serial.print(" Unique=");
        Serial.print(uniqueBLE.size());
        Serial.print(" Total=");
        Serial.println(totalNetworks);
        
    } else if (type == MSG_TYPE_GPS) {
        // Format: G|Lat|Lon|Alt|Accuracy|Satellites (5 pipes, 6 fields)
        Serial.print("GPS Parse Debug - Full msg: '");
        Serial.print(msg);
        Serial.println("'");
        
        int idx[5];
        idx[0] = msg.indexOf('|');
        for (int i = 1; i < 5; i++) {
            idx[i] = msg.indexOf('|', idx[i-1] + 1);
        }
        
        Serial.print("Pipe positions: ");
        for (int i = 0; i < 5; i++) {
            Serial.print(idx[i]);
            Serial.print(" ");
        }
        Serial.println();
        
        if (idx[4] == -1) {
            Serial.println("GPS Parse FAILED - not enough pipes");
            return;
        }
        
        String latStr = msg.substring(idx[0] + 1, idx[1]);
        String lonStr = msg.substring(idx[1] + 1, idx[2]);
        String altStr = msg.substring(idx[2] + 1, idx[3]);
        String accStr = msg.substring(idx[3] + 1, idx[4]);
        String satStr = msg.substring(idx[4] + 1);  // Last field goes to end of string
        
        Serial.print("Parsed strings: Lat='");
        Serial.print(latStr);
        Serial.print("' Lon='");
        Serial.print(lonStr);
        Serial.print("' Alt='");
        Serial.print(altStr);
        Serial.print("' Acc='");
        Serial.print(accStr);
        Serial.print("' Sat='");
        Serial.print(satStr);
        Serial.println("'");
        
        currentLat = latStr.toFloat();
        currentLon = lonStr.toFloat();
        currentAlt = altStr.toFloat();
        currentAccuracy = accStr.toFloat();
        gpsSatellites = satStr.toInt();
        
        gpsValid = (gpsSatellites >= 3 && currentLat != 0.0 && currentLon != 0.0);
        
        Serial.print("GPS Update: ");
        Serial.print("Sats=");
        Serial.print(gpsSatellites);
        Serial.print(" Lat=");
        Serial.print(currentLat, 6);
        Serial.print(" Lon=");
        Serial.print(currentLon, 6);
        Serial.print(" => gpsValid=");
        Serial.println(gpsValid ? "TRUE" : "FALSE");
    }
}

// ===== Utility Functions =====
String getTimestamp() {
    // Simple timestamp - in production, sync with GPS time
    unsigned long t = millis() / 1000;
    char buf[32];
    sprintf(buf, "2025-10-28 %02lu:%02lu:%02lu", (t / 3600) % 24, (t / 60) % 60, t % 60);
    return String(buf);
}

// ===== Web Server Functions =====
void setupWebServer() {
    // Connect to WiFi
    Serial.print("Connecting to WiFi: ");
    Serial.println(HOME_SSID);
    
    WiFi.begin(HOME_SSID, HOME_PASSWORD);
    
    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < 20) {
        delay(500);
        Serial.print(".");
        attempts++;
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println();
        Serial.print("Connected! IP address: ");
        Serial.println(WiFi.localIP());
        
        // Setup web server routes
        server.on("/", handleRoot);
        server.on("/download", handleDownload);
        server.on("/delete", handleDelete);
        server.on("/deleteall", handleDeleteAll);
        server.onNotFound(handleNotFound);
        
        server.begin();
        Serial.println("Web server started");
    } else {
        Serial.println("\nFailed to connect to WiFi");
    }
}

void handleRoot() {
    String html = "<!DOCTYPE html><html><head>";
    html += "<title>ESP32 Wardriver - CSV Files</title>";
    html += "<style>";
    html += "body { font-family: Arial, sans-serif; margin: 20px; background: #f0f0f0; }";
    html += ".container { max-width: 800px; margin: 0 auto; background: white; padding: 20px; border-radius: 10px; box-shadow: 0 2px 10px rgba(0,0,0,0.1); }";
    html += "h1 { color: #333; text-align: center; }";
    html += ".stats { background: #e8f4fd; padding: 15px; border-radius: 5px; margin: 20px 0; }";
    html += ".file-list { margin: 20px 0; }";
    html += ".file-item { background: #f9f9f9; padding: 15px; margin: 8px 0; border-radius: 5px; display: flex; justify-content: space-between; align-items: center; border-left: 4px solid #007bff; }";
    html += ".download-btn { background: #007bff; color: white; padding: 8px 15px; text-decoration: none; border-radius: 4px; font-weight: bold; margin-right: 8px; }";
    html += ".download-btn:hover { background: #0056b3; }";
    html += ".delete-btn { background: #dc3545; color: white; padding: 8px 15px; text-decoration: none; border-radius: 4px; font-weight: bold; }";
    html += ".delete-btn:hover { background: #c82333; }";
    html += ".refresh-btn { background: #28a745; color: white; padding: 12px 24px; text-decoration: none; border-radius: 5px; display: inline-block; margin: 10px 0; font-weight: bold; }";
    html += ".file-info { flex: 1; }";
    html += ".file-name { font-size: 16px; margin-bottom: 4px; }";
    html += ".file-details { color: #666; font-size: 14px; }";
    html += ".btn-group { display: flex; gap: 8px; }";
    html += "</style>";
    html += "<script>";
    html += "function confirmDeleteAll() {";
    html += "  if (confirm('Are you sure you want to delete ALL CSV files? This action cannot be undone!')) {";
    html += "    window.location.href = '/deleteall';";
    html += "  }";
    html += "}";
    html += "</script>";
    html += "</head><body>";
    html += "<div class='container'>";
    html += "<h1>ESP32 Wardriver</h1>";
    
    // Current stats
    html += "<div class='stats'>";
    html += "<h3>ESP32 Wardriver Status</h3>";
    html += "<p><strong>Device IP:</strong> " + WiFi.localIP().toString() + "</p>";
    html += "<p><strong>WiFi Networks:</strong> " + String(wifi24Count + wifi5Count) + " (2.4GHz: " + String(wifi24Count) + ", 5GHz: " + String(wifi5Count) + ")</p>";
    html += "<p><strong>Bluetooth Devices:</strong> " + String(bleCount) + "</p>";
    html += "<p><strong>GPS Status:</strong> " + (gpsValid ? "VALID FIX (" + String(gpsSatellites) + " sats)" : "NO FIX") + "</p>";
    html += "<p><strong>Recording:</strong> ";
    html += (recording ? "ACTIVE" : "STOPPED");
    html += "</p>";
    if (recording && sessionStartDateTime.length() > 0) {
        html += "<p><strong>Recording Started:</strong> " + sessionStartDateTime + "</p>";
    }
    if (gpsValid) {
        html += "<p><strong>Location:</strong> " + String(currentLat, 6) + ", " + String(currentLon, 6) + "</p>";
    }
    if (recording && currentFilename.length() > 0) {
        html += "<p><strong>Current File:</strong> " + currentFilename + "</p>";
    }
    html += "</div>";
    
    // File listing
    html += "<h3>Available CSV Files</h3>";
    html += "<div class='btn-group'>";
    html += "<a href='/' class='refresh-btn'>Refresh</a>";
    html += "<a href='#' onclick='confirmDeleteAll()' class='delete-btn' style='background: #fd7e14; margin-left: 10px;'>Delete All Files</a>";
    html += "</div>";
    html += "<div class='file-list'>";
    html += listCSVFiles();
    html += "</div>";
    
    html += "</div></body></html>";
    
    server.send(200, "text/html", html);
}

void handleDownload() {
    if (server.hasArg("file")) {
        String filename = server.arg("file");
        
        // Security check - only allow .csv files and no path traversal
        if (filename.endsWith(".csv") && filename.indexOf("..") == -1) {
            String filepath = "/" + filename;
            
            if (SD.exists(filepath)) {
                File file = SD.open(filepath, FILE_READ);
                if (file) {
                    server.sendHeader("Content-Disposition", "attachment; filename=" + filename);
                    server.streamFile(file, "text/csv");
                    file.close();
                    Serial.println("Downloaded: " + filename);
                    return;
                }
            }
        }
    }
    
    server.send(404, "text/plain", "File not found");
}

void handleDelete() {
    if (server.hasArg("file")) {
        String filename = server.arg("file");
        
        // Security check - only allow .csv files and no path traversal
        if (filename.endsWith(".csv") && filename.indexOf("..") == -1) {
            String filepath = "/" + filename;
            
            if (SD.exists(filepath)) {
                if (SD.remove(filepath)) {
                    Serial.println("Deleted: " + filename);
                    server.send(200, "text/html", 
                        "<html><body><h2>File Deleted Successfully</h2><p>'" + filename + "' has been deleted.</p><a href='/'>← Back to Files</a></body></html>");
                    return;
                } else {
                    server.send(500, "text/html", 
                        "<html><body><h2>Delete Failed</h2><p>Could not delete '" + filename + "'.</p><a href='/'>← Back to Files</a></body></html>");
                    return;
                }
            }
        }
    }
    
    server.send(404, "text/html", 
        "<html><body><h2>File Not Found</h2><p>The requested file could not be found or deleted.</p><a href='/'>← Back to Files</a></body></html>");
}

void handleDeleteAll() {
    Serial.println("DELETE ALL FILES requested");
    
    File root = SD.open("/");
    if (!root) {
        server.send(500, "text/html", 
            "<html><body><h2>Error</h2><p>Could not access SD card.</p><a href='/'>← Back to Files</a></body></html>");
        return;
    }
    
    int deletedCount = 0;
    int errorCount = 0;
    String errorFiles = "";
    
    File file = root.openNextFile();
    while (file) {
        String filename = file.name();
        file.close();
        
        // Only delete CSV files that match our naming pattern
        if (filename.startsWith("wigle_") && filename.endsWith(".csv")) {
            String filepath = "/" + filename;
            if (SD.remove(filepath)) {
                deletedCount++;
                Serial.println("Deleted: " + filename);
            } else {
                errorCount++;
                errorFiles += filename + " ";
                Serial.println("Failed to delete: " + filename);
            }
        }
        
        file = root.openNextFile();
    }
    root.close();
    
    // Send response
    String html = "<html><head>";
    html += "<style>body{font-family:Arial,sans-serif;margin:40px;background:#f0f0f0;} .container{max-width:600px;margin:0 auto;background:white;padding:30px;border-radius:10px;box-shadow:0 2px 10px rgba(0,0,0,0.1);} .success{color:#28a745;} .error{color:#dc3545;} .back-btn{background:#007bff;color:white;padding:12px 24px;text-decoration:none;border-radius:5px;display:inline-block;margin-top:20px;}</style>";
    html += "</head><body><div class='container'>";
    html += "<h2>Delete All Files - Complete</h2>";
    
    if (deletedCount > 0) {
        html += "<p class='success'><strong>✓ Successfully deleted " + String(deletedCount) + " CSV files</strong></p>";
    }
    
    if (errorCount > 0) {
        html += "<p class='error'><strong>✗ Failed to delete " + String(errorCount) + " files:</strong><br>" + errorFiles + "</p>";
    }
    
    if (deletedCount == 0 && errorCount == 0) {
        html += "<p>No CSV files found to delete.</p>";
    }
    
    html += "<a href='/' class='back-btn'>← Back to Files</a>";
    html += "</div></body></html>";
    
    server.send(200, "text/html", html);
}

void handleNotFound() {
    server.send(404, "text/html", "<h1>404 - Page Not Found</h1><a href='/'>← Back to Files</a>");
}

String listCSVFiles() {
    String html = "";
    
    File root = SD.open("/");
    if (!root) {
        return "<p>Error reading SD card</p>";
    }
    
    // Collect all CSV files with their timestamps for sorting
    struct FileInfo {
        String filename;
        unsigned long fileSize;
        unsigned long timestamp;
    };
    
    FileInfo files[20];  // Maximum 20 files to avoid memory issues
    int fileCount = 0;
    
    File file = root.openNextFile();
    while (file && fileCount < 20) {
        if (!file.isDirectory()) {
            String filename = file.name();
            if (filename.endsWith(".csv")) {
                files[fileCount].filename = filename;
                files[fileCount].fileSize = file.size();
                
                // Extract timestamp from filename (wigle_XXXXX.csv)
                if (filename.startsWith("wigle_")) {
                    int underscorePos = filename.indexOf('_');
                    int dotPos = filename.indexOf('.');
                    if (underscorePos > 0 && dotPos > underscorePos) {
                        String millisStr = filename.substring(underscorePos + 1, dotPos);
                        files[fileCount].timestamp = strtoul(millisStr.c_str(), NULL, 10);  // Use strtoul for unsigned long
                        
                        // Debug output
                        Serial.print("File: ");
                        Serial.print(filename);
                        Serial.print(" -> Timestamp: ");
                        Serial.print(files[fileCount].timestamp);
                        Serial.print(" (from '");
                        Serial.print(millisStr);
                        Serial.println("')");
                    } else {
                        files[fileCount].timestamp = 0;
                        Serial.println("Failed to parse timestamp from: " + filename);
                    }
                } else {
                    files[fileCount].timestamp = 0;  // Unknown files go to bottom
                    Serial.println("Non-wigle file: " + filename);
                }
                fileCount++;
            }
        }
        file = root.openNextFile();
    }
    root.close();
    
    if (fileCount == 0) {
        return "<p>No CSV files found. Start recording to create files!</p>";
    }
    
    // Debug: Show files before sorting
    Serial.println("Files before sorting:");
    for (int i = 0; i < fileCount; i++) {
        Serial.print(i);
        Serial.print(": ");
        Serial.print(files[i].filename);
        Serial.print(" (timestamp: ");
        Serial.print(files[i].timestamp);
        Serial.println(")");
    }
    
    // Simple bubble sort - newest first (highest timestamp first)
    for (int i = 0; i < fileCount - 1; i++) {
        for (int j = 0; j < fileCount - i - 1; j++) {
            if (files[j].timestamp < files[j + 1].timestamp) {
                FileInfo temp = files[j];
                files[j] = files[j + 1];
                files[j + 1] = temp;
            }
        }
    }
    
    // Debug: Show files after sorting
    Serial.println("Files after sorting:");
    for (int i = 0; i < fileCount; i++) {
        Serial.print(i);
        Serial.print(": ");
        Serial.print(files[i].filename);
        Serial.print(" (timestamp: ");
        Serial.print(files[i].timestamp);
        Serial.println(")");
    }
    
    // Generate HTML for sorted files
    for (int i = 0; i < fileCount; i++) {
        String filename = files[i].filename;
        unsigned long fileSize = files[i].fileSize;
        
        String sizeStr = "";
        if (fileSize < 1024) {
            sizeStr = String(fileSize) + " B";
        } else if (fileSize < 1024 * 1024) {
            sizeStr = String(fileSize / 1024.0, 1) + " KB";
        } else {
            sizeStr = String(fileSize / (1024.0 * 1024.0), 1) + " MB";
        }
        
        // Get file metadata - read first line from CSV to get timestamp and calculate session length
        String sessionInfo = "Unknown";
        if (files[i].timestamp > 0) {
            // Open the file and read first data line to get start time
            File csvFile = SD.open("/" + filename);
            if (csvFile) {
                String line;
                int lineCount = 0;
                String firstTimestamp = "";
                String lastTimestamp = "";
                
                while (csvFile.available() && lineCount < 3) {
                    line = csvFile.readStringUntil('\n');
                    lineCount++;
                    if (lineCount == 3) {  // First data line (skip header and column names)
                        // Extract timestamp (column 4)
                        int commaCount = 0;
                        int startIdx = 0;
                        for (int j = 0; j < line.length(); j++) {
                            if (line.charAt(j) == ',') {
                                commaCount++;
                                if (commaCount == 3) startIdx = j + 1;
                                if (commaCount == 4) {
                                    firstTimestamp = line.substring(startIdx, j);
                                    break;
                                }
                            }
                        }
                    }
                }
                
                // Read last few lines to get end time
                csvFile.seek(max(0, (int)fileSize - 500));  // Go near end
                while (csvFile.available()) {
                    line = csvFile.readStringUntil('\n');
                    if (line.indexOf(',') > 0) {  // Valid data line
                        int commaCount = 0;
                        int startIdx = 0;
                        for (int j = 0; j < line.length(); j++) {
                            if (line.charAt(j) == ',') {
                                commaCount++;
                                if (commaCount == 3) startIdx = j + 1;
                                if (commaCount == 4) {
                                    lastTimestamp = line.substring(startIdx, j);
                                    break;
                                }
                            }
                        }
                    }
                }
                csvFile.close();
                
                // Format: "2025-10-28 00:02:48" - include full date and time
                if (firstTimestamp.length() > 0) {
                    sessionInfo = firstTimestamp;  // Full "YYYY-MM-DD HH:MM:SS"
                    
                    // Calculate session length if we have both timestamps
                    if (lastTimestamp.length() > 0 && firstTimestamp != lastTimestamp) {
                        // Parse times (simple HH:MM:SS)
                        int h1 = firstTimestamp.substring(11, 13).toInt();
                        int m1 = firstTimestamp.substring(14, 16).toInt();
                        int s1 = firstTimestamp.substring(17, 19).toInt();
                        int h2 = lastTimestamp.substring(11, 13).toInt();
                        int m2 = lastTimestamp.substring(14, 16).toInt();
                        int s2 = lastTimestamp.substring(17, 19).toInt();
                        
                        int totalSeconds1 = h1 * 3600 + m1 * 60 + s1;
                        int totalSeconds2 = h2 * 3600 + m2 * 60 + s2;
                        int duration = totalSeconds2 - totalSeconds1;
                        
                        if (duration > 0) {
                            char durationBuf[16];
                            sprintf(durationBuf, "%02d:%02d:%02d", duration / 3600, (duration % 3600) / 60, duration % 60);
                            sessionInfo += " | Length: " + String(durationBuf);
                        }
                    }
                }
            }
        }
        
        html += "<div class='file-item'>";
        html += "<div class='file-info'>";
        html += "<div class='file-name'>" + filename + "</div>";
        html += "<div class='file-details'>" + sizeStr + " | " + sessionInfo + "</div>";
        html += "</div>";
        html += "<div class='btn-group'>";
        html += "<a href='/download?file=" + filename + "' class='download-btn'>Download</a>";
        html += "<a href='/delete?file=" + filename + "' class='delete-btn' onclick='return confirm(\"Are you sure you want to delete " + filename + "?\")'>Delete</a>";
        html += "</div>";
        html += "</div>";
    }
    
    return html;
}

bool isWhitelisted(String mac) {
    if (WHITELIST_MACS.length() == 0) return false;
    
    mac.toUpperCase();
    return (WHITELIST_MACS.indexOf(mac) >= 0);
}



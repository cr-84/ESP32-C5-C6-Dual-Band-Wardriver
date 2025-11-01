/*
 * ESP32-C5 Wardriver Slave
 * 
 * Hardware: ESP32-C5 DevKit
 * 
 * Responsibilities:
 * - Dual-band WiFi scanning (2.4GHz and 5GHz)
 * - Bluetooth/BLE scanning
 * - Send WiFi and BLE data to C6 master via serial
 * 
 * NOTE: GPS is now handled by C6 master
 */

#include <WiFi.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include "config.h"

// ===== BLE =====
BLEScan* pBLEScan;

// ===== Serial Communication =====
HardwareSerial masterSerial(1);

// ===== State Variables =====
bool scanning = false;
unsigned long lastWiFiScan = 0;
unsigned long lastBLEScan = 0;

// Counters
uint32_t wifi24Count = 0;
uint32_t wifi5Count = 0;

// ===== Function Declarations =====
void scanWiFi();
void scanBLE();
void sendWiFiData(String mac, String ssid, int rssi, int channel, int freq, String capabilities);
void sendBLEData(String mac, String name, int rssi, String capabilities, String mfgrId);
void sendStatusUpdate();
void processCommands();
String sanitizeString(String str);
String sanitizeSSID(String ssid);
String getCapabilities(wifi_auth_mode_t authMode, bool wps);

// ===== BLE Callbacks =====
class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) {
        if (!scanning) return;
        
        String mac = advertisedDevice.getAddress().toString().c_str();
        mac.toUpperCase();
        
        String name = advertisedDevice.haveName() ? advertisedDevice.getName().c_str() : "";
        name = sanitizeString(name);  // Sanitize BLE device name
        int rssi = advertisedDevice.getRSSI();
        String capabilities = "Misc [LE]";
        
        // Get manufacturer data if available
        String mfgrId = "";
        if (advertisedDevice.haveManufacturerData()) {
            String mData = advertisedDevice.getManufacturerData().c_str();  // Convert std::string to Arduino String
            if (mData.length() >= 2) {
                uint16_t id = ((uint8_t)mData[1] << 8) | (uint8_t)mData[0];
                mfgrId = String(id);
            }
        }
        
        sendBLEData(mac, name, rssi, capabilities, mfgrId);
    }
};

// ===== Setup =====
void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(1000);
    Serial.println("\n=== ESP32-C5 Wardriver Slave ===");
    
    masterSerial.begin(SERIAL_BAUD, SERIAL_8N1, C5_SERIAL_RX, C5_SERIAL_TX);
    
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    
    BLEDevice::init("");
    pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
    pBLEScan->setActiveScan(true);
    pBLEScan->setInterval(100);
    pBLEScan->setWindow(99);
    
    Serial.println("Ready - Auto-scanning enabled");
    scanning = true;
}

// ===== Main Loop =====
void loop() {
    // Check for commands from master
    processCommands();
    
    if (scanning) {
        // Continuous WiFi scanning
        if (millis() - lastWiFiScan > SCAN_DELAY_MS) {
            scanWiFi();
            lastWiFiScan = millis();
        }
        
        // BLE scanning every second
        if (millis() - lastBLEScan > 1000) {
            scanBLE();
            lastBLEScan = millis();
        }
        
        // Send status update every 2 seconds
        static unsigned long lastStatusUpdate = 0;
        if (millis() - lastStatusUpdate > 2000) {
            sendStatusUpdate();
            lastStatusUpdate = millis();
        }
    }
    
    delay(10);
}

// ===== WiFi Scanning =====
void scanWiFi() {
    int n = WiFi.scanNetworks(false, true, false, 300);  // async=false, show_hidden=true, passive=false, max_ms_per_chan=300
    
    Serial.print("WiFi scan found ");
    Serial.print(n);
    Serial.println(" networks");
    
    if (n == 0) {
        return;
    }
    
    for (int i = 0; i < n; i++) {
        String ssid = sanitizeSSID(WiFi.SSID(i));
        String bssid = WiFi.BSSIDstr(i);
        bssid.toUpperCase();
        int rssi = WiFi.RSSI(i);
        int channel = WiFi.channel(i);
        
        // Get frequency from channel
        int freq = 0;
        if (channel >= 1 && channel <= 13) {
            freq = 2412 + (channel - 1) * 5;
            wifi24Count++;
        } else if (channel == 14) {
            freq = 2484;
            wifi24Count++;
        } else if (channel >= 32 && channel <= 177) {
            // 5GHz calculation
            freq = 5000 + channel * 5;
            wifi5Count++;
        }
        
        // Get capabilities
        wifi_auth_mode_t authMode = WiFi.encryptionType(i);
        String capabilities = getCapabilities(authMode, false);
        
        // Send to master
        sendWiFiData(bssid, ssid, rssi, channel, freq, capabilities);
        
        delay(5);  // Small delay between transmissions
    }
    
    WiFi.scanDelete();
}

String sanitizeString(String str) {
    // Remove commas and special characters that could break CSV or message parsing
    str.replace(",", " ");
    str.replace("\n", "");
    str.replace("\r", "");
    str.replace("\"", "'");
    str.replace("|", "_");  // Remove pipe characters that break message parsing
    str.replace("{", "(");  // Remove message start/end chars
    str.replace("}", ")");
    
    // Truncate if too long (for SSID)
    if (str.length() > MAX_SSID_LENGTH) {
        str = str.substring(0, MAX_SSID_LENGTH);
    }
    
    return str;
}

String sanitizeSSID(String ssid) {
    return sanitizeString(ssid);
}

String getCapabilities(wifi_auth_mode_t authMode, bool wps) {
    String cap = "[";
    
    switch (authMode) {
        case WIFI_AUTH_OPEN:
            cap += "OPEN";
            break;
        case WIFI_AUTH_WEP:
            cap += "WEP";
            break;
        case WIFI_AUTH_WPA_PSK:
            cap += "WPA-PSK";
            break;
        case WIFI_AUTH_WPA2_PSK:
            cap += "WPA2-PSK";
            break;
        case WIFI_AUTH_WPA_WPA2_PSK:
            cap += "WPA-PSK";
            cap += "][WPA2-PSK";
            break;
        case WIFI_AUTH_WPA2_ENTERPRISE:
            cap += "WPA2-EAP";
            break;
        case WIFI_AUTH_WPA3_PSK:
            cap += "WPA3-PSK";
            break;
        case WIFI_AUTH_WPA2_WPA3_PSK:
            cap += "WPA2-PSK";
            cap += "][WPA3-PSK";
            break;
        case WIFI_AUTH_WAPI_PSK:
            cap += "WAPI-PSK";
            break;
        default:
            cap += "UNKNOWN";
            break;
    }
    
    cap += "][ESS]";
    
    if (wps) {
        cap += "[WPS]";
    }
    
    return cap;
}

// ===== GPS Functions =====
// ===== Communication Functions =====
void sendWiFiData(String mac, String ssid, int rssi, int channel, int freq, String capabilities) {
    // Format: {W|MAC|SSID|RSSI|Channel|Freq|Capabilities}
    String msg = String(MSG_START_CHAR);
    msg += MSG_TYPE_WIFI;
    msg += MSG_DELIM;
    msg += mac;
    msg += MSG_DELIM;
    msg += ssid;
    msg += MSG_DELIM;
    msg += String(rssi);
    msg += MSG_DELIM;
    msg += String(channel);
    msg += MSG_DELIM;
    msg += String(freq);
    msg += MSG_DELIM;
    msg += capabilities;
    msg += MSG_END_CHAR;
    
    masterSerial.println(msg);
    Serial.println("TX: " + msg);  // Debug output
}

void sendBLEData(String mac, String name, int rssi, String capabilities, String mfgrId) {
    // Format: {B|MAC|Name|RSSI|Capabilities|MfgrId}
    String msg = String(MSG_START_CHAR);
    msg += MSG_TYPE_BLE;
    msg += MSG_DELIM;
    msg += mac;
    msg += MSG_DELIM;
    msg += name;
    msg += MSG_DELIM;
    msg += String(rssi);
    msg += MSG_DELIM;
    msg += capabilities;
    msg += MSG_DELIM;
    msg += mfgrId;
    msg += MSG_END_CHAR;
    
    masterSerial.println(msg);
}

void scanBLE() {
    BLEScanResults* foundDevices = pBLEScan->start(1, false);  // Returns pointer, not object
    pBLEScan->clearResults();
}

void sendStatusUpdate() {
    // Format: {S|2.4GHz_Count|5GHz_Count}
    String msg = String(MSG_START_CHAR);
    msg += MSG_TYPE_STATUS;
    msg += MSG_DELIM;
    msg += String(wifi24Count);
    msg += MSG_DELIM;
    msg += String(wifi5Count);
    msg += MSG_END_CHAR;
    
    masterSerial.println(msg);
}

// ===== Command Processing =====
void processCommands() {
    static String cmdBuffer = "";
    static int bytesFromMaster = 0;
    static unsigned long lastReport = 0;
    
    while (masterSerial.available()) {
        char c = masterSerial.read();
        bytesFromMaster++;
        
        Serial.print("RX char: '");
        Serial.print(c);
        Serial.print("' (");
        Serial.print((int)c);
        Serial.println(")");
        
        if (c == '\n') {
            Serial.print("Got line: ");
            Serial.println(cmdBuffer);
            if (cmdBuffer.startsWith("TEST_FROM_C6")) {
                Serial.println(">>> Received test command from C6! Sending ECHO...");
                masterSerial.println("ECHO_FROM_C5");
                Serial.println(">>> ECHO sent");
            }
            cmdBuffer = "";
        } else if (c >= 32 && c < 127) {  // Printable char
            cmdBuffer += c;
        }
        
        if (c == MSG_START_CHAR) {
            cmdBuffer = "";
        } else if (c == MSG_END_CHAR) {
            parseCommand(cmdBuffer);
            cmdBuffer = "";
        }
    }
    
    // Report every 5 seconds
    if (millis() - lastReport > 5000) {
        Serial.print("Bytes from C6 in last 5s: ");
        Serial.println(bytesFromMaster);
        bytesFromMaster = 0;
        lastReport = millis();
    }
}

void parseCommand(String cmd) {
    if (cmd.startsWith("CMD|START")) {
        scanning = true;
        wifi24Count = 0;
        wifi5Count = 0;
        Serial.println(">>> Started scanning <<<");
    } else if (cmd.startsWith("CMD|STOP")) {
        scanning = false;
        Serial.println(">>> Stopped scanning <<<");
    }
}

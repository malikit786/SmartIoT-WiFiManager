# SmartIoT-WiFiManager

Professional, non-blocking WiFi Manager library for **ESP8266** and **ESP32**, inspired by Tasmota firmware philosophy.

> **Philosophy:** WiFi is a service — not the heart of the firmware. The main `loop()` is **never** blocked under any condition.

---

## Features

- **Dual-Platform Support:** Single codebase for **ESP8266** (Core 2.x / 3.x) and **ESP32** (Core 2.x / 3.x — ESP32, S2, S3, C3).
- **100% Non-Blocking State Machine:** 9-state FSM (`Boot → Load Settings → Connect Last → Primary → Backup → Connected / Disconnected / Portal`).
- **Tasmota-Style Live IP Display:** After saving credentials in the portal, tests the connection in `WIFI_AP_STA` mode and displays the **assigned IP address**, clickable link, **Copy IP** button, Gateway, and RSSI — or exact failure reason with instant retry.
- **Dual WiFi Credentials + Safe LittleFS Storage:** Primary (`WiFi1`) and Backup (`WiFi2`) saved in `/wifi.json`, while the last connected SSID is stored separately in `/last.json` to protect credentials from runtime write corruption.
- **Captive Portal with Wildcard DNS:** Automatic captive portal popup on Android/iOS, async WiFi scanner sorted by signal strength, hidden/duplicate SSID filtering, and 3-minute auto-timeout.
- **Lifecycle Callbacks & Diagnostics API:** `onConnect`, `onDisconnect`, `onPortalStart`, `onPortalStop` (for safe Port 80 coordination), plus `isWiFiConnected()`, `getSSID()`, `getIP()`, `getGateway()`, `getMAC()`, `getRSSI()`, `getUptime()`, `getReconnectCount()`, `isPortalActive()`, `getStateString()`, and `openPortal()`.
- **ArduinoJson v6 & v7 Compatible.**

---

## Quick Start

```cpp
#define DEVICE_NAME "SmartIoT"
#include <SmartWiFiManager.h>

void setup() {
    SmartWiFi.onConnect([]() {
        Serial.print("Connected! IP: ");
        Serial.println(SmartWiFi.getIP());
    });

    SmartWiFi.onPortalStart([]() {
        // Stop your app web server on port 80 if you have one
    });

    SmartWiFi.onPortalStop([]() {
        // Reclaim port 80 if needed
    });

    SmartWiFi.begin();
}

void loop() {
    SmartWiFi.loop();
    // Your firmware tasks always run non-blocking
}
```

You can also set the portal name at runtime via `SmartWiFi.begin("MyDevice")` or `SmartWiFi.setDeviceName("MyDevice")`.

---

## Arduino IDE Board Settings

| Setting | ESP8266 (Wemos D1 Mini) | ESP32 (Dev Module) |
|---|---|---|
| **Filesystem / Partition** | `4MB (FS:2MB OTA:~1019KB)` | `Default 4MB with spiffs` (LittleFS uses the spiffs partition) |
| **Dependencies** | `ArduinoJson` (v6 or v7) | `ArduinoJson` (v6 or v7) |

---

## License

MIT License — see [LICENSE](LICENSE).

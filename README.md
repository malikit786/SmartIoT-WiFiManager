# SmartIoT-WiFiManager

[![CI](https://github.com/malikit786/SmartIoT-WiFiManager/actions/workflows/ci.yml/badge.svg)](https://github.com/malikit786/SmartIoT-WiFiManager/actions/workflows/ci.yml)
[![PlatformIO Registry](https://badges.registry.platformio.org/packages/malikit786/library/SmartIoT-WiFiManager.svg)](https://registry.platformio.org/libraries/malikit786/SmartIoT-WiFiManager)
[![Arduino Library Manager](https://img.shields.io/badge/Arduino%20Library%20Manager-SmartIoT--WiFiManager-00979D.svg)](https://github.com/arduino/library-registry/pull/9959)
[![License: MIT](https://img.shields.io/badge/License-MIT-teal.svg)](LICENSE)
[![Platforms](https://img.shields.io/badge/Platforms-ESP8266%20%7C%20ESP32-blue.svg)](#arduino-ide-board-settings)

A professional, **100% non-blocking** WiFi Manager library for **ESP8266** and **ESP32** with dual credentials, live IP & mDNS display, custom portal parameters, and Static IP support.

> **Design Philosophy:** WiFi is a service — not the heart of your firmware. Your main `loop()` is **never** blocked under any condition.

> **New to ESP8266 / ESP32 or this library?** Follow the complete **[Beginner's Step-by-Step Guide (GUIDE.md)](GUIDE.md)** to get started in 5 minutes!

---

## Features

- **Dual-Platform Support + ESP32-C3 Antenna Fix:** Single codebase for **ESP8266** (Core 2.x / 3.x) and **ESP32** (Core 2.x / 3.x — ESP32, S2, S3, C3), with automatic `8.5 dBm` TX power stability fix on **ESP32-C3 SuperMini** boards plus `setTxPower()` & `setExternalAntenna()` helpers.
- **100% Non-Blocking 9-State Engine:** `Boot → Load Settings → Connect Last → Primary → Backup → Connected / Disconnected / Portal`.
- **Live IP & mDNS Display on Connect:** After saving credentials in the portal, the device tests WiFi while keeping the hotspot active (`WIFI_AP_STA`) and displays the **assigned IP address**, clickable `http://<IP>` link, **Copy IP** button, **`http://<hostname>.local` mDNS URL**, Gateway, and signal strength — or the exact failure reason with instant retry.
- **Custom Portal Parameters:** Register up to 8 custom fields (MQTT broker, port, API token, Device ID, password-masked secrets, etc.) with one line (`addParameter()`), persisted safely in `/params.json`.
- **Optional Static IP Configuration:** Expandable Static IP section in the portal UI (IP, Gateway, Subnet Mask, DNS) or configure via `setStaticIP()`, stored in `/net.json`.
- **Built-in mDNS Hostname:** Auto-registers `http://<hostname>.local` on WiFi connect (`ESP8266mDNS` / `ESPmDNS`) and sets DHCP router hostname.
- **Dual WiFi + Corrupt-Proof Split LittleFS Storage:** Primary (`WiFi1`) and Backup (`WiFi2`) live in `/wifi.json`, last-connected SSID in `/last.json` (120s boot recovery wait for slow routers), static IP in `/net.json`, and custom params in `/params.json`.
- **Captive Portal with Wildcard DNS:** Automatic captive portal popup on Android/iOS, async WiFi scanner sorted by RSSI, hidden & duplicate SSID filtering, white-label title matching `DEVICE_NAME`, optional WPA2 hotspot password, and configurable inactivity timeout.
- **Lifecycle Callbacks & Port 80 Sharing:** `onConnect`, `onDisconnect`, `onPortalStart`, `onPortalStop` coordinate cleanly with your own application web server.
- **Zero Heavy Dependencies:** Uses only built-in core libraries + **ArduinoJson** (v6 or v7).

---

## Installation

### Arduino IDE — Library Manager (Recommended)
1. Open **Sketch → Include Library → Manage Libraries...**
2. Search for **`SmartIoT-WiFiManager`** and click **Install** (installs `ArduinoJson` dependency automatically).

### PlatformIO Registry (Recommended)
Add to your `platformio.ini`:
```ini
lib_deps =
    malikit786/SmartIoT-WiFiManager@^1.2.0
```
Or install via CLI:
```bash
pio pkg install --library "malikit786/SmartIoT-WiFiManager@^1.2.0"
```

### Arduino IDE — Manual ZIP Install
1. Download the latest release ZIP from **Releases** (or **Code → Download ZIP**).
2. Open Arduino IDE → **Sketch → Include Library → Add .ZIP Library...** → select the ZIP file.
3. Install **ArduinoJson** (v6 or v7) via **Library Manager**.

---

## Quick Start

```cpp
#define DEVICE_NAME "SmartIoT"
#include <SmartWiFiManager.h>

void setup() {
    Serial.begin(115200);

    // Optional: custom portal fields, mDNS hostname & hotspot security
    SmartWiFi.setHostname("smartiot");
    SmartWiFi.addParameter("mqtt_host", "MQTT Broker", "broker.hivemq.com");
    SmartWiFi.addParameter("api_key",   "API Key",     "", 64, "Enter key", true);

    // Register callbacks BEFORE begin()
    SmartWiFi.onConnect([]() {
        Serial.print("Connected! IP: ");
        Serial.println(SmartWiFi.getIP());
        Serial.print("mDNS: http://");
        Serial.print(SmartWiFi.getHostname());
        Serial.println(".local");
        Serial.print("MQTT: ");
        Serial.println(SmartWiFi.getParameter("mqtt_host"));
    });

    SmartWiFi.onDisconnect([]() {
        Serial.println("WiFi lost — firmware keeps running");
    });

    SmartWiFi.begin();
}

void loop() {
    SmartWiFi.loop();
    // Your sensors, relays, displays, and automation always run non-blocking
}
```

See **`examples/BasicUsage`** for a minimal starter and **`examples/FullFeatured`** for Custom Parameters + Static IP + mDNS + Port 80 WebServer + Button Reset.

---

## API Reference

### Lifecycle & Configuration
| Method | Description |
|---|---|
| `begin()` / `begin(name)` | Initializes the manager (respects your existing `Serial` baud rate). |
| `loop()` | Advances the non-blocking state machine & mDNS — call every `loop()` iteration. |
| `setDeviceName(name)` | Sets custom portal SSID prefix & white-label page title (max 24 chars). |
| `setAPPassword(pass)` | Sets optional WPA2 password (8–63 chars) for the setup hotspot; `nullptr`/`""` = open AP. |
| `setPortalTimeout(ms)` | Sets portal inactivity timeout in milliseconds (minimum 30,000 ms; default 3 min). |
| `setDebug(enabled)` | Enables or disables Serial debug output (default `true`). |
| `setTxPower(power)` | Sets WiFi TX power (`wifi_power_t` on ESP32; `float` dBm on ESP8266), auto-reapplied on mode switches. Defaults to `WIFI_POWER_8_5dBm` on ESP32-C3. |
| `setExternalAntenna(selPin, selLevel, enPin, enLevel)` | Optional hardware RF antenna switch pin config (e.g., XIAO ESP32C6). |
| `openPortal()` | Erases WiFi credentials (`/wifi.json`, `/last.json`) and restarts into the portal (preserves custom params). |
| `clearCredentials()` | Erases `/wifi.json` and `/last.json` without rebooting. |
| `factoryReset()` | Erases **all** saved files (`/wifi.json`, `/last.json`, `/net.json`, `/params.json`) and restarts into the portal. |

### Custom Portal Parameters (`/params.json`)
| Method | Description |
|---|---|
| `addParameter(id, label, defaultVal, maxLen, placeholder, isPassword)` | Registers a custom field in the setup portal (up to `WIFI_MAX_PARAMS`, default 8). Call before `begin()`. |
| `getParameter(id)` | Returns the saved or default `String` value for `id`. |
| `setParameter(id, value)` | Updates value in memory and persists `/params.json`. |
| `getParameterCount()` | Returns number of registered parameters. |
| `clearParameters()` | Deletes `/params.json` and clears parameter values. |

### Static IP (`/net.json`) & mDNS Hostname
| Method | Description |
|---|---|
| `setStaticIP(ip, gw, subnet, dns)` | Configures default static IPv4 settings (also configurable directly in the portal UI). |
| `clearStaticIP()` | Reverts to DHCP and removes `/net.json`. |
| `isStaticIPEnabled()` | Returns `true` if static IP mode is active. |
| `setHostname(host)` | Sets custom DHCP & mDNS hostname (`http://<host>.local`). |
| `enableMDNS(enabled)` | Enables or disables built-in mDNS responder (default `true`). |
| `getHostname()` | Returns sanitized lowercase hostname (without `.local`). |
| `isMDNSRunning()` | Returns `true` while mDNS is actively announcing. |

### Diagnostics & Callbacks
| Method / Callback | Description |
|---|---|
| `isWiFiConnected()` / `isPortalActive()` / `hasCredentials()` | Connection, portal, and saved credential checks. |
| `getState()` / `getStateString()` | Current `SmartWiFiState` enum or human-readable label. |
| `getSSID()` / `getIP()` / `getGateway()` / `getMAC()` | Network identifiers (`getMAC()` is always available). |
| `getRSSI()` / `getUptime()` / `getReconnectCount()` | Signal strength (dBm), `"HH:MM:SS"` uptime, and runtime reconnect counter. |
| `onConnect(cb)` / `onDisconnect(cb)` | Fired when valid IP is obtained / when active WiFi link drops. |
| `onPortalStart(cb)` / `onPortalStop(cb)` | Fired right **before** portal binds Port 80 and right **after** releasing Port 80. |

---

## Arduino IDE Board Settings

| Setting | ESP8266 (Wemos D1 Mini) | ESP32 (Dev Module / S2 / S3 / C3) |
|---|---|---|
| **Filesystem / Partition** | `4MB (FS:2MB OTA:~1019KB)` | `Default 4MB with spiffs` (LittleFS uses the spiffs partition) |
| **Dependencies** | `ArduinoJson` (v6 or v7) | `ArduinoJson` (v6 or v7) |

---

## Documentation

- **[Beginner's Step-by-Step Guide (GUIDE.md)](GUIDE.md)** — Complete walkthrough for new users (installation, phone setup, custom params, Static IP, mDNS, Port 80 web server, button reset, and troubleshooting).

---

## License

MIT License — see [LICENSE](LICENSE).

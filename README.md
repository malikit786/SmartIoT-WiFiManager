# SmartIoT-WiFiManager

Professional, **100% non-blocking** WiFi Manager library for **ESP8266** and **ESP32**, inspired by Tasmota firmware philosophy.

> **Philosophy:** WiFi is a service — not the heart of the firmware. Your main `loop()` is **never** blocked under any condition.

---

## Features

- **Dual-Platform Support:** Single codebase for **ESP8266** (Core 2.x / 3.x) and **ESP32** (Core 2.x / 3.x — ESP32, S2, S3, C3).
- **Non-Blocking 9-State FSM:** `Boot → Load Settings → Connect Last → Primary → Backup → Connected / Disconnected / Portal`.
- **Tasmota-Style Live IP Display:** After saving credentials in the portal, the device tests the WiFi connection while keeping the SoftAP alive (`WIFI_AP_STA`) and displays the **assigned IP address**, clickable `http://<IP>` link, **Copy IP** button, Gateway, and RSSI — or the exact failure reason with instant retry.
- **Dual WiFi Credentials + Safe LittleFS Storage:** Primary (`WiFi1`) and optional Backup (`WiFi2`) are stored in `/wifi.json`, while the last connected SSID is stored separately in `/last.json` so runtime writes never corrupt credentials.
- **Captive Portal with Wildcard DNS:** Automatic captive portal popup on Android/iOS, async WiFi scanner sorted by signal strength, hidden & duplicate SSID filtering, white-label title matching your `DEVICE_NAME`, optional WPA2 SoftAP password, and configurable inactivity timeout.
- **Lifecycle Callbacks & Port 80 Sharing:** `onConnect`, `onDisconnect`, `onPortalStart`, `onPortalStop` let your own application web server cleanly share Port 80 with the portal.
- **ArduinoJson v6 & v7 Compatible** (supports both secured and open WiFi networks).

---

## Installation

### Arduino IDE (ZIP)
1. Download the latest release ZIP (or **Code → Download ZIP**).
2. In Arduino IDE, go to **Sketch → Include Library → Add .ZIP Library...** and select the downloaded ZIP.
3. Install dependency **ArduinoJson** (v6 or v7) via **Library Manager**.

### PlatformIO
Add to your `platformio.ini`:
```ini
lib_deps =
    https://github.com/malikit786/SmartIoT-WiFiManager.git
    bblanchon/ArduinoJson
```

---

## Quick Start

```cpp
#define DEVICE_NAME "SmartIoT"
#include <SmartWiFiManager.h>

void setup() {
    Serial.begin(115200);

    // Register callbacks BEFORE begin()
    SmartWiFi.onConnect([]() {
        Serial.print("Connected! IP: ");
        Serial.println(SmartWiFi.getIP());
    });

    SmartWiFi.onDisconnect([]() {
        Serial.println("WiFi lost — firmware keeps running");
    });

    SmartWiFi.onPortalStart([]() {
        // Stop your app web server on port 80 here if you have one
    });

    SmartWiFi.onPortalStop([]() {
        // Reclaim port 80 here if needed
    });

    SmartWiFi.begin();
}

void loop() {
    SmartWiFi.loop();
    // Your sensors, relays, displays, and automation always run non-blocking
}
```

### Optional Configuration (Call Before `begin()`)

```cpp
SmartWiFi.setDeviceName("KitchenNode");   // SoftAP SSID: KitchenNode-XXXXXX
SmartWiFi.setAPPassword("12345678");      // Optional WPA2 AP password (8-63 chars)
SmartWiFi.setPortalTimeout(180000UL);     // Portal timeout in ms (min 30000 ms)
SmartWiFi.setDebug(false);                // Silence Serial logs (default: true)
SmartWiFi.begin();
```

---

## How First-Time Setup Works

1. On first boot (no saved credentials), the device starts a captive portal hotspot: **`<DEVICE_NAME>-<CHIPID>`** (e.g. `SmartIoT-FED282`).
2. Connect your phone or laptop — the setup page pops up automatically (or open **`http://192.168.4.1`**).
3. Pick your **WiFi 1 (Primary)** and optional **WiFi 2 (Backup)** from the live scanner and tap **Save & Connect**.
4. The device saves credentials, tests the connection immediately, and shows the **assigned IP address**, Gateway, and signal strength right on the portal screen before restarting cleanly.

---

## API Reference

### Lifecycle & Configuration
| Method | Description |
|---|---|
| `begin()` / `begin(name)` | Initializes the manager (respects your existing `Serial` baud rate). |
| `loop()` | Advances the non-blocking state machine — call every `loop()` iteration. |
| `setDeviceName(name)` | Sets custom portal SSID prefix & white-label page title (max 24 chars). |
| `setAPPassword(pass)` | Sets optional WPA2 password (8–63 chars) for the setup SoftAP; `nullptr`/`""` = open AP. |
| `setPortalTimeout(ms)` | Sets portal inactivity timeout in milliseconds (minimum 30,000 ms; default 3 min). |
| `setDebug(enabled)` | Enables or disables Serial debug output (default `true`). |
| `openPortal()` | Erases saved credentials and restarts into the captive portal immediately. |
| `clearCredentials()` | Erases `/wifi.json` and `/last.json` from LittleFS without rebooting. |

### Diagnostics (Read-Only)
| Method | Returns |
|---|---|
| `isWiFiConnected()` | `true` when associated with a valid DHCP IP address. |
| `isPortalActive()` | `true` while the captive portal SoftAP & web server are running. |
| `hasCredentials()` | `true` if at least `WiFi1` credentials are stored. |
| `getState()` / `getStateString()` | Current `SmartWiFiState` enum or human-readable label. |
| `getSSID()` | Connected SSID (empty string if disconnected). |
| `getIP()` / `getGateway()` | IPv4 string (or `"0.0.0.0"` if disconnected). |
| `getMAC()` | Device MAC address (`"XX:XX:XX:XX:XX:XX"`, always available). |
| `getRSSI()` | Signal strength in dBm (`0` if disconnected). |
| `getUptime()` | Current connection uptime formatted as `"HH:MM:SS"`. |
| `getReconnectCount()` | Total runtime reconnections since boot. |

### Event Callbacks
| Callback | Fires When |
|---|---|
| `onConnect(cb)` | WiFi connects and valid DHCP IP is confirmed. |
| `onDisconnect(cb)` | Active WiFi link drops at runtime. |
| `onPortalStart(cb)` | Right **before** portal binds Port 80 — stop your app server here. |
| `onPortalStop(cb)` | Right **after** portal releases Port 80 — restart your app server here. |

---

## Arduino IDE Board Settings

| Setting | ESP8266 (Wemos D1 Mini) | ESP32 (Dev Module / S2 / S3 / C3) |
|---|---|---|
| **Filesystem / Partition** | `4MB (FS:2MB OTA:~1019KB)` | `Default 4MB with spiffs` (LittleFS uses the spiffs partition) |
| **Dependencies** | `ArduinoJson` (v6 or v7) | `ArduinoJson` (v6 or v7) |

---

## Troubleshooting

- **Captive portal doesn't pop up automatically:** Open `http://192.168.4.1` manually in your browser (disable mobile data briefly if your phone routes traffic over LTE).
- **Port 80 conflict with your own web server:** Stop your server inside `onPortalStart()` and restart it inside `onPortalStop()` / `onConnect()`.
- **ESP32 LittleFS mount failed:** Make sure your selected **Partition Scheme** includes a `spiffs` / `littlefs` partition (not *"Huge APP (No OTA / No SPIFFS)"*).
- **Resetting WiFi on demand:** Wire a button (e.g. `GPIO0`) to call `SmartWiFi.openPortal()`.

---

## License

MIT License — see [LICENSE](LICENSE).

# Beginner's Step-by-Step Guide — SmartIoT-WiFiManager

Welcome! This guide is written for **new and general users** who want to add reliable, non-blocking WiFi setup to any **ESP8266** or **ESP32** project without hardcoding WiFi passwords in code.

---

## What You Need

- An **ESP8266** board (e.g., Wemos D1 Mini, NodeMCU) **or** an **ESP32** board (e.g., ESP32 DevKit, ESP32-S2, ESP32-S3, ESP32-C3)
- A USB data cable connected to your computer
- **Arduino IDE** (v1.8.x or v2.x) or **PlatformIO**
- A phone or laptop with WiFi to configure your device

---

## Step 1: Install Board Support in Arduino IDE

If you have not installed ESP8266 or ESP32 boards in Arduino IDE yet:

1. Open **Arduino IDE → File → Preferences**.
2. In **Additional Boards Manager URLs**, add the URL(s) you need (separated by a comma):
   - **ESP8266:** `https://arduino.esp8266.com/stable/package_esp8266com_index.json`
   - **ESP32:** `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. Open **Tools → Board → Boards Manager**:
   - Search **esp8266** → install **esp8266 by ESP8266 Community**
   - Search **esp32** → install **esp32 by Espressif Systems**

---

## Step 2: Install the Library

### Option A: Arduino IDE Library Manager (Easiest)
1. Open **Sketch → Include Library → Manage Libraries...**
2. Search for **`SmartIoT-WiFiManager`** and click **Install** (click **Install all** if prompted for `ArduinoJson`).

### Option B: PlatformIO
Add this line to your `platformio.ini`:
```ini
lib_deps =
    malikit786/SmartIoT-WiFiManager@^1.2.0
```

### Option C: Manual ZIP Install (Arduino IDE)
1. Install **`ArduinoJson`** (by Benoit Blanchon, v6 or v7) via **Library Manager**.
2. Download the latest ZIP from **Releases** (or **Code → Download ZIP**).
3. Go to **Sketch → Include Library → Add .ZIP Library...** and select the downloaded ZIP file. Done!

---

## Step 3: Choose the Right Board & Flash Settings

Before uploading, make sure your **Tools** menu has a filesystem partition enabled (required for LittleFS to store WiFi credentials):

### For ESP8266 (e.g., Wemos D1 Mini / NodeMCU)
- **Board:** `LOLIN(WEMOS) D1 R2 & mini` (or `NodeMCU 1.0`)
- **Flash Size:** `4MB (FS:2MB OTA:~1019KB)` *(any option with `FS:` works)*
- **CPU Frequency:** `80 MHz`
- **Upload Speed:** `921600`

### For ESP32 (e.g., ESP32 Dev Module / S2 / S3 / C3)
- **Board:** `ESP32 Dev Module` (or your specific ESP32 board)
- **Partition Scheme:** `Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS)` *(important: do NOT pick "No SPIFFS")*
- **Upload Speed:** `921600`

---

## Step 4: Upload Your First Sketch

You can open the built-in example via **File → Examples → SmartIoT-WiFiManager → BasicUsage**, or paste this minimal sketch:

```cpp
// Change this name for your own project (hotspot becomes MyDevice-XXXXXX)
#define DEVICE_NAME "MyDevice"

#include <SmartWiFiManager.h>

void setup() {
    Serial.begin(115200);

    SmartWiFi.onConnect([]() {
        Serial.print("WiFi Connected! Device IP: ");
        Serial.println(SmartWiFi.getIP());
    });

    SmartWiFi.begin();
}

void loop() {
    SmartWiFi.loop();

    // Put your own code here (sensors, relays, LEDs, etc.)
    // It will ALWAYS run smoothly even when WiFi is offline!
}
```

1. Select your board's **Port** under **Tools → Port**.
2. Click **Upload**.
3. Open **Tools → Serial Monitor** and set baud rate to **`115200`**.

---

## Step 5: Configure WiFi From Your Phone

1. **Power on the board.** Because no WiFi is saved yet, it creates a WiFi hotspot named **`MyDevice-XXXXXX`** (last 6 characters of your board's MAC address).
2. **Connect your phone** to that hotspot (`MyDevice-XXXXXX`).
   - On most Android/iOS phones, the **Setup Portal pops up automatically**.
   - If it does not pop up, open your browser and go to **`http://192.168.4.1`** *(tip: temporarily turn off mobile data if your phone tries to route over 4G/5G)*.
3. **Select your WiFi network:**
   - Tap a network in the **Available Networks** list to fill **WiFi 1 (Primary)**.
   - Enter its password (tap the eye icon to verify your typing).
   - *(Optional)* Fill **WiFi 2 (Backup)** if you have a second router or mobile hotspot as a fallback.
4. Tap **Save & Connect**.
5. **Watch the live status screen:**
   - The device stays connected to your phone while testing the new WiFi.
   - **If connection succeeds:** The screen immediately displays your board's **Assigned IP Address** (e.g., `192.168.1.45`), a **Copy IP** button, Gateway, and signal strength, then restarts cleanly after the countdown!
   - **If password is wrong or router is unreachable:** The screen tells you the exact reason and lets you click **← Back to WiFi Setup** to fix it immediately — or **Keep Saved & Restart** if your router is currently powered off.
6. **Future boots:** From now on, the device automatically connects to your saved WiFi without opening the portal.

---

## Step 6: Real-World Usage Examples

### A. Running Your Own Sensors / Relays (Non-Blocking)
Avoid `delay()` in `loop()`. Use `millis()` so WiFi and your hardware stay responsive together:

```cpp
unsigned long lastRead = 0;

void loop() {
    SmartWiFi.loop();

    if (millis() - lastRead >= 5000) {
        lastRead = millis();
        // Read sensor here — runs whether WiFi is connected or not!
        if (SmartWiFi.isWiFiConnected()) {
            // Send data to MQTT / HTTP / Firebase here
        }
    }
}
```

### B. Resetting WiFi With a Physical Button (GPIO0 / BOOT Button)
Hold the onboard **FLASH / BOOT** button (`GPIO0`) for 3 seconds to wipe credentials and re-open the setup portal:

```cpp
const int RESET_BTN = 0;   // GPIO0 (FLASH on ESP8266, BOOT on most ESP32 boards)
unsigned long btnPressStart = 0;

void setup() {
    Serial.begin(115200);
    pinMode(RESET_BTN, INPUT_PULLUP);
    SmartWiFi.begin();
}

void loop() {
    SmartWiFi.loop();

    if (digitalRead(RESET_BTN) == LOW) {
        if (btnPressStart == 0) btnPressStart = millis();
        if (millis() - btnPressStart >= 3000) {
            SmartWiFi.openPortal();   // Wipes saved WiFi & restarts into setup portal
        }
    } else {
        btnPressStart = 0;
    }
}
```

### C. Sharing Port 80 With Your Own Web Server
The setup portal uses Port 80 when active. Use `onPortalStart` and `onPortalStop` so there is never a port conflict:

```cpp
#if defined(ESP32)
  #include <WebServer.h>
  WebServer appServer(80);
#else
  #include <ESP8266WebServer.h>
  ESP8266WebServer appServer(80);
#endif

#include <SmartWiFiManager.h>

void setup() {
    Serial.begin(115200);

    appServer.on("/", []() {
        appServer.send(200, "text/plain", "Hello from SmartIoT!");
    });

    SmartWiFi.onConnect([]() {
        appServer.begin();
    });

    SmartWiFi.onDisconnect([]() {
        appServer.stop();
    });

    SmartWiFi.onPortalStart([]() {
        appServer.stop();   // Free Port 80 BEFORE portal starts
    });

    SmartWiFi.onPortalStop([]() {
        if (SmartWiFi.isWiFiConnected()) {
            appServer.begin();   // Reclaim Port 80 AFTER portal stops
        }
    });

    SmartWiFi.begin();
}

void loop() {
    SmartWiFi.loop();
    if (SmartWiFi.isWiFiConnected() && !SmartWiFi.isPortalActive()) {
        appServer.handleClient();
    }
}
```

### D. Adding Custom Portal Parameters (MQTT, API Key, Device ID)
Register your own fields before `SmartWiFi.begin()` — they appear automatically in the portal and persist safely in `/params.json`:

```cpp
void setup() {
    Serial.begin(115200);

    // addParameter(id, label, defaultValue, maxLen, placeholder, isPassword)
    SmartWiFi.addParameter("mqtt_host", "MQTT Broker", "broker.hivemq.com", 64, "192.168.1.50");
    SmartWiFi.addParameter("mqtt_port", "MQTT Port",   "1883",              6,  "1883");
    SmartWiFi.addParameter("api_token", "API Secret",  "",                  64, "Secret key", true);

    SmartWiFi.onConnect([]() {
        Serial.println("MQTT Host: " + SmartWiFi.getParameter("mqtt_host"));
        Serial.println("MQTT Port: " + SmartWiFi.getParameter("mqtt_port"));
    });

    SmartWiFi.begin();
}
```

### E. Using Static IP & mDNS (`http://mydevice.local`)
- **mDNS is enabled by default!** Once connected, open **`http://<hostname>.local`** in your browser instead of typing an IP address. Set a custom name with `SmartWiFi.setHostname("kitchen-node")`.
- **Static IP:** In the setup portal, check **"Use Static IP (Optional)"** to enter IP, Gateway, Subnet Mask, and DNS — or set a default in code via `SmartWiFi.setStaticIP(ip, gw, subnet, dns)`.

### F. Securing the Setup Hotspot, Factory Reset & Silencing Logs
```cpp
void setup() {
    SmartWiFi.setDeviceName("GardenPump");   // Hotspot: GardenPump-XXXXXX
    SmartWiFi.setHostname("garden-pump");    // mDNS: http://garden-pump.local
    SmartWiFi.setAPPassword("setup1234");    // WPA2 password (8-63 characters)
    SmartWiFi.setPortalTimeout(300000UL);    // 5-minute timeout (in ms)
    SmartWiFi.setDebug(false);               // Disable all Serial prints (optional)
    SmartWiFi.begin();
}
```
- `SmartWiFi.openPortal()` clears only WiFi credentials (keeps your custom parameters pre-filled).
- `SmartWiFi.factoryReset()` wipes **everything** (WiFi, Static IP, and Custom Parameters) and restarts into the portal.

### G. ESP32-C3 SuperMini & External Antenna Support
- **ESP32-C3 SuperMini (Automatic):** Many ESP32-C3 SuperMini boards have a compact ceramic antenna that fails to connect at full `19.5 dBm` TX power. When compiling for **ESP32-C3**, this library **automatically applies `WIFI_POWER_8_5dBm`** on every WiFi mode change — no extra code needed!
- **Using an External u.FL / IPEX Antenna (full power):** If you attach an external antenna (or use a full-size antenna board), restore full TX power before `begin()`:
  ```cpp
  SmartWiFi.setTxPower(WIFI_POWER_19_5dBm);
  SmartWiFi.begin();
  ```
- **Boards With an RF Antenna Switch Pin (e.g., Seeed XIAO ESP32C6):**
  ```cpp
  // setExternalAntenna(selectPin, selectLevel, enablePin, enableLevel)
  SmartWiFi.setExternalAntenna(14, HIGH, 3, LOW);
  SmartWiFi.setTxPower(WIFI_POWER_19_5dBm);
  SmartWiFi.begin();
  ```

---

## Step 7: Understanding Device States

You can check the current state anytime with `SmartWiFi.getState()` or print `SmartWiFi.getStateString()`:

| State | Meaning |
|---|---|
| `Boot` | Initializing clean WiFi stack |
| `Loading Settings` | Mounting LittleFS and reading `/wifi.json` & `/last.json` |
| `Connecting (Last)` | Trying the last working WiFi first (120s boot timeout for router power-cut recovery) |
| `Connecting (Primary)` | Connecting to WiFi 1 (60s timeout) |
| `Connecting (Backup)` | Connecting to WiFi 2 (60s timeout) |
| `Connected` | Connected with valid DHCP IP address |
| `Disconnected` | Runtime drop detected; waits 2 min before switching networks |
| `Portal Active` | Captive portal hotspot running at `192.168.4.1` |

---

## Troubleshooting & FAQ

**Q: The portal page does not open automatically on my phone.**  
A: Open Chrome or Safari and type **`http://192.168.4.1`** directly (use `http://`, not `https://`). If your phone switches to mobile data, turn mobile data off temporarily while configuring.

**Q: On ESP32, Serial Monitor says `Filesystem mount failed`.**  
A: In Arduino IDE, check **Tools → Partition Scheme** and choose **`Default 4MB with spiffs`** (or any scheme that includes a SPIFFS/LittleFS partition).

**Q: How do I change WiFi credentials later?**  
A: Call `SmartWiFi.openPortal()` (for example, from a physical button, MQTT message, or web endpoint). It erases saved credentials and reboots straight into the setup portal.

**Q: Does it work with open WiFi networks (no password)?**  
A: Yes! Leave the password field empty in the portal and tap **Save & Connect**.

**Q: I use `Serial.begin(9600)` in my sketch — will this library change it?**  
A: No! If you call `Serial.begin(9600)` before `SmartWiFi.begin()`, the library detects it and keeps your baud rate. If you need UART pins for a sensor, call `SmartWiFi.setDebug(false)` before `SmartWiFi.begin()`.

**Q: What happens during a power cut if the ESP boots faster than my WiFi router?**  
A: On boot, the library waits up to **120 seconds** on your last-connected router so your router has plenty of time to finish booting before switching to backup WiFi or opening the portal.

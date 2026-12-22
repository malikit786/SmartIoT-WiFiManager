/**
 * ============================================================
 *  SmartIoT-WiFiManager
 *  Example : FullFeatured
 *  Version : 1.2.0
 *  Target  : ESP8266 & ESP32
 * ============================================================
 *
 *  Demonstrates all advanced v1.2.0 features:
 *    - Custom Portal Parameters (MQTT Host, Port, API Key)
 *    - Optional Static IP configuration (from portal UI or code)
 *    - Built-in mDNS hostname (http://smartnode.local)
 *    - Sharing Port 80 cleanly with your own application WebServer
 *    - GPIO0 button: hold 3s -> WiFi Portal, hold 8s -> Factory Reset
 *
 * ============================================================
 */

#define DEVICE_NAME "SmartNode"

#include <SmartWiFiManager.h>

// Application WebServer on Port 80 (shares Port 80 cleanly with portal)
#if defined(ESP32)
  #include <WebServer.h>
  WebServer appServer(80);
#else
  #include <ESP8266WebServer.h>
  ESP8266WebServer appServer(80);
#endif

static const int           RESET_BTN_PIN   = 0;     // GPIO0 (FLASH / BOOT)
static unsigned long       btnHoldStart    = 0UL;
static unsigned long       lastStatusPrint = 0UL;

void setup()
{
    Serial.begin(115200);
    pinMode(RESET_BTN_PIN, INPUT_PULLUP);

    // 1. Optional custom hostname -> accessible at http://smartnode.local
    SmartWiFi.setHostname("smartnode");
    SmartWiFi.enableMDNS(true);

    // 2. Optional WPA2 password for setup hotspot (comment out for open AP)
    // SmartWiFi.setAPPassword("setup1234");

    // 3. Register custom fields shown in the captive portal (saved in /params.json)
    SmartWiFi.addParameter("mqtt_host", "MQTT Broker", "broker.hivemq.com", 64, "e.g. 192.168.1.50");
    SmartWiFi.addParameter("mqtt_port", "MQTT Port",   "1883",              6,  "1883");
    SmartWiFi.addParameter("api_key",   "API Secret",  "",                  64, "Enter token", true);

    // 4. Optional default Static IP (users can also toggle Static IP in portal UI)
    // SmartWiFi.setStaticIP(
    //     IPAddress(192, 168, 1, 150),
    //     IPAddress(192, 168, 1, 1),
    //     IPAddress(255, 255, 255, 0),
    //     IPAddress(8, 8, 8, 8)
    // );

    // 5. Configure your own Port 80 web server routes
    appServer.on("/", []() {
        String page = F("<!DOCTYPE html><html><body style='font-family:Arial;padding:20px;'>");
        page += F("<h2>SmartNode Online</h2>");
        page += F("<p><b>IP:</b> ");
        page += SmartWiFi.getIP();
        page += F("</p><p><b>mDNS:</b> http://");
        page += SmartWiFi.getHostname();
        page += F(".local</p><p><b>MQTT Broker:</b> ");
        page += SmartWiFi.getParameter("mqtt_host");
        page += F(":");
        page += SmartWiFi.getParameter("mqtt_port");
        page += F("</p></body></html>");
        appServer.send(200, "text/html", page);
    });

    // 6. Lifecycle callbacks — coordinate Port 80 cleanly
    SmartWiFi.onConnect([]() {
        Serial.println(F("[App] Connected!"));
        Serial.print(F("[App] Open: http://")); Serial.println(SmartWiFi.getIP());
        Serial.print(F("[App] Or  : http://")); Serial.print(SmartWiFi.getHostname()); Serial.println(F(".local"));
        Serial.print(F("[App] MQTT: ")); Serial.print(SmartWiFi.getParameter("mqtt_host"));
        Serial.print(F(":")); Serial.println(SmartWiFi.getParameter("mqtt_port"));
        appServer.begin();
    });

    SmartWiFi.onDisconnect([]() {
        Serial.println(F("[App] WiFi disconnected — stopping web server"));
        appServer.stop();
    });

    SmartWiFi.onPortalStart([]() {
        Serial.println(F("[App] Portal starting — releasing Port 80"));
        appServer.stop();
    });

    SmartWiFi.onPortalStop([]() {
        if (SmartWiFi.isWiFiConnected()) {
            Serial.println(F("[App] Portal stopped — reclaiming Port 80"));
            appServer.begin();
        }
    });

    SmartWiFi.begin();
}

void loop()
{
    SmartWiFi.loop();

    if (SmartWiFi.isWiFiConnected() && !SmartWiFi.isPortalActive())
    {
        appServer.handleClient();
    }

    // Physical reset button: hold 3s -> WiFi setup, hold 8s -> factory reset
    if (digitalRead(RESET_BTN_PIN) == LOW)
    {
        if (btnHoldStart == 0) btnHoldStart = millis();
        unsigned long held = millis() - btnHoldStart;
        if (held >= 8000UL)
        {
            Serial.println(F("[App] Factory reset triggered!"));
            SmartWiFi.factoryReset();
        }
    }
    else if (btnHoldStart != 0)
    {
        unsigned long held = millis() - btnHoldStart;
        btnHoldStart = 0;
        if (held >= 3000UL)
        {
            Serial.println(F("[App] Opening WiFi portal..."));
            SmartWiFi.openPortal();
        }
    }

    // Periodic heartbeat (proves loop is never blocked)
    if (millis() - lastStatusPrint >= 15000UL)
    {
        lastStatusPrint = millis();
        Serial.print(F("[App] State: ")); Serial.print(SmartWiFi.getStateString());
        if (SmartWiFi.isWiFiConnected())
        {
            Serial.print(F(" | IP: ")); Serial.print(SmartWiFi.getIP());
            Serial.print(F(" | RSSI: ")); Serial.print(SmartWiFi.getRSSI()); Serial.print(F(" dBm"));
        }
        Serial.println();
    }
}

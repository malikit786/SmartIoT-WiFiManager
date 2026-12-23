/**
 * ============================================================
 *  SmartIoT Core — WiFi Manager
 *  File    : SmartWiFiManager.h
 *  Version : 1.2.1
 *  Target  : ESP8266 & ESP32 / Arduino Framework
 * ============================================================
 *
 *  Philosophy:
 *    WiFi is a service — not the heart of the firmware.
 *    Built from scratch for reliable IoT deployments.
 *    Main loop is NEVER blocked under any condition.
 *
 *  Usage:
 *    #define DEVICE_NAME "SmartIoT"
 *    #include "SmartWiFiManager.h"
 *    SmartWiFi.begin();
 *    SmartWiFi.loop();
 *
 * ============================================================
 */

#pragma once

#include <Arduino.h>
#if defined(ESP32)
  #include <WiFi.h>
  #include <WebServer.h>
  #include <ESPmDNS.h>
  using SmartWebServer = WebServer;
#elif defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266WebServer.h>
  #include <ESP8266mDNS.h>
  using SmartWebServer = ESP8266WebServer;
#else
  #error "SmartIoT-WiFiManager supports ESP8266 and ESP32 only."
#endif
#include <DNSServer.h>
#include <LittleFS.h>
#include <functional>

// ─────────────────────────────────────────────────────────────
//  Device name — softcoded by user in sketch
//  Portal SSID: DEVICE_NAME-CHIPID
//  Example   : SmartIoT-FED282
// ─────────────────────────────────────────────────────────────

#ifndef DEVICE_NAME
  #define DEVICE_NAME "SmartIoT"
#endif

// ─────────────────────────────────────────────────────────────
//  Timing constants — all in milliseconds (overridable via -D)
// ─────────────────────────────────────────────────────────────

#ifndef WIFI_TIMEOUT_LAST_MS
  #define WIFI_TIMEOUT_LAST_MS              120000UL  // 120s  last connected at boot
#endif
#ifndef WIFI_TIMEOUT_LAST_RUNTIME_MS
  #define WIFI_TIMEOUT_LAST_RUNTIME_MS       60000UL  //  60s  last connected at runtime
#endif
#ifndef WIFI_TIMEOUT_PRIMARY_MS
  #define WIFI_TIMEOUT_PRIMARY_MS            60000UL  //  60s  WiFi1 attempt
#endif
#ifndef WIFI_TIMEOUT_BACKUP_MS
  #define WIFI_TIMEOUT_BACKUP_MS             60000UL  //  60s  WiFi2 attempt
#endif
#ifndef WIFI_RUNTIME_SWITCH_MS
  #define WIFI_RUNTIME_SWITCH_MS            120000UL  //   2m  runtime disconnect wait
#endif
#ifndef WIFI_PORTAL_TIMEOUT_MS
  #define WIFI_PORTAL_TIMEOUT_MS            180000UL  //   3m  portal auto-close
#endif
#ifndef WIFI_SERIAL_INTERVAL_MS
  #define WIFI_SERIAL_INTERVAL_MS             5000UL  //   5s  warning log interval
#endif
#ifndef WIFI_PORTAL_RESTART_DELAY_MS
  #define WIFI_PORTAL_RESTART_DELAY_MS        5000UL  //   5s  delay before restart
#endif
#ifndef WIFI_PORTAL_CONNECT_TIMEOUT_MS
  #define WIFI_PORTAL_CONNECT_TIMEOUT_MS     20000UL  //  20s  portal live WiFi test timeout
#endif
#ifndef WIFI_PORTAL_IP_DISPLAY_MS
  #define WIFI_PORTAL_IP_DISPLAY_MS           8000UL  //   8s  restart delay after IP shown
#endif
#ifndef WIFI_PORTAL_IP_FALLBACK_RESTART_MS
  #define WIFI_PORTAL_IP_FALLBACK_RESTART_MS 15000UL  //  15s  max wait if client left AP
#endif
#ifndef WIFI_DOT_INTERVAL_MS
  #define WIFI_DOT_INTERVAL_MS               10000UL  //  10s  progress dot interval
#endif

// ─────────────────────────────────────────────────────────────
//  LittleFS config files
// ─────────────────────────────────────────────────────────────

#ifndef WIFI_CONFIG_FILE
  #define WIFI_CONFIG_FILE   "/wifi.json"   ///< Credentials — written only by portal
#endif
#ifndef WIFI_LAST_FILE
  #define WIFI_LAST_FILE     "/last.json"   ///< Last SSID — written at runtime
#endif
#ifndef WIFI_NET_FILE
  #define WIFI_NET_FILE      "/net.json"    ///< Optional Static IP config
#endif
#ifndef WIFI_PARAMS_FILE
  #define WIFI_PARAMS_FILE   "/params.json" ///< Custom portal parameters
#endif
#ifndef WIFI_MAX_PARAMS
  #define WIFI_MAX_PARAMS    8              ///< Max custom portal parameters
#endif
#ifndef WIFI_IP_WAIT_MS
  #define WIFI_IP_WAIT_MS    8000UL         ///< Wait for DHCP IP after connect
#endif

// ESP32-C3 SuperMini / compact ceramic antenna TX power workaround.
// Default 8.5 dBm prevents RF reflection & WiFi dropouts on C3 SuperMini boards.
// Override via SmartWiFi.setTxPower(WIFI_POWER_19_5dBm) when using an external antenna.
#if defined(ESP32) && defined(CONFIG_IDF_TARGET_ESP32C3)
  #ifndef WIFI_ESP32C3_TX_POWER
    #define WIFI_ESP32C3_TX_POWER WIFI_POWER_8_5dBm
  #endif
#endif

// ─────────────────────────────────────────────────────────────
//  State machine
// ─────────────────────────────────────────────────────────────

enum SmartWiFiState
{
    WIFI_UNINITIALISED   = -1,  ///< Sentinel — before begin()
    WIFI_BOOT            =  0,  ///< Hardware init — clean WiFi stack
    WIFI_LOAD_SETTINGS   =  1,  ///< Mount LittleFS — load credentials
    WIFI_CONNECT_LAST    =  2,  ///< Try last connected network
    WIFI_CONNECT_PRIMARY =  3,  ///< Try WiFi1 (primary)
    WIFI_CONNECT_BACKUP  =  4,  ///< Try WiFi2 (backup)
    WIFI_CONNECTED       =  5,  ///< Steady state — link up with valid IP
    WIFI_DISCONNECTED    =  6,  ///< Runtime disconnect — waiting before retry
    WIFI_PORTAL          =  7   ///< Captive portal active
};

enum PortalConnectState
{
    PORTAL_CONN_IDLE       = 0,  ///< Waiting for form submission
    PORTAL_CONN_CONNECTING = 1,  ///< Testing saved WiFi1 in WIFI_AP_STA
    PORTAL_CONN_CONNECTED  = 2,  ///< Connected with valid DHCP IP
    PORTAL_CONN_FAILED     = 3   ///< Test connection failed or timed out
};

// ─────────────────────────────────────────────────────────────
//  Credential storage
// ─────────────────────────────────────────────────────────────

struct WiFiCredentials
{
    char ssid[33];      ///< Max 32 chars + null
    char password[65];  ///< Max 64 chars + null
};

struct SmartWiFiParam
{
    char    id[25];          ///< Unique key (max 24 chars + null)
    char    label[33];       ///< Portal display label (max 32 chars + null)
    char    value[65];       ///< Current / default value (max 64 chars + null)
    char    placeholder[33]; ///< Input placeholder hint (max 32 chars + null)
    uint8_t maxLen;          ///< Max allowed value length (1..64)
    bool    isPassword;      ///< Render as masked password input with eye toggle
};

struct StaticIPConfig
{
    bool      enabled;
    IPAddress ip;
    IPAddress gateway;
    IPAddress subnet;
    IPAddress dns;
};

// ─────────────────────────────────────────────────────────────
//  SmartWiFiManager
// ─────────────────────────────────────────────────────────────

class SmartWiFiManager
{
public:

    // ── Constructor ──────────────────────────────────────────
    SmartWiFiManager();

    // ── Public API ───────────────────────────────────────────

    /** begin() — call once from setup() */
    void begin() { begin(_customDeviceName ? _deviceName : DEVICE_NAME); }

    /** begin(deviceName) — call once from setup() with custom portal prefix */
    void begin(const char* deviceName);

    /** setDeviceName() — set custom portal SSID prefix (max 24 chars) */
    void setDeviceName(const char* deviceName);

    /**
     *  setAPPassword() — optional WPA2 password for the captive portal SoftAP.
     *  Pass nullptr or "" for an open AP (default).
     *  WPA2 requires 8-63 characters; shorter non-empty passwords are ignored.
     */
    void setAPPassword(const char* password);

    /** setPortalTimeout() — customize portal inactivity timeout in ms (min 30s) */
    void setPortalTimeout(unsigned long timeoutMs);

    /** setDebug() — enable/disable Serial debug logs (default: true) */
    void setDebug(bool enabled);

    // ── RF / Antenna Configuration ───────────────────────────

#if defined(ESP32)
    /**
     *  setTxPower() — set WiFi TX power level (automatically re-applied on
     *  every WiFi mode change). On ESP32-C3, defaults to WIFI_POWER_8_5dBm
     *  for SuperMini antenna stability; pass WIFI_POWER_19_5dBm if using
     *  an external antenna or full-size PCB antenna.
     */
    void setTxPower(wifi_power_t power);
#elif defined(ESP8266)
    /**
     *  setTxPower() — set WiFi output power in dBm (0.0 to 20.5).
     */
    void setTxPower(float powerDbm);
#endif

    /**
     *  setExternalAntenna() — configure hardware RF antenna switch pin(s)
     *  for boards with an on-board antenna switch (e.g., XIAO ESP32C6:
     *  selectPin=14, selectLevel=HIGH, enablePin=3, enableLevel=LOW).
     *  Leave enablePin = -1 if the board has only a single select pin.
     */
    void setExternalAntenna(int8_t selectPin,
                            bool selectLevel = HIGH,
                            int8_t enablePin = -1,
                            bool enableLevel = LOW);

    // ── Custom Portal Parameters ─────────────────────────────

    /**
     *  addParameter() — register a custom field shown in the setup portal.
     *  Values persist in /params.json across reboots (separate from /wifi.json).
     *  Call BEFORE begin().
     *
     *  @param id           Unique key (alphanumeric / underscore, max 24 chars)
     *  @param label        Label displayed above input in portal
     *  @param defaultValue Initial value if not yet saved
     *  @param maxLen       Max allowed characters (1..64)
     *  @param placeholder  Optional input hint text
     *  @param isPassword   true to mask input with show/hide toggle
     *  @return true if added (or updated), false if invalid or list full
     */
    bool addParameter(const char* id,
                      const char* label,
                      const char* defaultValue = "",
                      uint8_t maxLen = 64,
                      const char* placeholder = "",
                      bool isPassword = false);

    /** getParameter() — returns current saved/default value for id, or "" */
    String getParameter(const char* id) const;

    /** setParameter() — updates value in memory and saves /params.json */
    bool setParameter(const char* id, const char* value);

    /** getParameterCount() — number of registered custom parameters */
    uint8_t getParameterCount() const;

    /** clearParameters() — deletes /params.json from LittleFS */
    bool clearParameters();

    // ── Static IP Configuration ──────────────────────────────

    /**
     *  setStaticIP() — configure default static IPv4 settings.
     *  Users can also configure or toggle Static IP directly in the portal UI.
     */
    void setStaticIP(IPAddress ip,
                     IPAddress gateway,
                     IPAddress subnet,
                     IPAddress dns = IPAddress(8, 8, 8, 8));

    /** clearStaticIP() — revert to DHCP and remove /net.json */
    void clearStaticIP();

    /** isStaticIPEnabled() — true if static IP mode is active */
    bool isStaticIPEnabled() const;

    // ── mDNS & Hostname ──────────────────────────────────────

    /**
     *  setHostname() — set network & mDNS hostname (e.g. "kitchen-node").
     *  Accessible at http://<hostname>.local once connected.
     *  Defaults to sanitized lowercase DEVICE_NAME-CHIPID.
     */
    void setHostname(const char* hostname);

    /** enableMDNS() — enable/disable built-in mDNS responder (default: true) */
    void enableMDNS(bool enabled);

    /** getHostname() — returns sanitized hostname (without ".local") */
    String getHostname() const;

    /** isMDNSRunning() — true when mDNS responder is actively announcing */
    bool isMDNSRunning() const;

    // ── Reset Helpers ────────────────────────────────────────

    /** clearCredentials() — erase /wifi.json and /last.json without rebooting */
    bool clearCredentials();

    /**
     *  factoryReset() — erase ALL stored files (/wifi.json, /last.json,
     *  /net.json, /params.json) and restart into the captive portal.
     */
    void factoryReset();

    /** loop() — call every iteration of main loop() — never blocks */
    void loop();

    /** getState() — returns current state machine state */
    SmartWiFiState getState() const;

    /** hasCredentials() — true if at least WiFi1 is saved */
    bool hasCredentials() const;

    // ── Diagnostics API ──────────────────────────────────────
    //  Read-only status reporting
    //  Safe to call from any firmware task at any time
    //  All functions are const — read only, never modify state

    /**
     *  isWiFiConnected()
     *  Returns true when device has a valid IP address.
     *  Local LAN communication is available.
     *  Use this before any local network operation.
     */
    bool isWiFiConnected() const;

    /**
     *  getSSID()
     *  Returns connected SSID or empty string if not connected.
     */
    String getSSID() const;

    /**
     *  getIP()
     *  Returns IP address string or "0.0.0.0" if not connected.
     */
    String getIP() const;

    /**
     *  getGateway()
     *  Returns gateway IP string or "0.0.0.0" if not connected.
     */
    String getGateway() const;

    /**
     *  getMAC()
     *  Returns MAC address string — always available.
     *  Format: "5C:CF:7F:FE:D2:82"
     */
    String getMAC() const;

    /**
     *  getRSSI()
     *  Returns signal strength in dBm.
     *  Returns 0 if not connected.
     *  Typical values: -30 (excellent) to -90 (weak)
     */
    int32_t getRSSI() const;

    /**
     *  getUptime()
     *  Returns time connected as "HH:MM:SS" string.
     *  Resets on each new connection.
     *  Returns "00:00:00" if not connected.
     */
    String getUptime() const;

    /**
     *  getReconnectCount()
     *  Returns total number of reconnections since boot.
     *  Useful for monitoring connection stability.
     */
    uint8_t getReconnectCount() const;

    // ── Callbacks ─────────────────────────────────────────────
    //  Register functions to be called on WiFi events.
    //  Use lambda or function pointer.
    //
    //  IMPORTANT: Keep callbacks SHORT and NON-BLOCKING.
    //  Callbacks run inside WiFiManager loop().
    //  Never use delay() or blocking code inside a callback.
    //
    //  Usage:
    //    SmartWiFi.onConnect([]() {
    //        myServer.begin(80);
    //    });
    //    SmartWiFi.onPortalStart([]() {
    //        myServer.stop();   // free port 80 for portal
    //    });

    /** Called when WiFi connects and valid IP obtained */
    void onConnect(std::function<void()> callback);

    /** Called when WiFi connection is lost */
    void onDisconnect(std::function<void()> callback);

    /** Called when captive portal SoftAP starts — free port 80 */
    void onPortalStart(std::function<void()> callback);

    /** Called when captive portal SoftAP stops — reclaim port 80 */
    void onPortalStop(std::function<void()> callback);

    /**
     *  openPortal()
     *  Deletes saved credentials and restarts device.
     *  On next boot captive portal will open automatically.
     *
     *  Use for:
     *    - Button press to reconfigure WiFi
     *    - Firebase/MQTT command to reset WiFi
     *    - Factory reset scenario
     *
     *  WARNING: Device will restart immediately.
     *  Save any pending data before calling.
     */
    void openPortal();

    /**
     *  isPortalActive()
     *  Returns true when captive portal SoftAP is running.
     *  Use this to stop any user web server on port 80
     *  before portal starts to avoid port conflict.
     *
     *  Usage:
     *    SmartWiFi.onPortalStart([]() { myServer.stop(); });
     *    SmartWiFi.onPortalStop([]()  { myServer.begin(80); });
     */
    bool isPortalActive() const;

    /**
     *  getStateString()
     *  Returns current state as human-readable string.
     *  Useful for local web UI and diagnostics page.
     */
    String getStateString() const;

private:

    // ── State machine ────────────────────────────────────────
    SmartWiFiState  _currentState;
    void            setState(SmartWiFiState newState);
    bool            _stateFirstRun;   ///< true on first loop() in new state

    // ── Diagnostics state ────────────────────────────────────
    bool          _wifiConnected;      ///< true = valid IP obtained
    bool          _debugEnabled;       ///< true = print Serial logs
    unsigned long _wifiConnectedSince; ///< millis() when connection confirmed

    // ── State handlers ───────────────────────────────────────
    void handleBoot();
    void handleLoadSettings();
    void handleConnectLast();
    void handleConnectPrimary();
    void handleConnectBackup();
    void handleConnected();
    void handleDisconnected();
    void handlePortal();

    // ── Connection helpers ───────────────────────────────────
    void     startConnection(const char* ssid, const char* password);
    bool     checkConnection();
    void     onConnected();
    void     printConnectionInfo();
    bool     isSameSSID(const char* a, const char* b);
    unsigned long _connectStartTime;   ///< When current attempt started
    unsigned long _dotPrintTime;       ///< Last dot printed
    unsigned long _disconnectTime;     ///< When disconnect happened
    unsigned long _connectedTime;      ///< When connection confirmed
    bool          _waitingForIP;       ///< Connected — waiting for DHCP IP
    bool          _isDhcpRetry;        ///< True during DHCP retry (preserves timeout)
    bool          _isRuntimeReconnect; ///< true=runtime disconnect false=boot
    bool          _triedWifi1;         ///< Already attempted WiFi1 in current cycle
    bool          _triedWifi2;         ///< Already attempted WiFi2 in current cycle
    uint8_t       _reconnectCount;     ///< Total reconnection counter
    void          resetCycleTracking();

    // ── Callbacks ─────────────────────────────────────────────
    std::function<void()> _onConnectCb;
    std::function<void()> _onDisconnectCb;
    std::function<void()> _onPortalStartCb;
    std::function<void()> _onPortalStopCb;

    // ── Portal ───────────────────────────────────────────────
    SmartWebServer     _server;                ///< Web server on port 80
    DNSServer          _dnsServer;             ///< Captive portal DNS server (port 53)
    bool               _portalStarted;         ///< SoftAP + server running
    bool               _routesRegistered;      ///< Web server routes registered once
    bool               _restartPending;        ///< Waiting to restart
    bool               _portalWifiConnected;   ///< WiFi connected while portal active
    unsigned long      _restartTime;           ///< When restart timer started
    unsigned long      _portalStartTime;       ///< When portal started
    unsigned long      _portalTimeoutMs;       ///< Configurable portal timeout
    PortalConnectState _portalConnectState;    ///< Live WiFi test state after /save
    unsigned long      _portalConnectStart;    ///< When live WiFi test started
    bool               _portalStatusDelivered; ///< True once browser fetched IP
    char               _portalConnectIP[16];   ///< Assigned STA IP address
    char               _portalConnectGateway[16]; ///< Assigned gateway IP
    int32_t            _portalConnectRSSI;     ///< Connected RSSI in dBm
    char               _portalFailReason[48];  ///< Failure reason for portal UI

    // ── Device identity, AP & mDNS config ────────────────────
    char              _deviceName[25];   ///< Portal SSID prefix (max 24 + null)
    char              _apPassword[65];   ///< Optional SoftAP WPA2 password (empty = open)
    bool              _customDeviceName; ///< True if setDeviceName() was called
    char              _hostname[33];     ///< Sanitized hostname (max 32 + null)
    bool              _customHostname;   ///< True if setHostname() was called
    bool              _mdnsEnabled;      ///< True = auto-start mDNS on connect
    bool              _mdnsRunning;      ///< True while mDNS responder is active

    // ── Custom parameters & Static IP ────────────────────────
    SmartWiFiParam    _params[WIFI_MAX_PARAMS];
    uint8_t           _paramCount;
    StaticIPConfig    _staticIP;
    bool              _staticConfigApplied;

    // ── RF / Antenna config ──────────────────────────────────
#if defined(ESP32)
    wifi_power_t      _txPower;
#elif defined(ESP8266)
    float             _txPowerDbm;
#endif
    bool              _txPowerSet;
    int8_t            _extAntSelectPin;
    bool              _extAntSelectLevel;
    int8_t            _extAntEnablePin;
    bool              _extAntEnableLevel;

    void startPortal();
    void stopPortal();
    void handleRoot();
    void handleSave();
    void handleScan();
    void handlePortalStatus();
    void handleRestart();
    void handleNotFound();
    void processPortalConnect();
    void applyHostname();
    void applyIPConfig();
    void applyTxPower();
    void applyExternalAntenna();
    void startMDNS();
    void stopMDNS();
    String buildPortalExtraHtml() const;
    void sanitizeHostname(const char* in, char* out, size_t outLen) const;

    // ── Credentials ──────────────────────────────────────────
    WiFiCredentials _wifi1;
    WiFiCredentials _wifi2;
    char            _lastSSID[33];
    bool            _hasWifi1;
    bool            _hasWifi2;
    bool            _hasLastSSID;

    // ── Filesystem ───────────────────────────────────────────
    bool _fsMounted;
    bool mountFilesystem();
    bool loadCredentials();
    bool loadLastSSID();
    bool loadNetworkConfig();
    bool loadParameters();
    bool saveCredentials();
    bool saveLastSSID();
    bool saveNetworkConfig();
    bool saveParameters();
    bool verifyFile(const char* path);
    bool validateSSID(const char* ssid);
    bool validateParamId(const char* id) const;

    // ── Timers ───────────────────────────────────────────────
    unsigned long _lastUpdateTime;

    // ── Serial & Identity helpers ────────────────────────────
    void _printUptime()            const;
    void _printBanner()            const;
    void _printCredentialStatus()  const;
    void _maskPassword(const char* pass, char* masked, size_t len) const;
    uint32_t _getChipId()          const;
    String _getDeviceName()        const;
};

// ─────────────────────────────────────────────────────────────
//  Global singleton
// ─────────────────────────────────────────────────────────────

extern SmartWiFiManager SmartWiFi;

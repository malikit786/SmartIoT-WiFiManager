/**
 * ============================================================
 *  SmartIoT Core - WiFi Manager
 *  File    : SmartWiFiManager.cpp
 *  Version : 1.2.1
 *  Target  : ESP8266 & ESP32 / Arduino Framework
 * ============================================================
 */

#include "SmartWiFiManager.h"
#include "PortalPages.h"
#include <ArduinoJson.h>

// ─────────────────────────────────────────────────────────────
//  Internal Serial logging (respects setDebug())
// ─────────────────────────────────────────────────────────────

#define WIFI_LOG(msg) \
    do { if (_debugEnabled) { _printUptime(); Serial.println(F(msg)); } } while(0)

#define WIFI_LOG_VAL(msg, val) \
    do { if (_debugEnabled) { _printUptime(); Serial.print(F(msg)); Serial.println(val); } } while(0)

// ─────────────────────────────────────────────────────────────
//  Global singleton
// ─────────────────────────────────────────────────────────────

SmartWiFiManager SmartWiFi;

// ─────────────────────────────────────────────────────────────
//  Constructor
// ─────────────────────────────────────────────────────────────

SmartWiFiManager::SmartWiFiManager()
    : _currentState(WIFI_UNINITIALISED)
    , _stateFirstRun(false)
    , _wifiConnected(false)
    , _debugEnabled(true)
    , _wifiConnectedSince(0)
    , _connectStartTime(0)
    , _dotPrintTime(0)
    , _disconnectTime(0)
    , _connectedTime(0)
    , _waitingForIP(false)
    , _isDhcpRetry(false)
    , _isRuntimeReconnect(false)
    , _triedWifi1(false)
    , _triedWifi2(false)
    , _reconnectCount(0)
    , _server(80)
    , _portalStarted(false)
    , _routesRegistered(false)
    , _restartPending(false)
    , _portalWifiConnected(false)
    , _restartTime(0)
    , _portalStartTime(0)
    , _portalTimeoutMs(WIFI_PORTAL_TIMEOUT_MS)
    , _portalConnectState(PORTAL_CONN_IDLE)
    , _portalConnectStart(0)
    , _portalStatusDelivered(false)
    , _portalConnectRSSI(0)
    , _customDeviceName(false)
    , _customHostname(false)
    , _mdnsEnabled(true)
    , _mdnsRunning(false)
    , _paramCount(0)
    , _staticConfigApplied(false)
#if defined(ESP32)
  #if defined(CONFIG_IDF_TARGET_ESP32C3)
    , _txPower(WIFI_ESP32C3_TX_POWER)
    , _txPowerSet(true)
  #else
    , _txPower(WIFI_POWER_19_5dBm)
    , _txPowerSet(false)
  #endif
#elif defined(ESP8266)
    , _txPowerDbm(20.5f)
    , _txPowerSet(false)
#endif
    , _extAntSelectPin(-1)
    , _extAntSelectLevel(true)
    , _extAntEnablePin(-1)
    , _extAntEnableLevel(false)
    , _hasWifi1(false)
    , _hasWifi2(false)
    , _hasLastSSID(false)
    , _fsMounted(false)
    , _lastUpdateTime(0)
{
    memset(&_wifi1,               0, sizeof(_wifi1));
    memset(&_wifi2,               0, sizeof(_wifi2));
    memset(_lastSSID,             0, sizeof(_lastSSID));
    memset(_portalConnectIP,      0, sizeof(_portalConnectIP));
    memset(_portalConnectGateway, 0, sizeof(_portalConnectGateway));
    memset(_portalFailReason,     0, sizeof(_portalFailReason));
    memset(_apPassword,           0, sizeof(_apPassword));
    memset(_hostname,             0, sizeof(_hostname));
    memset(_params,               0, sizeof(_params));
    _staticIP.enabled = false;
    _staticIP.ip      = IPAddress(0, 0, 0, 0);
    _staticIP.gateway = IPAddress(0, 0, 0, 0);
    _staticIP.subnet  = IPAddress(255, 255, 255, 0);
    _staticIP.dns     = IPAddress(8, 8, 8, 8);
    strlcpy(_deviceName, DEVICE_NAME, sizeof(_deviceName));
}

// ─────────────────────────────────────────────────────────────
//  Configuration Setters
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::setDeviceName(const char* deviceName)
{
    if (!deviceName || deviceName[0] == '\0') return;
    strlcpy(_deviceName, deviceName, sizeof(_deviceName));
    _customDeviceName = true;
}

void SmartWiFiManager::setAPPassword(const char* password)
{
    if (!password || password[0] == '\0')
    {
        memset(_apPassword, 0, sizeof(_apPassword));
        return;
    }

    size_t len = strlen(password);
    if (len < 8 || len > 63)
    {
        WIFI_LOG("[WiFi] WARNING: SoftAP password must be 8-63 chars - ignored");
        return;
    }

    strlcpy(_apPassword, password, sizeof(_apPassword));
}

void SmartWiFiManager::setPortalTimeout(unsigned long timeoutMs)
{
    // Minimum 30 seconds so user has time to enter credentials
    _portalTimeoutMs = (timeoutMs < 30000UL) ? 30000UL : timeoutMs;
}

void SmartWiFiManager::setDebug(bool enabled)
{
    _debugEnabled = enabled;
}

// ─────────────────────────────────────────────────────────────
//  RF / Antenna Configuration API
// ─────────────────────────────────────────────────────────────

#if defined(ESP32)
void SmartWiFiManager::setTxPower(wifi_power_t power)
{
    _txPower    = power;
    _txPowerSet = true;
}
#elif defined(ESP8266)
void SmartWiFiManager::setTxPower(float powerDbm)
{
    if (powerDbm < 0.0f)  powerDbm = 0.0f;
    if (powerDbm > 20.5f) powerDbm = 20.5f;
    _txPowerDbm = powerDbm;
    _txPowerSet = true;
}
#endif

void SmartWiFiManager::setExternalAntenna(int8_t selectPin,
                                          bool selectLevel,
                                          int8_t enablePin,
                                          bool enableLevel)
{
    _extAntSelectPin   = selectPin;
    _extAntSelectLevel = selectLevel;
    _extAntEnablePin   = enablePin;
    _extAntEnableLevel = enableLevel;
}

void SmartWiFiManager::applyExternalAntenna()
{
    if (_extAntEnablePin >= 0)
    {
        pinMode(_extAntEnablePin, OUTPUT);
        digitalWrite(_extAntEnablePin, _extAntEnableLevel ? HIGH : LOW);
    }
    if (_extAntSelectPin >= 0)
    {
        pinMode(_extAntSelectPin, OUTPUT);
        digitalWrite(_extAntSelectPin, _extAntSelectLevel ? HIGH : LOW);
        WIFI_LOG_VAL("[WiFi] External antenna switch enabled on GPIO: ", _extAntSelectPin);
    }
}

void SmartWiFiManager::applyTxPower()
{
    if (!_txPowerSet) return;
#if defined(ESP32)
    WiFi.setTxPower(_txPower);
#elif defined(ESP8266)
    WiFi.setOutputPower(_txPowerDbm);
#endif
}

// ─────────────────────────────────────────────────────────────
//  Custom Portal Parameters API
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::validateParamId(const char* id) const
{
    if (!id || id[0] == '\0') return false;
    size_t len = strlen(id);
    if (len > 24) return false;
    for (size_t i = 0; i < len; i++)
    {
        char c = id[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                  (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) return false;
    }
    return true;
}

bool SmartWiFiManager::addParameter(const char* id,
                                    const char* label,
                                    const char* defaultValue,
                                    uint8_t maxLen,
                                    const char* placeholder,
                                    bool isPassword)
{
    if (!validateParamId(id) || !label || label[0] == '\0') return false;

    if (maxLen == 0 || maxLen > 64) maxLen = 64;

    // Update existing parameter if same id already registered
    for (uint8_t i = 0; i < _paramCount; i++)
    {
        if (strcmp(_params[i].id, id) == 0)
        {
            strlcpy(_params[i].label, label, sizeof(_params[i].label));
            strlcpy(_params[i].value, defaultValue ? defaultValue : "", (size_t)maxLen + 1);
            strlcpy(_params[i].placeholder, placeholder ? placeholder : "", sizeof(_params[i].placeholder));
            _params[i].maxLen     = maxLen;
            _params[i].isPassword = isPassword;
            return true;
        }
    }

    if (_paramCount >= WIFI_MAX_PARAMS)
    {
        WIFI_LOG("[WiFi] WARNING: Max custom parameters reached");
        return false;
    }

    SmartWiFiParam& p = _params[_paramCount++];
    memset(&p, 0, sizeof(p));
    strlcpy(p.id,          id, sizeof(p.id));
    strlcpy(p.label,       label, sizeof(p.label));
    strlcpy(p.value,       defaultValue ? defaultValue : "", (size_t)maxLen + 1);
    strlcpy(p.placeholder, placeholder ? placeholder : "", sizeof(p.placeholder));
    p.maxLen     = maxLen;
    p.isPassword = isPassword;
    return true;
}

String SmartWiFiManager::getParameter(const char* id) const
{
    if (!id || id[0] == '\0') return String("");
    for (uint8_t i = 0; i < _paramCount; i++)
    {
        if (strcmp(_params[i].id, id) == 0)
            return String(_params[i].value);
    }
    return String("");
}

bool SmartWiFiManager::setParameter(const char* id, const char* value)
{
    if (!id || id[0] == '\0') return false;
    for (uint8_t i = 0; i < _paramCount; i++)
    {
        if (strcmp(_params[i].id, id) == 0)
        {
            strlcpy(_params[i].value, value ? value : "", (size_t)_params[i].maxLen + 1);
            if (_fsMounted) saveParameters();
            return true;
        }
    }
    return false;
}

uint8_t SmartWiFiManager::getParameterCount() const
{
    return _paramCount;
}

bool SmartWiFiManager::clearParameters()
{
    if (!mountFilesystem()) return false;
    if (LittleFS.exists(WIFI_PARAMS_FILE))
    {
        LittleFS.remove(WIFI_PARAMS_FILE);
        WIFI_LOG("[WiFi] /params.json deleted");
    }
    for (uint8_t i = 0; i < _paramCount; i++)
    {
        _params[i].value[0] = '\0';
    }
    return true;
}

// ─────────────────────────────────────────────────────────────
//  Static IP API
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::setStaticIP(IPAddress ip,
                                   IPAddress gateway,
                                   IPAddress subnet,
                                   IPAddress dns)
{
    _staticIP.enabled = true;
    _staticIP.ip      = ip;
    _staticIP.gateway = gateway;
    _staticIP.subnet  = subnet;
    _staticIP.dns     = (dns[0] != 0) ? dns : IPAddress(8, 8, 8, 8);
}

void SmartWiFiManager::clearStaticIP()
{
    _staticIP.enabled = false;
    _staticIP.ip      = IPAddress(0, 0, 0, 0);
    _staticIP.gateway = IPAddress(0, 0, 0, 0);
    _staticIP.subnet  = IPAddress(255, 255, 255, 0);
    _staticIP.dns     = IPAddress(8, 8, 8, 8);
    if (_fsMounted && LittleFS.exists(WIFI_NET_FILE))
    {
        LittleFS.remove(WIFI_NET_FILE);
        WIFI_LOG("[WiFi] /net.json deleted");
    }
}

bool SmartWiFiManager::isStaticIPEnabled() const
{
    return _staticIP.enabled;
}

// ─────────────────────────────────────────────────────────────
//  mDNS & Hostname API
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::sanitizeHostname(const char* in, char* out, size_t outLen) const
{
    if (!out || outLen == 0) return;
    size_t pos = 0;
    if (in)
    {
        for (size_t i = 0; in[i] != '\0' && pos < outLen - 1; i++)
        {
            char c = in[i];
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            {
                out[pos++] = c;
            }
            else if ((c == '-' || c == '_' || c == ' ') && pos > 0 && out[pos - 1] != '-')
            {
                out[pos++] = '-';
            }
        }
    }
    // Strip trailing hyphen
    while (pos > 0 && out[pos - 1] == '-') pos--;
    out[pos] = '\0';

    if (pos == 0)
    {
        strlcpy(out, "smartiot", outLen);
    }
}

void SmartWiFiManager::setHostname(const char* hostname)
{
    if (!hostname || hostname[0] == '\0') return;
    sanitizeHostname(hostname, _hostname, sizeof(_hostname));
    _customHostname = true;
}

void SmartWiFiManager::enableMDNS(bool enabled)
{
    _mdnsEnabled = enabled;
    if (!enabled) stopMDNS();
}

String SmartWiFiManager::getHostname() const
{
    if (_customHostname && _hostname[0] != '\0')
        return String(_hostname);

    char buf[33];
    String dev = _getDeviceName();
    sanitizeHostname(dev.c_str(), buf, sizeof(buf));
    return String(buf);
}

bool SmartWiFiManager::isMDNSRunning() const
{
    return _mdnsRunning;
}

void SmartWiFiManager::applyHostname()
{
    String host = getHostname();
#if defined(ESP32)
    WiFi.setHostname(host.c_str());
#else
    WiFi.hostname(host.c_str());
#endif
}

void SmartWiFiManager::applyIPConfig()
{
    if (_staticIP.enabled && _staticIP.ip[0] != 0)
    {
        WiFi.config(_staticIP.ip, _staticIP.gateway, _staticIP.subnet, _staticIP.dns);
        _staticConfigApplied = true;
        WIFI_LOG_VAL("[WiFi] Static IP configured: ", _staticIP.ip.toString().c_str());
    }
    else if (_staticConfigApplied)
    {
        // Reset stack back to DHCP when switching from static IP to DHCP
        IPAddress zero(0, 0, 0, 0);
        WiFi.config(zero, zero, zero);
        _staticConfigApplied = false;
        WIFI_LOG("[WiFi] IP mode reset to DHCP");
    }
}

void SmartWiFiManager::startMDNS()
{
    if (!_mdnsEnabled) return;

    stopMDNS();

    String host = getHostname();
    if (MDNS.begin(host.c_str()))
    {
        MDNS.addService("http", "tcp", 80);
        _mdnsRunning = true;
        if (_debugEnabled)
        {
            _printUptime();
            Serial.print(F("[WiFi] mDNS started: http://"));
            Serial.print(host);
            Serial.println(F(".local"));
        }
    }
    else
    {
        _mdnsRunning = false;
        WIFI_LOG("[WiFi] mDNS start failed");
    }
}

void SmartWiFiManager::stopMDNS()
{
    if (!_mdnsRunning) return;
    MDNS.end();
    _mdnsRunning = false;
}

void SmartWiFiManager::factoryReset()
{
    WIFI_LOG("[WiFi] factoryReset() called - erasing all saved config...");

    stopMDNS();
    stopPortal();
    clearCredentials();
    clearStaticIP();
    clearParameters();

    WIFI_LOG("[WiFi] Restarting into clean setup portal...");
    if (_debugEnabled) Serial.flush();
    delay(200);
    ESP.restart();
}

bool SmartWiFiManager::clearCredentials()
{
    if (!mountFilesystem())
    {
        WIFI_LOG("[WiFi] Filesystem mount failed in clearCredentials()");
        return false;
    }

    if (LittleFS.exists(WIFI_CONFIG_FILE))
    {
        LittleFS.remove(WIFI_CONFIG_FILE);
        WIFI_LOG("[WiFi] /wifi.json deleted");
    }

    if (LittleFS.exists(WIFI_LAST_FILE))
    {
        LittleFS.remove(WIFI_LAST_FILE);
        WIFI_LOG("[WiFi] /last.json deleted");
    }

    memset(&_wifi1,   0, sizeof(_wifi1));
    memset(&_wifi2,   0, sizeof(_wifi2));
    memset(_lastSSID, 0, sizeof(_lastSSID));
    _hasWifi1    = false;
    _hasWifi2    = false;
    _hasLastSSID = false;

    return true;
}

// ─────────────────────────────────────────────────────────────
//  begin()
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::begin(const char* deviceName)
{
    if (deviceName && deviceName[0] != '\0')
    {
        strlcpy(_deviceName, deviceName, sizeof(_deviceName));
    }

    if (_debugEnabled)
    {
#if defined(ESP8266) || !defined(ARDUINO_USB_CDC_ON_BOOT) || (ARDUINO_USB_CDC_ON_BOOT == 0)
        if (Serial.baudRate() == 0)
        {
            Serial.begin(115200);
            delay(300);
        }
#else
        Serial.begin(115200);
        delay(300);
#endif
    }

    _lastUpdateTime = millis();

    _printBanner();
    setState(WIFI_BOOT);
}

// ─────────────────────────────────────────────────────────────
//  loop()
//  Never blocks - always returns immediately
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::loop()
{
    switch (_currentState)
    {
        case WIFI_BOOT:            handleBoot();          break;
        case WIFI_LOAD_SETTINGS:   handleLoadSettings();  break;
        case WIFI_PORTAL:          handlePortal();        break;

        case WIFI_CONNECT_LAST:      handleConnectLast();    break;
        case WIFI_CONNECT_PRIMARY:   handleConnectPrimary(); break;
        case WIFI_CONNECT_BACKUP:    handleConnectBackup();  break;
        case WIFI_CONNECTED:         handleConnected();      break;
        case WIFI_DISCONNECTED:      handleDisconnected();   break;

        case WIFI_UNINITIALISED:
            if (millis() - _lastUpdateTime >= WIFI_SERIAL_INTERVAL_MS)
            {
                _lastUpdateTime = millis();
                WIFI_LOG("[WiFi] WARNING: loop() called before begin()");
            }
            break;
    }

    yield();
}

// ─────────────────────────────────────────────────────────────
//  getState() / hasCredentials()
// ─────────────────────────────────────────────────────────────

SmartWiFiState SmartWiFiManager::getState() const { return _currentState; }
bool SmartWiFiManager::hasCredentials()     const { return _hasWifi1; }

// ─────────────────────────────────────────────────────────────
//  setState()
//  Only authorised path for all state transitions
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::setState(SmartWiFiState newState)
{
    if (_currentState == newState) return;

    _currentState  = newState;
    _stateFirstRun = true;   // signal handlers to run entry logic
    _waitingForIP  = false;
    _isDhcpRetry   = false;
}

void SmartWiFiManager::resetCycleTracking()
{
    _triedWifi1 = false;
    _triedWifi2 = false;
}

// ─────────────────────────────────────────────────────────────
//  handleBoot()
//  Clean WiFi stack - runs once
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handleBoot()
{
    WIFI_LOG("[WiFi] ---- Boot ----");
    WIFI_LOG("[WiFi] Initialising WiFi stack...");

    _isRuntimeReconnect = false;   // boot - use full timeouts

    applyExternalAntenna();

    WiFi.mode(WIFI_STA);
    applyTxPower();
    WIFI_LOG("[WiFi] Mode: Station only");

    WiFi.persistent(false);
    WIFI_LOG("[WiFi] SDK auto-save: Disabled");

#if defined(ESP32)
    WiFi.disconnect(false, true);   // keep WIFI_STA active, erase saved AP
#else
    WiFi.disconnect(true);
#endif
    WIFI_LOG("[WiFi] SDK credentials: Cleared");

    WIFI_LOG("[WiFi] WiFi stack ready");

    setState(WIFI_LOAD_SETTINGS);
}

// ─────────────────────────────────────────────────────────────
//  handleLoadSettings()
//  Mount LittleFS - load credentials - decide next state
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handleLoadSettings()
{
    WIFI_LOG("[WiFi] ---- Load Settings ----");

    if (!mountFilesystem())
    {
        WIFI_LOG("[WiFi] Formatting filesystem...");
        LittleFS.format();
        if (!LittleFS.begin())
        {
            WIFI_LOG("[WiFi] Filesystem error - starting portal");
            setState(WIFI_PORTAL);
            return;
        }
        _fsMounted = true;
        WIFI_LOG("[WiFi] Filesystem formatted OK");
    }

    // Always load saved custom parameters & network settings first
    // so they pre-fill in the portal even when WiFi credentials are absent
    loadParameters();
    loadNetworkConfig();

    if (!loadCredentials())
    {
        WIFI_LOG("[WiFi] No credentials found");
        WIFI_LOG("[WiFi] Starting captive portal for setup...");
        setState(WIFI_PORTAL);
        return;
    }

    // Load last SSID from separate file - safe even if corrupt
    loadLastSSID();

    // Ensure last SSID actually matches a saved credential
    if (_hasLastSSID)
    {
        bool matchesSaved = (_hasWifi1 && isSameSSID(_wifi1.ssid, _lastSSID)) ||
                            (_hasWifi2 && isSameSSID(_wifi2.ssid, _lastSSID));
        if (!matchesSaved)
        {
            WIFI_LOG("[WiFi] Stale last SSID does not match saved credentials - cleared");
            memset(_lastSSID, 0, sizeof(_lastSSID));
            _hasLastSSID = false;
            LittleFS.remove(WIFI_LAST_FILE);
        }
    }

    _printCredentialStatus();
    resetCycleTracking();

    if (_hasLastSSID)
    {
        WIFI_LOG_VAL("[WiFi] Will try last network: ", _lastSSID);
        setState(WIFI_CONNECT_LAST);
    }
    else if (_hasWifi1)
    {
        WIFI_LOG("[WiFi] No last network - trying WiFi1");
        setState(WIFI_CONNECT_PRIMARY);
    }
    else
    {
        WIFI_LOG("[WiFi] No usable credentials - starting portal");
        setState(WIFI_PORTAL);
    }
}

// ─────────────────────────────────────────────────────────────
//  handleConnectLast()
//  Try last connected network - 120 second timeout
//  This gives the router time to boot after a power cut
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handleConnectLast()
{
    // ── Entry - first time in this state ────────────────────
    if (_stateFirstRun)
    {
        _stateFirstRun = false;

        // Find which credential matches the last SSID
        // Password comes from WiFi1 or WiFi2 - whichever matches
        const char* password = "";
        if (_hasWifi1 && isSameSSID(_wifi1.ssid, _lastSSID))
        {
            password    = _wifi1.password;
            _triedWifi1 = true;
        }
        else if (_hasWifi2 && isSameSSID(_wifi2.ssid, _lastSSID))
        {
            password    = _wifi2.password;
            _triedWifi2 = true;
        }

        startConnection(_lastSSID, password);
        return;
    }

    // ── Check if connected ───────────────────────────────────
    if (checkConnection()) return;   // connected - done

    // ── Progress dot every 10 seconds ───────────────────────
    if (millis() - _dotPrintTime >= WIFI_DOT_INTERVAL_MS)
    {
        _dotPrintTime = millis();
        WIFI_LOG("[WiFi] ...");
    }

    // ── Timeout - 120 seconds (boot) / 60 seconds (runtime) ─
    unsigned long timeout = _isRuntimeReconnect
                          ? WIFI_TIMEOUT_LAST_RUNTIME_MS
                          : WIFI_TIMEOUT_LAST_MS;

    if (millis() - _connectStartTime >= timeout)
    {
        WIFI_LOG_VAL("[WiFi] Timeout: ", _lastSSID);

        // Try remaining untried network without repeating the same SSID
        if (_hasWifi1 && !_triedWifi1)
        {
            WIFI_LOG("[WiFi] Trying WiFi1...");
            setState(WIFI_CONNECT_PRIMARY);
        }
        else if (_hasWifi2 && !_triedWifi2)
        {
            WIFI_LOG("[WiFi] Trying WiFi2...");
            setState(WIFI_CONNECT_BACKUP);
        }
        else
        {
            WIFI_LOG("[WiFi] All networks failed - starting portal");
            setState(WIFI_PORTAL);
        }
    }
}

// ─────────────────────────────────────────────────────────────
//  handleConnectPrimary()
//  Try WiFi1 - 60 second timeout
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handleConnectPrimary()
{
    if (_stateFirstRun)
    {
        _stateFirstRun = false;
        _triedWifi1    = true;
        startConnection(_wifi1.ssid, _wifi1.password);
        return;
    }

    if (checkConnection()) return;

    if (millis() - _dotPrintTime >= WIFI_DOT_INTERVAL_MS)
    {
        _dotPrintTime = millis();
        WIFI_LOG("[WiFi] ...");
    }

    if (millis() - _connectStartTime >= WIFI_TIMEOUT_PRIMARY_MS)
    {
        WIFI_LOG_VAL("[WiFi] Timeout: ", _wifi1.ssid);

        if (_hasWifi2 && !_triedWifi2)
        {
            WIFI_LOG("[WiFi] Trying WiFi2...");
            setState(WIFI_CONNECT_BACKUP);
        }
        else
        {
            WIFI_LOG("[WiFi] All networks failed - starting portal");
            setState(WIFI_PORTAL);
        }
    }
}

// ─────────────────────────────────────────────────────────────
//  handleConnectBackup()
//  Try WiFi2 - 60 second timeout
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handleConnectBackup()
{
    if (_stateFirstRun)
    {
        _stateFirstRun = false;
        _triedWifi2    = true;
        startConnection(_wifi2.ssid, _wifi2.password);
        return;
    }

    if (checkConnection()) return;

    if (millis() - _dotPrintTime >= WIFI_DOT_INTERVAL_MS)
    {
        _dotPrintTime = millis();
        WIFI_LOG("[WiFi] ...");
    }

    if (millis() - _connectStartTime >= WIFI_TIMEOUT_BACKUP_MS)
    {
        WIFI_LOG_VAL("[WiFi] Timeout: ", _wifi2.ssid);

        if (_hasWifi1 && !_triedWifi1)
        {
            WIFI_LOG("[WiFi] Trying WiFi1...");
            setState(WIFI_CONNECT_PRIMARY);
        }
        else
        {
            WIFI_LOG("[WiFi] All networks failed - starting portal");
            setState(WIFI_PORTAL);
        }
    }
}

// ─────────────────────────────────────────────────────────────
//  handleConnected()
//  Steady state - WiFi link is up
//  Monitor connection - detect if it drops
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handleConnected()
{
    // ── Entry - runs once when state entered ─────────────────
    if (_stateFirstRun)
    {
        _stateFirstRun = false;
        // Connection info already printed in onConnected()
        // where IP is guaranteed valid
        return;
    }

    // ── Service mDNS on ESP8266 ──────────────────────────────
#if defined(ESP8266)
    if (_mdnsRunning)
    {
        MDNS.update();
    }
#endif

    // ── Monitor connection health ────────────────────────────
    if (WiFi.status() != WL_CONNECTED)
    {
        WIFI_LOG("[WiFi] Connection lost");
        WIFI_LOG_VAL("[WiFi] Was connected to: ", _lastSSID);
        _disconnectTime = millis();
        setState(WIFI_DISCONNECTED);
    }
}

// ─────────────────────────────────────────────────────────────
//  handleDisconnected()
//  Runtime disconnect handler
//
//  Strategy:
//    Wait WIFI_RUNTIME_SWITCH_MS (2 min) before trying another
//    This avoids unnecessary switching on temporary drops
//    Firmware keeps running - only cloud comm pauses
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handleDisconnected()
{
    if (_stateFirstRun)
    {
        _stateFirstRun      = false;
        _wifiConnected      = false;
        _wifiConnectedSince = 0;
        _dotPrintTime       = millis();

        stopMDNS();

        // Fire disconnect callback
        if (_onDisconnectCb) _onDisconnectCb();

        WIFI_LOG("[WiFi] Firmware continues running");
        WIFI_LOG("[WiFi] Waiting before switching network...");
    }

    // ── Progress dot every 10 seconds ───────────────────────
    if (millis() - _dotPrintTime >= WIFI_DOT_INTERVAL_MS)
    {
        _dotPrintTime = millis();
        WIFI_LOG("[WiFi] ...");
    }

    // ── Wait WIFI_RUNTIME_SWITCH_MS then restart sequence ───
    if (millis() - _disconnectTime >= WIFI_RUNTIME_SWITCH_MS)
    {
        WIFI_LOG("[WiFi] Restarting connection sequence...");
        _reconnectCount++;
        _isRuntimeReconnect = true;   // runtime - use shorter timeouts
        resetCycleTracking();

        if (_hasLastSSID)
            setState(WIFI_CONNECT_LAST);
        else if (_hasWifi1)
            setState(WIFI_CONNECT_PRIMARY);
        else
            setState(WIFI_PORTAL);
    }
}

// ─────────────────────────────────────────────────────────────
//  startConnection()
//  Begin a WiFi connection attempt - non-blocking
//  WiFi.begin() called once - status polled in loop()
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::startConnection(const char* ssid, const char* password)
{
    WIFI_LOG_VAL("[WiFi] Connecting to: ", ssid);

    // Clear previous STA session before starting a fresh attempt
#if defined(ESP32)
    WiFi.mode(WIFI_STA);
    applyTxPower();
    WiFi.disconnect(false);         // keep STA radio started on ESP32
#else
    // disconnect(true) clears ESP8266 SDK internal cache
    // Without this, runtime reconnect can get fake WL_CONNECTED with RSSI=31
    WiFi.disconnect(true);
    applyTxPower();
#endif

    // Apply hostname and Static IP / DHCP config before associating
    applyHostname();
    applyIPConfig();

    // Pass nullptr for open networks (required for reliable open-AP connect on ESP32)
    const char* passArg = (password && password[0] != '\0') ? password : nullptr;
    WiFi.begin(ssid, passArg);

    // Preserve _connectStartTime on DHCP retries so state timeout still expires
    if (!_isDhcpRetry)
    {
        _connectStartTime = millis();
    }
    _isDhcpRetry  = false;
    _dotPrintTime = millis();
    _waitingForIP = false;
}

// ─────────────────────────────────────────────────────────────
//  checkConnection()
//  Poll WiFi.status() - wait for DHCP IP - then transition
//
//  Two stage process:
//  Stage 1: Wait for WL_CONNECTED
//  Stage 2: Wait for valid IP (DHCP complete)
//
//  If DHCP fails - disconnect and retry fresh
//  Never proceed with (IP unset)
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::checkConnection()
{
    if (WiFi.status() != WL_CONNECTED) return false;

    // Stage 1 complete - WiFi associated
    // Now wait for DHCP to assign a valid IP
    if (!_waitingForIP)
    {
        _waitingForIP  = true;
        _connectedTime = millis();
        return false;
    }

    // Stage 2 - check if IP is valid
    IPAddress ip = WiFi.localIP();
    bool ipValid = (ip[0] != 0);   // 0.0.0.0 means DHCP not done yet

    if (ipValid)
    {
        // IP confirmed - connection fully established
        onConnected();
        return true;
    }

    // Still waiting for DHCP
    if (millis() - _connectedTime < WIFI_IP_WAIT_MS)
    {
        return false;   // keep waiting
    }

    // DHCP timeout - IP never arrived
    // Disconnect and force startConnection() again via _stateFirstRun
    // CRITICAL: do NOT reset _connectStartTime here
    // The state-level timeout must continue counting toward expiry
    // so that WiFi2 eventually gets tried
    WIFI_LOG("[WiFi] DHCP failed - disconnecting and retrying...");
#if defined(ESP32)
    WiFi.disconnect(false);
#else
    WiFi.disconnect(true);   // clear SDK cache on retry too
#endif

    _waitingForIP  = false;
    _isDhcpRetry   = true;   // preserve _connectStartTime in startConnection()
    _stateFirstRun = true;   // force startConnection() next loop

    return false;
}

// ─────────────────────────────────────────────────────────────
//  onConnected()
//  Called when WiFi connected AND IP confirmed
//
//  Key fix:
//    NEVER touch /wifi.json here - credentials must stay safe
//    Only write /last.json - small separate file
//    Even if /last.json corrupts - credentials are safe
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::onConnected()
{
    // Save last connected SSID in memory
    String ssid = WiFi.SSID();
    strlcpy(_lastSSID, ssid.c_str(), sizeof(_lastSSID));
    _hasLastSSID = true;

    // Set diagnostics state
    _wifiConnected      = true;
    _wifiConnectedSince = millis();

    // Start mDNS responder (http://<hostname>.local)
    startMDNS();

    // Fire connect callback
    if (_onConnectCb) _onConnectCb();

    // Print here - IP is guaranteed valid at this exact moment
    printConnectionInfo();

    // Save last SSID to its own small file
    saveLastSSID();

    setState(WIFI_CONNECTED);
}

// ─────────────────────────────────────────────────────────────
//  printConnectionInfo()
//  Print full connection details to Serial
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::printConnectionInfo()
{
    WIFI_LOG_VAL("[WiFi] Connected: ",    WiFi.SSID().c_str());
    WIFI_LOG_VAL("[WiFi] IP Address: ",   WiFi.localIP().toString().c_str());
    WIFI_LOG_VAL("[WiFi] IP Mode: ",      _staticIP.enabled ? "Static" : "DHCP");
    WIFI_LOG_VAL("[WiFi] Gateway: ",      WiFi.gatewayIP().toString().c_str());
    WIFI_LOG_VAL("[WiFi] RSSI: ",         WiFi.RSSI());
    WIFI_LOG_VAL("[WiFi] Reconnects: ",   _reconnectCount);
}

// ─────────────────────────────────────────────────────────────
//  isSameSSID()
//  Case-sensitive SSID comparison
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::isSameSSID(const char* a, const char* b)
{
    return (strcmp(a, b) == 0);
}

// ─────────────────────────────────────────────────────────────
//  handlePortal()
//  Non-blocking portal handler - called every loop()
//
//  Entry (first run):
//    - Start SoftAP
//    - Start web server
//    - Register routes
//
//  Every run:
//    - Handle incoming HTTP requests
//    - Check portal timeout
//    - Check restart pending
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handlePortal()
{
    // ── Entry logic - runs once when state is entered ────────
    if (_stateFirstRun)
    {
        _stateFirstRun = false;
        startPortal();
    }

    // ── Live WiFi connection test after /save ────────────────
    if (_portalConnectState == PORTAL_CONN_CONNECTING)
    {
        processPortalConnect();
    }

    // ── Restart pending - wait then restart ──────────────────
    if (_restartPending)
    {
        unsigned long restartDelay = WIFI_PORTAL_RESTART_DELAY_MS;
        if (_portalConnectState == PORTAL_CONN_CONNECTED)
        {
            restartDelay = _portalStatusDelivered
                         ? WIFI_PORTAL_IP_DISPLAY_MS
                         : WIFI_PORTAL_IP_FALLBACK_RESTART_MS;
        }

        if (millis() - _restartTime >= restartDelay)
        {
            WIFI_LOG("[WiFi] Restarting now...");
            Serial.flush();
            ESP.restart();
        }
        _dnsServer.processNextRequest();
        _server.handleClient();
        return;
    }

    // ── Bug 6 Fix: Monitor WiFi while portal is active ───────
    // Log connection status but DO NOT change state (Bug 7)
    // Portal stays open regardless of WiFi status
    if (_portalConnectState == PORTAL_CONN_IDLE)
    {
        if (WiFi.status() == WL_CONNECTED)
        {
            // Only log once when connection detected
            if (!_portalWifiConnected)
            {
                _portalWifiConnected = true;
                WIFI_LOG_VAL("[WiFi] Network connected while portal active: ", WiFi.SSID().c_str());
                WIFI_LOG_VAL("[WiFi] IP Address: ", WiFi.localIP().toString().c_str());
                WIFI_LOG("[WiFi] Portal remains open for configuration");
            }
        }
        else
        {
            // Reset flag if disconnected
            if (_portalWifiConnected)
            {
                _portalWifiConnected = false;
                WIFI_LOG("[WiFi] Network disconnected - portal still active");
            }
        }
    }

    // ── Handle captive DNS + incoming HTTP requests ──────────
    _dnsServer.processNextRequest();
    _server.handleClient();

    // ── Portal timeout (default 3 minutes) ───────────────────
    if (millis() - _portalStartTime >= _portalTimeoutMs)
    {
        WIFI_LOG("[WiFi] Portal timeout - no configuration received");
        stopPortal();

        if (_hasWifi1)
        {
            WIFI_LOG("[WiFi] Trying saved credentials...");
            resetCycleTracking();
            setState(_hasLastSSID ? WIFI_CONNECT_LAST : WIFI_CONNECT_PRIMARY);
        }
        else
        {
            WIFI_LOG("[WiFi] No credentials - restarting portal");
            _stateFirstRun   = true;
            _portalStartTime = millis();
        }
    }
}

// ─────────────────────────────────────────────────────────────
//  startPortal()
//  Start SoftAP, captive DNS, and web server
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::startPortal()
{
    WIFI_LOG("[WiFi] ---- Portal ----");

    // Fire portal start callback BEFORE binding port 80
    // so user application can stop its own web server first
    if (_onPortalStartCb) _onPortalStartCb();

    String apName = _getDeviceName();

    // Start SoftAP (open by default, or WPA2 if setAPPassword() was configured)
    WiFi.mode(WIFI_AP_STA);
    if (_apPassword[0] != '\0')
        WiFi.softAP(apName.c_str(), _apPassword);
    else
        WiFi.softAP(apName.c_str());
#if defined(ESP32)
    // Allow ESP32 LwIP SoftAP interface to assign 192.168.4.1 before DNS starts
    delay(100);
#endif
    applyTxPower();

    IPAddress apIP = WiFi.softAPIP();

    WIFI_LOG_VAL("[WiFi] SoftAP started: ", apName.c_str());
    WIFI_LOG_VAL("[WiFi] Portal IP: ", apIP.toString().c_str());

    // Start wildcard DNS server for automatic captive portal popup
    _dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
    _dnsServer.start(53, "*", apIP);

    // Register web server routes once (avoids duplicate handlers across restarts)
    if (!_routesRegistered)
    {
        _server.on("/",            HTTP_GET,  [this]() { handleRoot(); });
        _server.on("/save",        HTTP_POST, [this]() { handleSave(); });
        _server.on("/scan",        HTTP_GET,  [this]() { handleScan(); });
        _server.on("/status",      HTTP_GET,  [this]() { handlePortalStatus(); });
        _server.on("/restart",     HTTP_POST, [this]() { handleRestart(); });
        _server.on("/favicon.ico", HTTP_GET,  [this]() { _server.send(204, "text/plain", ""); });
        _server.onNotFound(                   [this]() { handleNotFound(); });
        _routesRegistered = true;
    }

    _server.begin();
    WIFI_LOG("[WiFi] Web server & DNS started");
    WIFI_LOG("[WiFi] Waiting for configuration...");

    _portalStarted         = true;
    _portalWifiConnected   = false;
    _restartPending        = false;
    _portalConnectState    = PORTAL_CONN_IDLE;
    _portalStatusDelivered = false;
    _portalStartTime       = millis();
}

// ─────────────────────────────────────────────────────────────
//  stopPortal()
//  Stop DNS, web server, and SoftAP cleanly
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::stopPortal()
{
    if (!_portalStarted) return;

    _dnsServer.stop();
    _server.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    applyTxPower();
    _portalStarted         = false;
    _portalWifiConnected   = false;
    _restartPending        = false;
    _portalConnectState    = PORTAL_CONN_IDLE;
    _portalStatusDelivered = false;

    WIFI_LOG("[WiFi] Portal stopped");

    // Fire portal stop callback AFTER port 80 is released
    // so user application can safely reclaim port 80
    if (_onPortalStopCb) _onPortalStopCb();
}

// ─────────────────────────────────────────────────────────────
//  handleRoot()
//  GET / - serve configuration page
// ─────────────────────────────────────────────────────────────

String SmartWiFiManager::buildPortalExtraHtml() const
{
    String html;
    html.reserve(512 + _paramCount * 220);

    // Custom application parameters (only rendered if user registered any)
    if (_paramCount > 0)
    {
        html += F("<h2>Device Configuration</h2>");
        for (uint8_t i = 0; i < _paramCount; i++)
        {
            html += PortalPages::buildCustomParamField(
                _params[i].id,
                _params[i].label,
                _params[i].value,
                _params[i].placeholder,
                _params[i].maxLen,
                _params[i].isPassword
            );
        }
    }

    // Optional collapsible Static IP section
    String ipStr = (_staticIP.ip[0] != 0) ? _staticIP.ip.toString() : String("");
    String gwStr = (_staticIP.gateway[0] != 0) ? _staticIP.gateway.toString() : String("");
    String snStr = (_staticIP.subnet[0] != 0) ? _staticIP.subnet.toString() : String("255.255.255.0");
    String dnStr = (_staticIP.dns[0] != 0) ? _staticIP.dns.toString() : String("8.8.8.8");

    html += PortalPages::buildStaticIPSection(_staticIP.enabled, ipStr, gwStr, snStr, dnStr);
    return html;
}

void SmartWiFiManager::handleRoot()
{
    WIFI_LOG("[WiFi] Client connected to portal");
    _portalStartTime = millis();   // extend timeout while user is active

    if (_portalConnectState == PORTAL_CONN_FAILED)
    {
        _portalConnectState = PORTAL_CONN_IDLE;
    }

    if (_portalConnectState != PORTAL_CONN_CONNECTING &&
        WiFi.scanComplete() != WIFI_SCAN_RUNNING)
    {
        WiFi.scanNetworks(true);   // async scan - non-blocking
    }

    _server.send(200, "text/html",
        PortalPages::buildPortalPage(_getDeviceName(), "", buildPortalExtraHtml()));
}

// ─────────────────────────────────────────────────────────────
//  handleScan()
//  GET /scan - return scan results as HTML rows
//  Called by page JavaScript after scan completes
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handleScan()
{
    // Do not start a radio scan while testing a WiFi connection
    if (_portalConnectState == PORTAL_CONN_CONNECTING)
    {
        _server.send(200, "text/plain", "scanning");
        return;
    }

    if (_server.hasArg("refresh"))
    {
        WiFi.scanDelete();
        WiFi.scanNetworks(true);
        _server.send(200, "text/plain", "scanning");
        return;
    }

    int n = WiFi.scanComplete();

    if (n == WIFI_SCAN_RUNNING)
    {
        // Scan still in progress - tell page to wait
        _server.send(200, "text/plain", "scanning");
        return;
    }

    if (n < 0)
    {
        // WIFI_SCAN_FAILED (-2): no scan running yet - start one and keep polling
        WiFi.scanNetworks(true);
        _server.send(200, "text/plain", "scanning");
        return;
    }

    if (n == 0)
    {
        WiFi.scanDelete();
        _server.send(200, "text/plain", "none");
        return;
    }

    WIFI_LOG_VAL("[WiFi] Scan complete - networks found: ", n);
    String result = PortalPages::buildScanResults(n);
    WiFi.scanDelete();
    _server.send(200, "text/html", result);
}

// ─────────────────────────────────────────────────────────────
//  handleSave()
//  POST /save - receive and save credentials from form
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handleSave()
{
    WIFI_LOG("[WiFi] Credentials received from portal");

    // Read form fields
    String w1ssid = _server.arg("wifi1_ssid");
    String w1pass = _server.arg("wifi1_pass");
    String w2ssid = _server.arg("wifi2_ssid");
    String w2pass = _server.arg("wifi2_pass");

    w1ssid.trim();
    w2ssid.trim();

    // Validate - WiFi1 SSID must be 1..32 bytes and password <= 64 bytes
    if (!validateSSID(w1ssid.c_str()) || w1pass.length() > 64)
    {
        WIFI_LOG("[WiFi] Save rejected - invalid WiFi1 credentials");
        _server.send(400, "text/html",
            "<!DOCTYPE html><html><body style='font-family:Arial;background:#1a1a2e;"
            "color:#eee;text-align:center;padding:30px;'>"
            "<h2 style='color:#e94560;'>Invalid WiFi 1 SSID or Password</h2>"
            "<p>SSID must be 1-32 characters and password up to 64 characters.</p>"
            "<a href='/' style='color:#0f9b8e;'>Go Back</a></body></html>");
        return;
    }

    if (w2ssid.length() > 0 && (!validateSSID(w2ssid.c_str()) || w2pass.length() > 64))
    {
        WIFI_LOG("[WiFi] Save rejected - invalid WiFi2 credentials");
        _server.send(400, "text/html",
            "<!DOCTYPE html><html><body style='font-family:Arial;background:#1a1a2e;"
            "color:#eee;text-align:center;padding:30px;'>"
            "<h2 style='color:#e94560;'>Invalid WiFi 2 SSID or Password</h2>"
            "<p>SSID must be 1-32 characters and password up to 64 characters.</p>"
            "<a href='/' style='color:#0f9b8e;'>Go Back</a></body></html>");
        return;
    }

    // Validate optional Static IP fields before writing anything
    bool useStatic = (_server.arg("use_static") == "1");
    IPAddress sip, sgw, ssn, sdns;
    if (useStatic)
    {
        String sIpStr  = _server.arg("static_ip");  sIpStr.trim();
        String sGwStr  = _server.arg("static_gw");  sGwStr.trim();
        String sSnStr  = _server.arg("static_sn");  sSnStr.trim();
        String sDnsStr = _server.arg("static_dns"); sDnsStr.trim();
        if (sDnsStr.length() == 0) sDnsStr = F("8.8.8.8");

        if (!sip.fromString(sIpStr) || !sgw.fromString(sGwStr) ||
            !ssn.fromString(sSnStr) || !sdns.fromString(sDnsStr) ||
            sip[0] == 0)
        {
            WIFI_LOG("[WiFi] Save rejected - invalid Static IP configuration");
            _server.send(400, "text/html",
                "<!DOCTYPE html><html><body style='font-family:Arial;background:#1a1a2e;"
                "color:#eee;text-align:center;padding:30px;'>"
                "<h2 style='color:#e94560;'>Invalid Static IP Address</h2>"
                "<p>Please check Static IP, Gateway, Subnet Mask, and DNS Server.</p>"
                "<a href='/' style='color:#0f9b8e;'>Go Back</a></body></html>");
            return;
        }
    }

    // Store WiFi1
    strlcpy(_wifi1.ssid,     w1ssid.c_str(), sizeof(_wifi1.ssid));
    strlcpy(_wifi1.password, w1pass.c_str(), sizeof(_wifi1.password));
    _hasWifi1 = true;

    WIFI_LOG_VAL("[WiFi] WiFi1: ", _wifi1.ssid);

    // Store WiFi2 if provided, otherwise explicitly clear old WiFi2
    if (w2ssid.length() > 0)
    {
        strlcpy(_wifi2.ssid,     w2ssid.c_str(), sizeof(_wifi2.ssid));
        strlcpy(_wifi2.password, w2pass.c_str(), sizeof(_wifi2.password));
        _hasWifi2 = true;

        WIFI_LOG_VAL("[WiFi] WiFi2: ", _wifi2.ssid);
    }
    else
    {
        memset(&_wifi2, 0, sizeof(_wifi2));
        _hasWifi2 = false;
    }

    // Save WiFi credentials to /wifi.json
    WIFI_LOG("[WiFi] Saving to filesystem...");
    if (!saveCredentials())
    {
        WIFI_LOG("[WiFi] Save failed - keeping portal open");
        _server.send(500, "text/html",
            "<!DOCTYPE html><html><body style='font-family:Arial;background:#1a1a2e;"
            "color:#eee;text-align:center;padding:30px;'>"
            "<h2 style='color:#e94560;'>Failed to Save Credentials</h2>"
            "<p>Flash filesystem write failed. Please try again.</p>"
            "<a href='/' style='color:#0f9b8e;'>Go Back</a></body></html>");
        return;
    }

    WIFI_LOG("[WiFi] Saved OK");

    // Save Static IP / DHCP selection to /net.json
    if (useStatic)
    {
        _staticIP.enabled = true;
        _staticIP.ip      = sip;
        _staticIP.gateway = sgw;
        _staticIP.subnet  = ssn;
        _staticIP.dns     = sdns;
        saveNetworkConfig();
    }
    else
    {
        _staticIP.enabled = false;
        if (LittleFS.exists(WIFI_NET_FILE)) LittleFS.remove(WIFI_NET_FILE);
    }

    // Read & persist custom parameters to /params.json
    if (_paramCount > 0)
    {
        for (uint8_t i = 0; i < _paramCount; i++)
        {
            String argName = F("p_");
            argName += _params[i].id;
            if (_server.hasArg(argName))
            {
                String val = _server.arg(argName);
                strlcpy(_params[i].value, val.c_str(), (size_t)_params[i].maxLen + 1);
            }
        }
        saveParameters();
    }

    // Clear stale /last.json before testing new WiFi1
    memset(_lastSSID, 0, sizeof(_lastSSID));
    _hasLastSSID = false;
    if (LittleFS.exists(WIFI_LAST_FILE))
    {
        LittleFS.remove(WIFI_LAST_FILE);
    }

    // Start live non-blocking connection test in WIFI_AP_STA
    // SoftAP stays alive so browser receives the assigned IP address via /status
    WiFi.scanDelete();
    WiFi.disconnect(false);   // false keeps WIFI_AP_STA mode intact
    applyHostname();
    applyIPConfig();
    const char* passArg = (_wifi1.password[0] != '\0') ? _wifi1.password : nullptr;
    WiFi.begin(_wifi1.ssid, passArg);

    memset(_portalConnectIP,      0, sizeof(_portalConnectIP));
    memset(_portalConnectGateway, 0, sizeof(_portalConnectGateway));
    memset(_portalFailReason,     0, sizeof(_portalFailReason));
    _portalConnectRSSI     = 0;
    _portalConnectState    = PORTAL_CONN_CONNECTING;
    _portalConnectStart    = millis();
    _portalStatusDelivered = false;
    _restartPending        = false;
    _portalStartTime       = millis();

    WIFI_LOG_VAL("[WiFi] Testing connection to: ", _wifi1.ssid);

    _server.send(200, "text/html",
        PortalPages::buildConnectingPage(String(_wifi1.ssid)));
}

// ─────────────────────────────────────────────────────────────
//  processPortalConnect()
//  Non-blocking monitor for live WiFi test during portal
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::processPortalConnect()
{
    _portalStartTime = millis();   // do not time out portal mid-connect

    wl_status_t st = WiFi.status();

    // Connected with valid DHCP IP
    if (st == WL_CONNECTED && WiFi.localIP()[0] != 0)
    {
        strlcpy(_portalConnectIP,
                WiFi.localIP().toString().c_str(),
                sizeof(_portalConnectIP));
        strlcpy(_portalConnectGateway,
                WiFi.gatewayIP().toString().c_str(),
                sizeof(_portalConnectGateway));
        _portalConnectRSSI = WiFi.RSSI();

        // Persist last connected SSID
        strlcpy(_lastSSID, _wifi1.ssid, sizeof(_lastSSID));
        _hasLastSSID = true;
        saveLastSSID();

        WIFI_LOG("[WiFi] Portal connection test succeeded!");
        WIFI_LOG_VAL("[WiFi] SSID      : ", _wifi1.ssid);
        WIFI_LOG_VAL("[WiFi] IP Address: ", _portalConnectIP);
        WIFI_LOG_VAL("[WiFi] Gateway   : ", _portalConnectGateway);
        WIFI_LOG_VAL("[WiFi] RSSI      : ", _portalConnectRSSI);

        _portalConnectState    = PORTAL_CONN_CONNECTED;
        _portalStatusDelivered = false;
        _restartPending        = true;
        _restartTime           = millis();
        return;
    }

    unsigned long elapsed = millis() - _portalConnectStart;
    const char* failReason = nullptr;

    if (elapsed >= 3000UL)
    {
#if defined(ESP8266) && defined(ARDUINO_ESP8266_MAJOR) && ARDUINO_ESP8266_MAJOR >= 3
        if (st == WL_WRONG_PASSWORD)
            failReason = "Wrong WiFi password";
        else
#endif
        if (st == WL_NO_SSID_AVAIL)
            failReason = "Network not found";
        else if (st == WL_CONNECT_FAILED)
            failReason = "Wrong password or connection failed";
    }

    if (!failReason && elapsed >= WIFI_PORTAL_CONNECT_TIMEOUT_MS)
    {
        failReason = (st == WL_CONNECTED)
                   ? "Connected, but DHCP IP failed"
                   : "Connection timed out";
    }

    if (failReason)
    {
        strlcpy(_portalFailReason, failReason, sizeof(_portalFailReason));
        WiFi.disconnect(false);   // keep SoftAP active
        _portalConnectState = PORTAL_CONN_FAILED;
        WIFI_LOG_VAL("[WiFi] Portal connection test failed: ", _portalFailReason);
    }
}

// ─────────────────────────────────────────────────────────────
//  handlePortalStatus()
//  GET /status - JSON status for live connecting / IP screen
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handlePortalStatus()
{
#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<384> doc;
#endif

    switch (_portalConnectState)
    {
        case PORTAL_CONN_CONNECTING:
            doc["state"] = "connecting";
            doc["ssid"]  = _wifi1.ssid;
            break;

        case PORTAL_CONN_CONNECTED:
        {
            // Start the 8-second display countdown once browser actually sees the IP
            if (!_portalStatusDelivered)
            {
                _portalStatusDelivered = true;
                _restartTime           = millis();
            }

            unsigned long elapsed = millis() - _restartTime;
            unsigned long remMs   = (elapsed < WIFI_PORTAL_IP_DISPLAY_MS)
                                  ? (WIFI_PORTAL_IP_DISPLAY_MS - elapsed)
                                  : 0;
            unsigned long remSec  = (remMs + 999UL) / 1000UL;

            doc["state"]   = "connected";
            doc["ssid"]    = _wifi1.ssid;
            doc["ip"]      = _portalConnectIP;
            doc["gateway"] = _portalConnectGateway;
            doc["rssi"]    = _portalConnectRSSI;
            doc["static"]  = _staticIP.enabled;
            if (_mdnsEnabled)
            {
                String mdnsHost = getHostname();
                mdnsHost += F(".local");
                doc["mdns"] = mdnsHost;
            }
            doc["restart"] = remSec;
            break;
        }

        case PORTAL_CONN_FAILED:
            doc["state"]  = "failed";
            doc["ssid"]   = _wifi1.ssid;
            doc["reason"] = _portalFailReason;
            break;

        default:
            doc["state"] = "idle";
            break;
    }

    String json;
    serializeJson(doc, json);
    _server.sendHeader("Cache-Control", "no-store");
    _server.send(200, "application/json", json);
}

// ─────────────────────────────────────────────────────────────
//  handleRestart()
//  POST /restart - keep saved credentials and reboot
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handleRestart()
{
    WIFI_LOG("[WiFi] Manual restart requested from portal");
    _portalConnectState = PORTAL_CONN_IDLE;
    _restartPending     = true;
    _restartTime        = millis();

    _server.send(200, "text/html",
        PortalPages::buildSuccessPage(String(_wifi1.ssid), ""));
}

// ─────────────────────────────────────────────────────────────
//  handleNotFound()
//  Captive portal redirect - any unknown URL goes to /
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::handleNotFound()
{
    // Redirect all unknown requests to portal page
    // This makes iOS and Android open the portal automatically
    String redirectUrl = F("http://");
    redirectUrl += WiFi.softAPIP().toString();
    redirectUrl += F("/");
    _server.sendHeader("Location", redirectUrl, true);
    _server.send(302, "text/plain", "");
}




// ─────────────────────────────────────────────────────────────
//  mountFilesystem()
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::mountFilesystem()
{
    if (_fsMounted) return true;

    WIFI_LOG("[WiFi] Mounting filesystem...");
    if (!LittleFS.begin())
    {
        WIFI_LOG("[WiFi] Filesystem mount failed");
        return false;
    }
    _fsMounted = true;
    WIFI_LOG("[WiFi] Filesystem mounted OK");
    return true;
}

// ─────────────────────────────────────────────────────────────
//  loadCredentials()
//  Read /wifi.json from LittleFS
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::loadCredentials()
{
    WIFI_LOG("[WiFi] Reading config file...");

    _hasWifi1 = false;
    _hasWifi2 = false;
    memset(&_wifi1, 0, sizeof(_wifi1));
    memset(&_wifi2, 0, sizeof(_wifi2));

    if (!LittleFS.exists(WIFI_CONFIG_FILE))
    {
        WIFI_LOG("[WiFi] Config file not found");
        return false;
    }

    File file = LittleFS.open(WIFI_CONFIG_FILE, "r");
    if (!file)
    {
        WIFI_LOG("[WiFi] Could not open config file");
        return false;
    }

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<1024> doc;
#endif
    DeserializationError err = deserializeJson(doc, file);
    file.close();

    if (err)
    {
        WIFI_LOG("[WiFi] Config file corrupted");
        return false;
    }

    const char* w1ssid = doc["wifi1_ssid"] | "";
    const char* w1pass = doc["wifi1_pass"] | "";
    const char* w2ssid = doc["wifi2_ssid"] | "";
    const char* w2pass = doc["wifi2_pass"] | "";

    if (validateSSID(w1ssid))
    {
        strlcpy(_wifi1.ssid,     w1ssid, sizeof(_wifi1.ssid));
        strlcpy(_wifi1.password, w1pass, sizeof(_wifi1.password));
        _hasWifi1 = true;
    }

    if (validateSSID(w2ssid))
    {
        strlcpy(_wifi2.ssid,     w2ssid, sizeof(_wifi2.ssid));
        strlcpy(_wifi2.password, w2pass, sizeof(_wifi2.password));
        _hasWifi2 = true;
    }

    // last_ssid is now in /last.json - loaded separately by loadLastSSID()
    return _hasWifi1;
}

// ─────────────────────────────────────────────────────────────
//  saveCredentials()
//  Write /wifi.json to LittleFS
//
//  Fix: Delete old file first - then write fresh
//  Reason: Opening existing file with "w" on LittleFS can
//  leave old bytes at the end if new content is shorter.
//  This corrupts the JSON. Delete first guarantees clean write.
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::saveCredentials()
{
    // Step 1: Delete old file if exists
    if (LittleFS.exists(WIFI_CONFIG_FILE))
    {
        LittleFS.remove(WIFI_CONFIG_FILE);
    }

    // Step 2: Write fresh file
    File file = LittleFS.open(WIFI_CONFIG_FILE, "w");
    if (!file)
    {
        WIFI_LOG("[WiFi] Could not open config file for writing");
        return false;
    }

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<1024> doc;
#endif
    doc["wifi1_ssid"] = _wifi1.ssid;
    doc["wifi1_pass"] = _wifi1.password;
    doc["wifi2_ssid"] = _wifi2.ssid;
    doc["wifi2_pass"] = _wifi2.password;
    // Note: last_ssid is NOT stored here - it has its own /last.json file

    size_t written = serializeJson(doc, file);
    file.close();

    // Diagnostic log
    WIFI_LOG_VAL("[WiFi] Bytes written: ", written);

    // Step 3: Verify file size
    if (!verifyFile(WIFI_CONFIG_FILE))
    {
        // Log actual file size for diagnosis
        if (LittleFS.exists(WIFI_CONFIG_FILE))
        {
            File f = LittleFS.open(WIFI_CONFIG_FILE, "r");
            if (f)
            {
                WIFI_LOG_VAL("[WiFi] File size on disk: ", f.size());
                f.close();
            }
        }
        else
        {
            WIFI_LOG("[WiFi] File does not exist after write");
        }
        WIFI_LOG("[WiFi] Write verify failed - removing corrupt file");
        LittleFS.remove(WIFI_CONFIG_FILE);
        return false;
    }

    return true;
}

// ─────────────────────────────────────────────────────────────
//  loadLastSSID()
//  Read /last.json - separate from credentials
//  If corrupt - no problem - credentials still safe
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::loadLastSSID()
{
    if (!LittleFS.exists(WIFI_LAST_FILE)) return false;

    File file = LittleFS.open(WIFI_LAST_FILE, "r");
    if (!file) return false;

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<128> doc;
#endif
    DeserializationError err = deserializeJson(doc, file);
    file.close();

    if (err) 
    {
        WIFI_LOG("[WiFi] Last SSID file corrupt - ignored");
        LittleFS.remove(WIFI_LAST_FILE);
        return false;
    }

    const char* last = doc["last_ssid"] | "";
    if (validateSSID(last))
    {
        strlcpy(_lastSSID, last, sizeof(_lastSSID));
        _hasLastSSID = true;
        return true;
    }

    return false;
}

// ─────────────────────────────────────────────────────────────
//  saveLastSSID()
//  Write /last.json - small dedicated file
//  delete-first approach - safe write
//  If this fails or corrupts - /wifi.json stays intact
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::saveLastSSID()
{
    // Delete old file first
    if (LittleFS.exists(WIFI_LAST_FILE))
    {
        LittleFS.remove(WIFI_LAST_FILE);
    }

    File file = LittleFS.open(WIFI_LAST_FILE, "w");
    if (!file) return false;

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<128> doc;
#endif
    doc["last_ssid"] = _lastSSID;

    size_t written = serializeJson(doc, file);
    file.close();

    return (written > 0);
}

// ─────────────────────────────────────────────────────────────
//  loadNetworkConfig() / saveNetworkConfig()
//  Read/Write /net.json - optional Static IP settings
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::loadNetworkConfig()
{
    if (!LittleFS.exists(WIFI_NET_FILE)) return false;

    File file = LittleFS.open(WIFI_NET_FILE, "r");
    if (!file) return false;

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<256> doc;
#endif
    DeserializationError err = deserializeJson(doc, file);
    file.close();

    if (err)
    {
        WIFI_LOG("[WiFi] Network config file corrupt - reverted to DHCP");
        LittleFS.remove(WIFI_NET_FILE);
        return false;
    }

    bool enabled = doc["static"] | false;
    if (!enabled)
    {
        _staticIP.enabled = false;
        return true;
    }

    IPAddress sip, sgw, ssn, sdns;
    const char* ipStr  = doc["ip"]      | "";
    const char* gwStr  = doc["gateway"] | "";
    const char* snStr  = doc["subnet"]  | "255.255.255.0";
    const char* dnsStr = doc["dns"]     | "8.8.8.8";

    if (sip.fromString(ipStr) && sgw.fromString(gwStr) &&
        ssn.fromString(snStr) && sdns.fromString(dnsStr) &&
        sip[0] != 0)
    {
        _staticIP.enabled = true;
        _staticIP.ip      = sip;
        _staticIP.gateway = sgw;
        _staticIP.subnet  = ssn;
        _staticIP.dns     = sdns;
        WIFI_LOG_VAL("[WiFi] Loaded Static IP: ", _staticIP.ip.toString().c_str());
        return true;
    }

    _staticIP.enabled = false;
    return false;
}

bool SmartWiFiManager::saveNetworkConfig()
{
    if (LittleFS.exists(WIFI_NET_FILE))
    {
        LittleFS.remove(WIFI_NET_FILE);
    }

    File file = LittleFS.open(WIFI_NET_FILE, "w");
    if (!file) return false;

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<256> doc;
#endif
    doc["static"]  = _staticIP.enabled;
    doc["ip"]      = _staticIP.ip.toString();
    doc["gateway"] = _staticIP.gateway.toString();
    doc["subnet"]  = _staticIP.subnet.toString();
    doc["dns"]     = _staticIP.dns.toString();

    size_t written = serializeJson(doc, file);
    file.close();

    return (written > 0);
}

// ─────────────────────────────────────────────────────────────
//  loadParameters() / saveParameters()
//  Read/Write /params.json - custom user portal parameters
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::loadParameters()
{
    if (_paramCount == 0 || !LittleFS.exists(WIFI_PARAMS_FILE)) return false;

    File file = LittleFS.open(WIFI_PARAMS_FILE, "r");
    if (!file) return false;

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<1024> doc;
#endif
    DeserializationError err = deserializeJson(doc, file);
    file.close();

    if (err)
    {
        WIFI_LOG("[WiFi] Params file corrupt - using defaults");
        LittleFS.remove(WIFI_PARAMS_FILE);
        return false;
    }

    for (uint8_t i = 0; i < _paramCount; i++)
    {
        const char* saved = doc[_params[i].id];
        if (saved != nullptr)
        {
            strlcpy(_params[i].value, saved, (size_t)_params[i].maxLen + 1);
        }
    }

    WIFI_LOG_VAL("[WiFi] Loaded custom parameters: ", _paramCount);
    return true;
}

bool SmartWiFiManager::saveParameters()
{
    if (_paramCount == 0) return true;

    if (LittleFS.exists(WIFI_PARAMS_FILE))
    {
        LittleFS.remove(WIFI_PARAMS_FILE);
    }

    File file = LittleFS.open(WIFI_PARAMS_FILE, "w");
    if (!file) return false;

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<1024> doc;
#endif
    for (uint8_t i = 0; i < _paramCount; i++)
    {
        doc[_params[i].id] = _params[i].value;
    }

    size_t written = serializeJson(doc, file);
    file.close();

    WIFI_LOG_VAL("[WiFi] Saved custom parameters: ", _paramCount);
    return (written > 0);
}

// ─────────────────────────────────────────────────────────────
//  verifyFile()
//  Verify file exists and has content
//
//  Simple size check - not JSON parse
//  Reason: JSON parse needs 1024 bytes RAM on stack
//  During SoftAP + WebServer operation RAM is tight
//  A file with bytes > 0 is sufficient confirmation
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::verifyFile(const char* path)
{
    if (!LittleFS.exists(path)) return false;

    File file = LittleFS.open(path, "r");
    if (!file) return false;

    size_t size = file.size();
    file.close();

    return (size > 10);   // must have meaningful content
}

// ─────────────────────────────────────────────────────────────
//  Diagnostics API Implementation
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::isWiFiConnected() const
{
    return _wifiConnected;
}

String SmartWiFiManager::getSSID() const
{
    if (!_wifiConnected) return String("");
    return WiFi.SSID();
}

String SmartWiFiManager::getIP() const
{
    if (!_wifiConnected) return String("0.0.0.0");
    return WiFi.localIP().toString();
}

String SmartWiFiManager::getGateway() const
{
    if (!_wifiConnected) return String("0.0.0.0");
    return WiFi.gatewayIP().toString();
}

String SmartWiFiManager::getMAC() const
{
#if defined(ESP32)
    String macStr = WiFi.macAddress();
    // Before WiFi.mode() is called on ESP32, WiFi.macAddress() can return 00:00:00:00:00:00
    if (macStr.length() == 0 || macStr.startsWith(F("00:00:00")))
    {
        uint64_t mac = ESP.getEfuseMac();
        char buf[18];
        snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
                 (unsigned int)(mac & 0xFF),
                 (unsigned int)((mac >> 8) & 0xFF),
                 (unsigned int)((mac >> 16) & 0xFF),
                 (unsigned int)((mac >> 24) & 0xFF),
                 (unsigned int)((mac >> 32) & 0xFF),
                 (unsigned int)((mac >> 40) & 0xFF));
        return String(buf);
    }
    return macStr;
#else
    return WiFi.macAddress();
#endif
}

int32_t SmartWiFiManager::getRSSI() const
{
    if (!_wifiConnected) return 0;
    return WiFi.RSSI();
}

String SmartWiFiManager::getUptime() const
{
    if (!_wifiConnected || _wifiConnectedSince == 0)
        return String("00:00:00");

    unsigned long s = (millis() - _wifiConnectedSince) / 1000;
    unsigned long m = s / 60;
    unsigned long h = m / 60;
    s %= 60;
    m %= 60;

    // Format HH:MM:SS (supports >99 hours without truncation)
    char buf[16];
    snprintf(buf, sizeof(buf), "%02lu:%02lu:%02lu", h, m, s);
    return String(buf);
}

uint8_t SmartWiFiManager::getReconnectCount() const
{
    return _reconnectCount;
}

bool SmartWiFiManager::isPortalActive() const
{
    return _portalStarted;
}

// ─────────────────────────────────────────────────────────────
//  openPortal()
//  Delete credentials + restart → portal on next boot
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::openPortal()
{
    WIFI_LOG("[WiFi] openPortal() called - clearing credentials...");

    stopMDNS();
    stopPortal();
    clearCredentials();

    WIFI_LOG("[WiFi] Restarting - portal will open on boot...");
    if (_debugEnabled) Serial.flush();
    delay(200);
    ESP.restart();
}

// ─────────────────────────────────────────────────────────────
//  Callback Setters
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::onConnect(std::function<void()> cb)
{
    _onConnectCb = cb;
}

void SmartWiFiManager::onDisconnect(std::function<void()> cb)
{
    _onDisconnectCb = cb;
}

void SmartWiFiManager::onPortalStart(std::function<void()> cb)
{
    _onPortalStartCb = cb;
}

void SmartWiFiManager::onPortalStop(std::function<void()> cb)
{
    _onPortalStopCb = cb;
}

String SmartWiFiManager::getStateString() const
{
    switch (_currentState)
    {
        case WIFI_UNINITIALISED:   return F("Uninitialised");
        case WIFI_BOOT:            return F("Boot");
        case WIFI_LOAD_SETTINGS:   return F("Loading Settings");
        case WIFI_CONNECT_LAST:    return F("Connecting (Last)");
        case WIFI_CONNECT_PRIMARY: return F("Connecting (Primary)");
        case WIFI_CONNECT_BACKUP:  return F("Connecting (Backup)");
        case WIFI_CONNECTED:       return F("Connected");
        case WIFI_DISCONNECTED:    return F("Disconnected");
        case WIFI_PORTAL:          return F("Portal Active");
        default:                   return F("Unknown");
    }
}

// ─────────────────────────────────────────────────────────────
//  validateSSID()
// ─────────────────────────────────────────────────────────────

bool SmartWiFiManager::validateSSID(const char* ssid)
{
    if (!ssid) return false;
    size_t len = strlen(ssid);
    return (len > 0 && len <= 32);
}

// ─────────────────────────────────────────────────────────────
//  _getChipId()
//  Returns 24-bit chip ID matching last 3 bytes of MAC address
// ─────────────────────────────────────────────────────────────

uint32_t SmartWiFiManager::_getChipId() const
{
#if defined(ESP32)
    uint64_t mac = ESP.getEfuseMac();
    return ((uint32_t)((mac >> 24) & 0xFF) << 16) |
           ((uint32_t)((mac >> 32) & 0xFF) <<  8) |
           ((uint32_t)((mac >> 40) & 0xFF));
#else
    return (uint32_t)(ESP.getChipId() & 0xFFFFFF);
#endif
}

// ─────────────────────────────────────────────────────────────
//  _getDeviceName()
//  Returns DEVICE_NAME-CHIPID  e.g. SmartIoT-FED282
// ─────────────────────────────────────────────────────────────

String SmartWiFiManager::_getDeviceName() const
{
    char chipBuf[7];
    snprintf(chipBuf, sizeof(chipBuf), "%06X", (unsigned int)_getChipId());

    String name(_deviceName);
    name += '-';
    name += chipBuf;
    return name;
}

// ─────────────────────────────────────────────────────────────
//  _printBanner()
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::_printBanner() const
{
    if (!_debugEnabled) return;

    Serial.println();
    Serial.println(F("========================================"));
    Serial.println(F("  SmartIoT Core - WiFi Manager v1.2.1"));
#if defined(ESP32)
    Serial.println(F("  Board  : ESP32"));
#else
    Serial.println(F("  Board  : ESP8266"));
#endif
    Serial.print(F("  Device : "));
    Serial.println(_getDeviceName());
    Serial.print(F("  MAC    : "));
    Serial.println(getMAC());
    Serial.println(F("========================================"));
    Serial.println();
}

// ─────────────────────────────────────────────────────────────
//  _printCredentialStatus()
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::_printCredentialStatus() const
{
    if (!_debugEnabled) return;

    char masked[9];

    if (_hasWifi1)
    {
        _maskPassword(_wifi1.password, masked, sizeof(masked));
        _printUptime();
        Serial.print(F("[WiFi] WiFi1 : "));
        Serial.print(_wifi1.ssid);
        Serial.print(F(" / "));
        Serial.println(masked);
    }
    else { WIFI_LOG("[WiFi] WiFi1 : not set"); }

    if (_hasWifi2)
    {
        _maskPassword(_wifi2.password, masked, sizeof(masked));
        _printUptime();
        Serial.print(F("[WiFi] WiFi2 : "));
        Serial.print(_wifi2.ssid);
        Serial.print(F(" / "));
        Serial.println(masked);
    }
    else { WIFI_LOG("[WiFi] WiFi2 : not set"); }

    if (_hasLastSSID)
    {
        WIFI_LOG_VAL("[WiFi] Last  : ", _lastSSID);
    }
}

// ─────────────────────────────────────────────────────────────
//  _printUptime()
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::_printUptime() const
{
    unsigned long s = millis() / 1000;
    unsigned long m = s / 60;
    unsigned long h = m / 60;
    s %= 60; m %= 60;

    if (h < 10) Serial.print(F("0"));
    Serial.print(h);
    Serial.print(F(":"));
    if (m < 10) Serial.print(F("0"));
    Serial.print(m);
    Serial.print(F(":"));
    if (s < 10) Serial.print(F("0"));
    Serial.print(s);
    Serial.print(F(" "));
}

// ─────────────────────────────────────────────────────────────
//  _maskPassword()
// ─────────────────────────────────────────────────────────────

void SmartWiFiManager::_maskPassword(const char* password,
                                     char* masked, size_t maskedLen) const
{
    (void)password;
    strlcpy(masked, "********", maskedLen);
}

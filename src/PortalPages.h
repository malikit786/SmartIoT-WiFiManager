/**
 * ============================================================
 *  SmartIoT Core -- WiFi Manager
 *  File    : PortalPages.h
 *  Version : 1.2.0
 *  Target  : ESP8266 & ESP32 / Arduino Framework
 * ============================================================
 *
 *  Purpose:
 *    HTML presentation layer for the captive portal.
 *    Completely separated from WiFi business logic.
 *
 *    WiFiManager.cpp never contains raw HTML.
 *    All HTML lives here.
 *
 *  Usage:
 *    #include "PortalPages.h"
 *    server.send(200, "text/html",
 *        PortalPages::buildPortalPage(deviceName, scanResults));
 *
 * ============================================================
 */

#pragma once

#include <Arduino.h>

namespace PortalPages
{
    /**
     *  buildPortalPage()
     *
     *  Returns the full WiFi configuration HTML page.
     *
     *  @param deviceName      e.g. "SmartIoT-FED282"
     *  @param scanResults     Reserved (scan loaded asynchronously via /scan)
     *  @param extraFieldsHtml Optional HTML for custom parameters & static IP
     */
    String buildPortalPage(const String& deviceName,
                           const String& scanResults,
                           const String& extraFieldsHtml = "");

    /**
     *  buildCustomParamField()
     *
     *  Returns a single HTML input group for a custom portal parameter.
     */
    String buildCustomParamField(const char* id,
                                 const char* label,
                                 const char* value,
                                 const char* placeholder,
                                 uint8_t maxLen,
                                 bool isPassword);

    /**
     *  buildStaticIPSection()
     *
     *  Returns the collapsible Static IP configuration HTML section.
     */
    String buildStaticIPSection(bool enabled,
                                const String& ip,
                                const String& gateway,
                                const String& subnet,
                                const String& dns);

    /**
     *  buildScanResults()
     *
     *  Returns HTML rows for the network list section.
     *  Called by /scan route — injected into page via JavaScript.
     *
     *  WiFi scan must be complete before calling.
     *  Caller is responsible for calling WiFi.scanDelete() after.
     *
     *  @param networkCount  Result of WiFi.scanComplete()
     */
    String buildScanResults(int networkCount);

    /**
     *  buildConnectingPage()
     *
     *  Returns the live connecting & IP status page shown after /save.
     *  Polls /status until device connects and displays the assigned IP,
     *  gateway, RSSI, copy/open link, or failure reason with retry option.
     *
     *  @param ssid  The saved WiFi1 SSID being tested
     */
    String buildConnectingPage(const String& ssid);

    /**
     *  buildSuccessPage()
     *
     *  Returns the success page shown after credentials are saved.
     *  Displays the assigned IP address (when provided) and countdown.
     *
     *  @param ssid  The saved WiFi1 SSID
     *  @param ip    Assigned WiFi IP address (or empty if not connected yet)
     */
    String buildSuccessPage(const String& ssid,
                            const String& ip);
}

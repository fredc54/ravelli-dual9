#pragma once
#include "Arduino.h"
enum { WIFI_STA = 1, WIFI_AP = 2, WIFI_AP_STA = 3 }; enum { WIFI_AUTH_OPEN = 0 }; enum wl_status_t { WL_CONNECTED = 3, WL_DISCONNECTED = 6 };
struct IPAddress { String toString() const; bool fromString(const char*); };
struct WiFiClass { void persistent(bool); bool setSleep(bool); void setAutoReconnect(bool); bool config(IPAddress, IPAddress, IPAddress, IPAddress); bool disconnect(bool = false); void mode(int); bool setHostname(const char*); int begin(const char*, const char* = nullptr); wl_status_t status(); bool reconnect(); int8_t RSSI(); IPAddress localIP(); IPAddress softAPIP(); String macAddress(); bool softAP(const char*); bool softAPdisconnect(bool); int scanNetworks(bool); int scanComplete(); String SSID(int); int8_t RSSI(int); int encryptionType(int); void scanDelete(); };
extern WiFiClass WiFi;
struct WiFiClient {};

#pragma once
#include "Arduino.h"

enum wl_status_t { WL_CONNECTED = 3, WL_DISCONNECTED = 6 };
enum WiFiMode_t { WIFI_STA = 1 };

namespace sim {
inline bool wifiUp = true;
inline int wifiBegins = 0;
}

struct FakeWiFi {
  void mode(WiFiMode_t) {}
  void begin(const char*, const char*) { sim::wifiBegins++; }
  wl_status_t status() { return sim::wifiUp ? WL_CONNECTED : WL_DISCONNECTED; }
  int localIP() { return 0; }
  int RSSI() { return 0; }
  String macAddress() { return "00:00:00:00:00:00"; }
  void macAddress(byte*) {}
};
inline FakeWiFi WiFi;

struct WiFiClient {
  unsigned long timeout = 5000;  // core default, in ms
  void setTimeout(unsigned long ms) { timeout = ms; }
};

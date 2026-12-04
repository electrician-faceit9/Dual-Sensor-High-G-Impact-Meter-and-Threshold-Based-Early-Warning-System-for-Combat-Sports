#pragma once
#include "Arduino.h"
#define WIFI_STA 1
#define WIFI_POWER_8_5dBm 34
#define WIFI_IF_STA 0
struct WiFiC { void mode(int); void setTxPower(int); String macAddress(); };
extern WiFiC WiFi;

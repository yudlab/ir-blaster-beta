#pragma once
#include <stdint.h>
#if __has_include("Bts7960WifiLocal.h")
#include "Bts7960WifiLocal.h"
#endif
#ifndef BTS7960_WIFI_PASSWORD
#define BTS7960_WIFI_PASSWORD ""
#endif
namespace BtsConfig {
constexpr char Ssid[]="BTS7960-Mot";
constexpr char Password[]=BTS7960_WIFI_PASSWORD;
constexpr char Host[]="192.168.4.1";
constexpr uint16_t Port=81;
constexpr char Path[]="/bts7960";
constexpr uint32_t ConnectMs=25000;
constexpr uint32_t ScanMs=15000;
constexpr uint32_t CommandMs=150;
constexpr uint32_t AckMs=600;
constexpr uint8_t DefaultMinimum=30;
constexpr uint8_t MinimumStep=5;
constexpr uint8_t ArmKnobLimit=30; // existing explicit arming guard, separate from offset
constexpr uint32_t ChangeMs=40;
constexpr uint32_t MaxReplayLagMs=150;
constexpr uint32_t MaxProfileMs=3600000;
}

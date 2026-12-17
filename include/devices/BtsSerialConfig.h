#pragma once
#include <stdint.h>
namespace BtsConfig {
constexpr uint32_t CommandMs=150;
constexpr uint32_t AckMs=700;
constexpr uint32_t ReconnectMs=1500;
constexpr uint8_t DefaultMinimum=30;
constexpr uint8_t MinimumStep=5;
constexpr uint32_t SessionStartMs=1600;
constexpr uint32_t ChangeMs=40;
constexpr uint32_t MaxReplayLagMs=150;
constexpr uint32_t MaxProfileMs=3600000;
}

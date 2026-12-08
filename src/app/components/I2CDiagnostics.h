#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include "config.h"

inline void scanI2CBus() {
    Serial0.printf("[I2C] Scan SDA=%d SCL=%d; idle SDA=%d SCL=%d\n",
        I2CConfig::PIN_SDA, I2CConfig::PIN_SCL,
        gpio_get_level(static_cast<gpio_num_t>(I2CConfig::PIN_SDA)),
        gpio_get_level(static_cast<gpio_num_t>(I2CConfig::PIN_SCL)));
    unsigned count = 0;
    for (uint8_t address = 0x08; address <= 0x77; ++address) {
        Wire.beginTransmission(address);
        const uint8_t result = Wire.endTransmission();
        if (result == 0) {
            ++count;
            Serial0.printf("[I2C] Found 0x%02X%s\n", address,
                (address == 0x3E || address == 0x3F || address == 0x70 || address == 0x71)
                    ? " (possible SX1509)" : "");
        } else if (result == 4 || result == 5) {
            Serial0.printf("[I2C] Bus error %u at 0x%02X; stopping scan\n", result, address);
            break;
        }
    }
    Serial0.printf("[I2C] Scan complete: %u responding address(es)\n", count);
}

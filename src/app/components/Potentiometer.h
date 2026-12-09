#pragma once
#include <Arduino.h>

// ADS1115 AIN0, nominal 0..3.3 V. Only uses the existing Wire instance.
class Potentiometer {
public:
    void update(uint32_t now);
    bool valid() const { return _valid; }
    int16_t raw() const { return _raw; }
    int millivolts() const;
    int percentage() const;
private:
    bool _configured = false;
    bool _valid = false;
    bool _attempted = false;
    uint32_t _lastPoll = 0;
    int16_t _raw = 0;
    bool configure();
    bool readRegister(uint8_t reg, uint16_t& value);
};

#pragma once
#include <Arduino.h>

// Native GPIO3 ADC1, or optional ADS1115 AIN0 on the existing Wire bus.
class Potentiometer {
public:
    void update(uint32_t now);
    bool valid() const { return _valid; }
    int16_t raw() const { return _raw; }
    int millivolts() const;
    int percentage() const;
    bool strapBlocked() const { return _strapBlocked; }
private:
    bool _configured = false;
    bool _strapBlocked = false;
    int _nativeMv = 0;
    void updateNative(uint32_t now);
    bool _valid = false;
    bool _attempted = false;
    uint32_t _lastPoll = 0;
    int16_t _raw = 0;
    bool configure();
    bool readRegister(uint8_t reg, uint16_t& value);
};

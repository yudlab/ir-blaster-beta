#pragma once
#include <Arduino.h>
#include "config.h"
#include "PotSwitchDebounce.h"
class Sx1509Trackball {
public:
    bool begin();
    bool sample(uint8_t& levels, bool& buttonHigh, uint32_t now);
    void setLed(int channel, bool on);
    void setBrightness(int channel, uint8_t brightness);
    void setRGBW(uint8_t red, uint8_t green, uint8_t blue, uint8_t white);
    void allOff();
    bool inputsReady() const { return _ready && _sampleValid; }
    uint8_t rawInputs() const { return _rawInputs; }
    bool potSwitchHigh() const { return !inputsReady() || _potSwitch.high(); }
    bool rawPotSwitchHigh() const { return (_rawInputs & (1U << PotConfig::PIN_SWITCH)) != 0; }
private:
    bool _ready = false;
    bool _sampleValid = false;
    uint8_t _rawInputs = 0xFF;
    PotSwitchDebounce _potSwitch;
    uint32_t _lastAttempt = 0;
    uint8_t _brightness[4] = {0, 0, 0, 0};
    bool configure();
    void offline();
};

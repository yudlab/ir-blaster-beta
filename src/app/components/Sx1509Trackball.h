#pragma once
#include <Arduino.h>
class Sx1509Trackball {
public:
    bool begin();
    bool sample(uint8_t& levels, bool& buttonHigh, uint32_t now);
    void setLed(int channel, bool on);
private:
    bool _ready = false;
    uint32_t _lastAttempt = 0;
    uint8_t _ledState = 0, _bankB = 0;
    bool configure();
    void offline();
};

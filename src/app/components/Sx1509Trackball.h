#pragma once
#include <Arduino.h>
class Sx1509Trackball {
public:
    bool begin();
    bool sample(uint8_t& levels, bool& buttonHigh, uint32_t now);
    void setLed(int channel, bool on);
    void setBrightness(int channel, uint8_t brightness);
    void setRGBW(uint8_t red, uint8_t green, uint8_t blue, uint8_t white);
    void allOff();
private:
    bool _ready = false;
    uint32_t _lastAttempt = 0;
    uint8_t _brightness[4] = {0, 0, 0, 0};
    bool configure();
    void offline();
};

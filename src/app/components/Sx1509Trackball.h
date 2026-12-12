#pragma once
#include <Arduino.h>
#include "config.h"
class Sx1509Trackball {
public:
    bool begin();
    bool sample(uint8_t& levels, bool& buttonHigh, uint32_t now);
    void setLed(int channel, bool on);
    void setBrightness(int channel, uint8_t brightness);
    void setRGBW(uint8_t red, uint8_t green, uint8_t blue, uint8_t white);
    void allOff();
    void updateLedOutput(uint32_t now);
    void printLedDiagnostics();
    bool inputsReady() const { return _ready && _sampleValid; }
    uint8_t rawInputs() const { return _rawInputs; }
private:
    bool _ready = false;
    bool _sampleValid = false;
    uint8_t _rawInputs = 0xFF;
    uint32_t _lastAttempt = 0;
    uint8_t _brightness[4] = {0, 0, 0, 0};
    uint8_t _lastLedBits=0, _bankBBase=0;
    uint32_t _lastLedWriteAt=0;
    bool configureLedOutputs();
    bool configure();
    void offline();
};

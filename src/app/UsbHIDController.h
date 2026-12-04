#pragma once

#include <Arduino.h>
#include <USBHIDMouse.h>
#include <USBHIDKeyboard.h>

// Owns the native USB HID interfaces. Application code supplies logical
// mouse deltas and keyboard actions without managing USB device objects.
class UsbHIDController {
public:
    void setup();
    void loop(int pulseX, int pulseY, bool mouseMode, uint8_t sensitivity);

    void setMouseMode(bool enabled);
    void pressMouseLeft();
    void releaseMouseLeft();

    void print(const String& text);
    void write(uint8_t key);
    void press(uint8_t key);
    void releaseAll();

private:
    USBHIDMouse _mouse;
    USBHIDKeyboard _keyboard;
    bool _started = false;

    uint32_t _lastFilterAt = 0;
    float _filteredVelocityX = 0.0f;
    float _filteredVelocityY = 0.0f;
    float _remainderX = 0.0f;
    float _remainderY = 0.0f;
};

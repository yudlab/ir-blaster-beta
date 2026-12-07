#pragma once

#include <Arduino.h>
#include "storage/StorageManager.h"

// Owns USB HID state. The application handles only screen transitions.
class UsbHid {
public:
    static constexpr int SENSITIVITY_LEVELS = 4;
    void begin();
    void loadMouseSettings(StorageManager& storage);
    void saveMouseSettings(StorageManager& storage);
    int sensitivity() const { return _mouseSensitivity; }
    void setSensitivity(int level) { _mouseSensitivity = constrain(level, 0, SENSITIVITY_LEVELS - 1); }
    bool mouseMode() const { return _mouseMode; }
    bool mouseButtonActive() const { return _mouseButtonActive; }
    void enterMouse();
    void exitMouse();
    // Return true when a long mouse-button press requests exit.
    bool mouseButton(bool reading, uint32_t eventTime);
    void updateMouse(uint16_t upEdges, uint16_t downEdges, uint16_t leftEdges, uint16_t rightEdges);

    void startKeyboard(File file, const String& path);
    // Returns true once, when a keyboard job finishes or is cancelled.
    bool updateKeyboard(bool buttonPressed);
    bool keyboardActive() const { return _keyboardRunning; }
    const String& keyboardPath() const { return _keyboardPath; }
    uint32_t charactersTyped() const { return _charactersTyped; }
    bool keyboardCancelled() const { return _keyboardCancelled; }

private:
    bool _mouseMode = false;
    bool _mouseButtonActive = false;
    uint32_t _mousePressedAt = 0;
    uint8_t _mouseSensitivity = 2;
    uint32_t _lastMouseFilterAt = 0;
    float _mouseFilteredVelocityX = 0.0f;
    float _mouseFilteredVelocityY = 0.0f;
    float _mouseRemainderX = 0.0f;
    float _mouseRemainderY = 0.0f;

    File _keyboardFile;
    String _keyboardPath;
    bool _keyboardRunning = false;
    bool _keyboardScript = false;
    bool _keyboardCancelled = false;
    bool _stopPressed = false;
    uint32_t _stopPressedAt = 0;
    uint32_t _keyboardReadyAt = 0;
    uint32_t _charactersTyped = 0;
    bool finishKeyboard(bool cancelled);
};

#include "UsbHIDController.h"

#include <USB.h>
#include <math.h>

namespace {
constexpr uint8_t SENSITIVITY_LEVELS = 4;
constexpr float BASE_SPEED[SENSITIVITY_LEVELS] = {6.0f, 12.0f, 18.0f, 26.0f};
constexpr float MAX_ACCELERATION = 5.0f;
constexpr float FILTER_TIME_CONSTANT_MS = 12.0f;
}

void UsbHIDController::setup() {
    if (_started) return;
    _mouse.begin();
    _keyboard.begin();
    USB.begin();
    _started = true;
    Serial0.println("[USB] HID mouse and keyboard interfaces initialised");
}

void UsbHIDController::loop(int pulseX, int pulseY, bool mouseMode, uint8_t sensitivity) {
    if (!mouseMode || !_started) return;

    const uint32_t now = millis();
    const uint32_t elapsed = (_lastFilterAt && now > _lastFilterAt)
        ? constrain(now - _lastFilterAt, 1UL, 25UL) : 8UL;
    _lastFilterAt = now;

    const float targetVelocityX = static_cast<float>(pulseX) * 8.0f / elapsed;
    const float targetVelocityY = static_cast<float>(pulseY) * 8.0f / elapsed;
    const float alpha = 1.0f - expf(-static_cast<float>(elapsed) / FILTER_TIME_CONSTANT_MS);
    _filteredVelocityX += (targetVelocityX - _filteredVelocityX) * alpha;
    _filteredVelocityY += (targetVelocityY - _filteredVelocityY) * alpha;

    const uint8_t level = constrain(sensitivity, 0, SENSITIVITY_LEVELS - 1);
    const float speed = BASE_SPEED[level];
    const float absVelocityX = fabsf(_filteredVelocityX);
    const float absVelocityY = fabsf(_filteredVelocityY);
    const float velocityMagnitude = hypotf(_filteredVelocityX, _filteredVelocityY);
    const float dominantVelocity = fmaxf(absVelocityX, absVelocityY);
    const float diagonalScale = velocityMagnitude > 0.001f
        ? dominantVelocity / velocityMagnitude : 1.0f;
    const float normalisedVelocityX = _filteredVelocityX * diagonalScale;
    const float normalisedVelocityY = _filteredVelocityY * diagonalScale;

    const float slowMotionScale = 0.20f + 0.80f * fminf(1.0f, dominantVelocity / 3.0f);
    const float acceleration = 1.0f + fminf(MAX_ACCELERATION - 1.0f,
        dominantVelocity * 0.18f);
    const float effectiveSpeed = speed * slowMotionScale * acceleration;

    _remainderX += normalisedVelocityX * effectiveSpeed * elapsed / 8.0f;
    _remainderY += normalisedVelocityY * effectiveSpeed * elapsed / 8.0f;
    const int moveX = static_cast<int>(_remainderX);
    const int moveY = static_cast<int>(_remainderY);
    _remainderX -= moveX;
    _remainderY -= moveY;

    if (moveX || moveY) {
        _mouse.move(static_cast<int8_t>(constrain(moveX, -127, 127)),
                    static_cast<int8_t>(constrain(moveY, -127, 127)));
    }
}

void UsbHIDController::setMouseMode(bool enabled) {
    _filteredVelocityX = _filteredVelocityY = 0.0f;
    _remainderX = _remainderY = 0.0f;
    _lastFilterAt = millis();
    if (!enabled) _mouse.release(MOUSE_LEFT);
}

void UsbHIDController::pressMouseLeft() { _mouse.press(MOUSE_LEFT); }
void UsbHIDController::releaseMouseLeft() { _mouse.release(MOUSE_LEFT); }
void UsbHIDController::print(const String& text) { _keyboard.print(text); }
void UsbHIDController::write(uint8_t key) { _keyboard.write(key); }
void UsbHIDController::press(uint8_t key) { _keyboard.press(key); }
void UsbHIDController::releaseAll() { _keyboard.releaseAll(); }

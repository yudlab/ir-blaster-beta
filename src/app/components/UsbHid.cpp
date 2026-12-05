#include "UsbHid.h"
#include "config.h"
#include "USB.h"
#include "USBHIDMouse.h"
#include "USBHIDKeyboard.h"

namespace {
USBHIDMouse UsbMouse;
USBHIDKeyboard UsbKeyboard;
bool usbKeyboardStarted = false;
bool usbMouseStarted = false;
constexpr uint32_t MOUSE_EXIT_HOLD_MS = 1500;
constexpr uint8_t MOUSE_SENSITIVITY_LEVELS = 4;
constexpr float MOUSE_BASE_SPEED[MOUSE_SENSITIVITY_LEVELS] = {6.0f, 12.0f, 18.0f, 26.0f};
constexpr float MOUSE_MAX_ACCELERATION = 5.0f;
constexpr char MOUSE_SETTINGS_PATH[] = "/mouse.cfg";
// A shorter filter follows rapid trackball movement more promptly while
// retaining enough smoothing to avoid jitter during precise positioning.
constexpr float MOUSE_FILTER_TIME_CONSTANT_MS = 12.0f;
}

void UsbHid::begin() {
    if (!usbMouseStarted || !usbKeyboardStarted) {
        UsbMouse.begin();
        UsbKeyboard.begin();
        USB.begin();
        usbMouseStarted = true;
        usbKeyboardStarted = true;
        Serial0.println("[USB] HID mouse interface initialised");
    }
}

void UsbHid::loadMouseSettings(StorageManager& storage) {
    _mouseSensitivity = 2;
    if (!storage.isMounted()) return;
    File file = storage.openFile(MOUSE_SETTINGS_PATH, FILE_READ);
    if (!file) return;
    const int value = file.parseInt();
    file.close();
    if (value >= 0 && value < MOUSE_SENSITIVITY_LEVELS) {
        _mouseSensitivity = static_cast<uint8_t>(value);
        Serial0.printf("[MOUSE] Loaded sensitivity level %d from SD\n", value + 1);
    }
}

void UsbHid::saveMouseSettings(StorageManager& storage) {
    if (!storage.isMounted() && !storage.begin()) {
        Serial0.println("[MOUSE] Cannot save sensitivity: SD unavailable");
        return;
    }
    File file = storage.openFile(MOUSE_SETTINGS_PATH, FILE_WRITE);
    if (!file) {
        Serial0.println("[MOUSE] Cannot open sensitivity file on SD");
        return;
    }
    file.seek(0);
    file.printf("%u\n", static_cast<unsigned>(_mouseSensitivity));
    file.flush();
    file.close();
    Serial0.printf("[MOUSE] Saved sensitivity level %u to SD\n", static_cast<unsigned>(_mouseSensitivity + 1));
}

void UsbHid::enterMouse() {
    _mouseMode = true;
    _mouseButtonActive = false;
    _mouseFilteredVelocityX = _mouseFilteredVelocityY = 0.0f;
    _mouseRemainderX = _mouseRemainderY = 0.0f;
    _lastMouseFilterAt = millis();
}

void UsbHid::exitMouse() {
    if (_mouseButtonActive) UsbMouse.release(MOUSE_LEFT);
    _mouseButtonActive = false;
    _mouseMode = false;
    _mouseFilteredVelocityX = _mouseFilteredVelocityY = 0.0f;
}

bool UsbHid::mouseButton(bool reading, uint32_t eventTime) {
    if (reading == LOW) {
        _mouseButtonActive = true;
        _mousePressedAt = eventTime;
        UsbMouse.press(MOUSE_LEFT);
    } else if (_mouseButtonActive) {
        UsbMouse.release(MOUSE_LEFT);
        _mouseButtonActive = false;
        return eventTime - _mousePressedAt >= MOUSE_EXIT_HOLD_MS;
    }
    return false;
}

void UsbHid::updateMouse(uint16_t upEdges, uint16_t downEdges, uint16_t leftEdges, uint16_t rightEdges) {
    const int pulseX = static_cast<int>(rightEdges) - static_cast<int>(leftEdges);
    const int pulseY = static_cast<int>(downEdges) - static_cast<int>(upEdges);
    const uint32_t now = millis();
    const uint32_t elapsed = (_lastMouseFilterAt && now > _lastMouseFilterAt)
        ? constrain(now - _lastMouseFilterAt, 1UL, 25UL) : 8UL;
    _lastMouseFilterAt = now;
    const float targetVelocityX = static_cast<float>(pulseX) * 8.0f / elapsed;
    const float targetVelocityY = static_cast<float>(pulseY) * 8.0f / elapsed;
    const float alpha = 1.0f - expf(-static_cast<float>(elapsed) / MOUSE_FILTER_TIME_CONSTANT_MS);
    _mouseFilteredVelocityX += (targetVelocityX - _mouseFilteredVelocityX) * alpha;
    _mouseFilteredVelocityY += (targetVelocityY - _mouseFilteredVelocityY) * alpha;
    const float speed = MOUSE_BASE_SPEED[_mouseSensitivity];

    // Keep diagonal travel at the same overall pointer speed as cardinal
    // travel. Without radial normalisation, two active axes combine into
    // a faster (and often uneven) diagonal movement.
    const float absVelocityX = fabsf(_mouseFilteredVelocityX);
    const float absVelocityY = fabsf(_mouseFilteredVelocityY);
    const float velocityMagnitude = hypotf(_mouseFilteredVelocityX, _mouseFilteredVelocityY);
    const float dominantVelocity = fmaxf(absVelocityX, absVelocityY);
    const float diagonalScale = velocityMagnitude > 0.001f
        ? dominantVelocity / velocityMagnitude : 1.0f;
    const float normalisedVelocityX = _mouseFilteredVelocityX * diagonalScale;
    const float normalisedVelocityY = _mouseFilteredVelocityY * diagonalScale;

    // Scale cursor response from the measured Hall-pulse rate.
    // Slow rotation stays precise; faster rotation ramps up much more
    // strongly instead of being limited to a small fixed gain.
    const float slowMotionScale = 0.20f + 0.80f *
        fminf(1.0f, dominantVelocity / 3.0f);

    // Use the faster axis as the speed estimate. This keeps diagonal
    // movement from receiving an artificial boost while allowing a
    // genuinely faster roll to accelerate the pointer substantially.
    const float acceleration = 1.0f + fminf(MOUSE_MAX_ACCELERATION - 1.0f,
        dominantVelocity * 0.18f);
    const float effectiveSpeed = speed * slowMotionScale * acceleration;
    _mouseRemainderX += normalisedVelocityX * effectiveSpeed * elapsed / 8.0f;
    _mouseRemainderY += normalisedVelocityY * effectiveSpeed * elapsed / 8.0f;
    const int moveX = static_cast<int>(_mouseRemainderX);
    const int moveY = static_cast<int>(_mouseRemainderY);
    _mouseRemainderX -= moveX;
    _mouseRemainderY -= moveY;
    if (moveX || moveY) {
        UsbMouse.move(static_cast<int8_t>(constrain(moveX, -127, 127)),
                      static_cast<int8_t>(constrain(moveY, -127, 127)));
    }
}

void UsbHid::startKeyboard(File file, const String& path) {
    _keyboardFile = file;
    _keyboardPath = path;
    String lower = path;
    lower.toLowerCase();
    _keyboardScript = lower.endsWith(".kbd");
    _keyboardRunning = true;
    _keyboardCancelled = false;
    _stopPressed = false;
    _charactersTyped = 0;
    _keyboardReadyAt = millis() + 700;
}

bool UsbHid::finishKeyboard(bool cancelled) {
    _keyboardFile.close();
    UsbKeyboard.releaseAll();
    _keyboardRunning = false;
    _keyboardCancelled = cancelled;
    return true;
}

bool UsbHid::updateKeyboard() {
    if (!_keyboardRunning) return false;
    const uint32_t now = millis();
    // Check cancellation even during a scripted delay.
    if (digitalRead(InputConfig::PIN_BOOT) == LOW) {
        if (!_stopPressed) {
            _stopPressed = true;
            _stopPressedAt = now;
        } else if (now - _stopPressedAt >= 35) {
            return finishKeyboard(true);
        }
        return false;
    }
    _stopPressed = false;
    if (static_cast<int32_t>(now - _keyboardReadyAt) < 0) return false;
    if (!_keyboardFile.available()) return finishKeyboard(false);

    String line = _keyboardFile.readStringUntil('\n');
    line.replace("\r", "");
    if (!_keyboardScript) {
        UsbKeyboard.print(line);
        UsbKeyboard.write(KEY_RETURN);
        _charactersTyped += line.length() + 1;
        return false;
    }
    line.trim();
    String upper = line;
    upper.toUpperCase();
    if (!line.length() || line.startsWith("#")) return false;

    if (upper.startsWith("TYPE ")) {
        const String value = line.substring(5);
        UsbKeyboard.print(value);
        _charactersTyped += value.length();
    } else if (upper == "ENTER") {
        UsbKeyboard.write(KEY_RETURN);
    } else if (upper == "TAB") {
        UsbKeyboard.write(KEY_TAB);
    } else if (upper == "SPACE") {
        UsbKeyboard.write(' ');
    } else if (upper == "BACKSPACE") {
        UsbKeyboard.write(KEY_BACKSPACE);
    } else if (upper == "ESC") {
        UsbKeyboard.write(KEY_ESC);
    } else if (upper.startsWith("DELAY ")) {
        const long requested = upper.substring(6).toInt();
        _keyboardReadyAt = millis() + static_cast<uint32_t>(constrain(requested, 0L, 10000L)) + 8;
        return false;
    } else if (upper.startsWith("HOTKEY ")) {
        String combo = upper.substring(7);
        bool ctrl = false, alt = false, shift = false, gui = false;
        while (combo.length()) {
            const int plus = combo.indexOf('+');
            String token = plus < 0 ? combo : combo.substring(0, plus);
            token.trim();

            if (token == "CTRL" || token == "CONTROL") {
                ctrl = true;
            } else if (token == "ALT") {
                alt = true;
            } else if (token == "SHIFT") {
                shift = true;
            } else if (token == "GUI" || token == "WIN") {
                gui = true;
            } else {
                uint8_t key = token.length() == 1 ? static_cast<uint8_t>(token[0]) : 0;
                if (token == "ENTER") key = KEY_RETURN;
                else if (token == "TAB") key = KEY_TAB;
                else if (token == "ESC") key = KEY_ESC;
                else if (token == "DELETE") key = KEY_DELETE;

                if (ctrl) UsbKeyboard.press(KEY_LEFT_CTRL);
                if (alt) UsbKeyboard.press(KEY_LEFT_ALT);
                if (shift) UsbKeyboard.press(KEY_LEFT_SHIFT);
                if (gui) UsbKeyboard.press(KEY_LEFT_GUI);
                if (key) UsbKeyboard.press(key);
                delay(40);
                UsbKeyboard.releaseAll();
            }

            if (plus < 0) break;
            combo = combo.substring(plus + 1);
        }
    }
    _keyboardReadyAt = millis() + 8;
    return false;
}

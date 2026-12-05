#include "app/Application.h"

#include "driver/gpio.h"
#include "esp_timer.h"
#include <Wire.h>

namespace {
constexpr uint8_t SX1509_REG_DIR_B = 0x0E;
constexpr uint8_t SX1509_REG_DIR_A = 0x0F;
constexpr uint8_t SX1509_REG_PULLUP_A = 0x07;
constexpr uint8_t SX1509_REG_DATA_A = 0x11;

bool sx1509WriteRegister(uint8_t address, uint8_t reg, uint8_t value) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool sx1509ReadRegister(uint8_t address, uint8_t reg, uint8_t& value) {
    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<int>(address), 1) != 1) return false;
    value = Wire.read();
    return true;
}

bool sx1509Responds(uint8_t address) {
    uint8_t value = 0;
    return sx1509ReadRegister(address, SX1509_REG_DATA_A, value);
}

bool sx1509ConfigureTrackball(uint8_t address) {
    // Configure the first four pins as inputs; enable internal pull-ups on
    // IO0/IO1 (UP/DOWN). The trackball module may also have onboard pull-ups.
    return sx1509WriteRegister(address, SX1509_REG_DIR_A, 0xFF) &&
           sx1509WriteRegister(address, SX1509_REG_DIR_B, 0xFF) &&
           sx1509WriteRegister(address, SX1509_REG_PULLUP_A, 0x0F);
}
}

namespace {
constexpr uint8_t BUTTON_QUEUE_SIZE = 16;
volatile uint8_t buttonQueueHead = 0;
volatile uint8_t buttonQueueTail = 0;
volatile uint32_t buttonQueueTimes[BUTTON_QUEUE_SIZE] = {};
volatile bool buttonQueueStates[BUTTON_QUEUE_SIZE] = {};
volatile bool buttonQueueOverflow = false;

// Hall-effect trackball outputs pulse LOW as the ball rotates.
// The SX1509 port is sampled frequently and falling transitions are queued.
portMUX_TYPE trackballMux = portMUX_INITIALIZER_UNLOCKED;
volatile uint16_t trackballUpEdges = 0;
volatile uint16_t trackballDownEdges = 0;
volatile uint16_t trackballLeftEdges = 0;
volatile uint16_t trackballRightEdges = 0;

void IRAM_ATTR onBootButtonEdge() {
    const uint8_t head = buttonQueueHead;
    const uint8_t next = static_cast<uint8_t>((head + 1) % BUTTON_QUEUE_SIZE);
    if (next == buttonQueueTail) {
        buttonQueueOverflow = true;
        return;
    }

    buttonQueueTimes[head] = static_cast<uint32_t>(esp_timer_get_time() / 1000ULL);
    buttonQueueStates[head] = gpio_get_level(static_cast<gpio_num_t>(InputConfig::PIN_BOOT)) != 0;
    buttonQueueHead = next;
}
}

void Application::beginInput() {
    pinMode(InputConfig::PIN_BOOT, INPUT_PULLUP);
    _buttonStableState = digitalRead(InputConfig::PIN_BOOT);
    _buttonLastAcceptedChange = millis();
    buttonQueueHead = 0;
    buttonQueueTail = 0;
    buttonQueueOverflow = false;
    attachInterrupt(digitalPinToInterrupt(InputConfig::PIN_BOOT), onBootButtonEdge, CHANGE);

    // Probe the shared I2C bus at boot. GPIO1/2 are reserved for IR RMT, so
    // trackball direction is available only when SX1509 #1 is connected.
    Wire.begin(I2CConfig::PIN_SDA, I2CConfig::PIN_SCL);
    Wire.setClock(I2CConfig::CLOCK_HZ);
    _sx1509PrimaryReady = sx1509Responds(I2CConfig::SX1509_PRIMARY_ADDRESS);
    _sx1509SecondaryReady = sx1509Responds(I2CConfig::SX1509_SECONDARY_ADDRESS);
    if (_sx1509PrimaryReady) Serial0.println("[SX1509] Primary detected at 0x3E (reserved for future expansion).");
    if (_sx1509SecondaryReady)
        Serial0.println("[SX1509] Secondary detected at 0x3F");

    trackballUpEdges = 0;
    trackballDownEdges = 0;
    trackballLeftEdges = 0;
    trackballRightEdges = 0;
    const int trackPins[] = {TrackballConfig::PIN_UP, TrackballConfig::PIN_DOWN, TrackballConfig::PIN_LEFT, TrackballConfig::PIN_RIGHT};
    for (int pin : trackPins) pinMode(pin, INPUT_PULLUP);
    const int ledPins[] = {TrackballConfig::PIN_LED_RED, TrackballConfig::PIN_LED_GREEN, TrackballConfig::PIN_LED_BLUE, TrackballConfig::PIN_LED_WHITE};
    for (int pin : ledPins) { pinMode(pin, OUTPUT); digitalWrite(pin, LOW); }
    _trackballPrevious = 0x0F;
    Serial0.println("[TRACKBALL] UP=4 DOWN=5 LEFT=6 RIGHT=7; LED R=8 G=9 B=10 W=11; BOOT=SELECT");
}

void Application::updateTrackballLed() {
    // Non-blocking white LED confirmation: three quick flashes per selection.
    if (_whiteBlinkRemaining && millis() >= _whiteBlinkNextAt) {
        _whiteLedOn = !_whiteLedOn;
        setTrackballLed(3, _whiteLedOn);
        if (!_whiteLedOn) --_whiteBlinkRemaining;
        _whiteBlinkNextAt = millis() + 65;
    }
}

void Application::confirmSelection() {
    _whiteBlinkRemaining = 3;
    _whiteLedOn = true;
    setTrackballLed(3, true);
    _whiteBlinkNextAt = millis() + 65;
}

void Application::updateTrackball() {
    pollTrackball();

    // Drain trackball pulse counters outside the ISR. UP moves the selection
    // one item backwards; DOWN moves it one item forwards.
    uint16_t upEdges = 0, downEdges = 0, leftEdges = 0, rightEdges = 0;
    portENTER_CRITICAL(&trackballMux);
    upEdges = trackballUpEdges;
    downEdges = trackballDownEdges;
    leftEdges = trackballLeftEdges;
    rightEdges = trackballRightEdges;
    trackballUpEdges = 0;
    trackballDownEdges = 0;
    trackballLeftEdges = 0;
    trackballRightEdges = 0;
    portEXIT_CRITICAL(&trackballMux);

    if (_usb.keyboardActive()) return;
    if (_usb.mouseMode()) {
        _usb.updateMouse(upEdges, downEdges, leftEdges, rightEdges);
    } else {
        const int trackballMovement = static_cast<int>(downEdges) - static_cast<int>(upEdges);
        if (trackballMovement != 0) {
            Serial.printf("[TRACKBALL] UP=%u DOWN=%u movement=%d\n",
                          upEdges, downEdges, trackballMovement);
            moveSelection(trackballMovement);
        }
        if (leftEdges) back();
        if (rightEdges) select();
    }
}

void Application::updateButton() {
    // BOOT is a three-action control:
    // single quick click -> Back (deferred while waiting for a possible double click)
    // two quick clicks within one second -> Select
    // hold -> return directly to the Home menu.
    while (buttonQueueTail != buttonQueueHead) {
        const uint8_t tail = buttonQueueTail;
        const uint32_t eventTime = buttonQueueTimes[tail];
        const bool reading = buttonQueueStates[tail];
        buttonQueueTail = static_cast<uint8_t>((tail + 1) % BUTTON_QUEUE_SIZE);

        if (reading == _buttonStableState ||
            (eventTime - _buttonLastAcceptedChange) < InputConfig::DEBOUNCE_MS) {
            continue;
        }

        _buttonStableState = reading;
        _buttonLastAcceptedChange = eventTime;

        if (_usb.keyboardActive() || _keyboardIgnoreRelease) {
            _keyboardIgnoreRelease = reading == LOW;
            _buttonPendingClick = false;
            _buttonHoldHandled = false;
            _buttonSecondClickCandidate = false;
            continue;
        }

        if (_usb.mouseMode() || _usb.mouseButtonActive()) {
            if (_usb.mouseButton(reading, eventTime)) exitMouseMode();
            continue;
        }
        if (reading == LOW) {
            _buttonPressedAt = eventTime;
            _buttonHoldHandled = false;
            _buttonSecondClickCandidate = _buttonPendingClick &&
                (eventTime - _buttonPendingClickAt) <
                    InputConfig::DOUBLE_PRESS_WINDOW_MS;
            Serial.println("[BTN] BOOT pressed");
        } else {
            const uint32_t duration = eventTime - _buttonPressedAt;
            Serial.printf("[BTN] BOOT released after %lu ms\n",
                          static_cast<unsigned long>(duration));

            if (duration >= InputConfig::HOLD_TO_HOME_MS) {
                if (!_buttonHoldHandled) {
                    _buttonPendingClick = false;
                    if (_screen == Screen::IR_SAVE_WAIT || _screen == Screen::IR_COPY_WAIT) _ir.cancelScreenLearn();
                    Serial.println("[BTN] Hold -> Home");
                    returnHome();
                }
                _buttonHoldHandled = false;
            } else if (_buttonHoldHandled) {
                _buttonHoldHandled = false;
            } else if (_buttonSecondClickCandidate) {
                _buttonPendingClick = false;
                _buttonSecondClickCandidate = false;
                Serial.println("[BTN] Double click -> Select");
                select();
            } else {
                _buttonSecondClickCandidate = false;
                // Do not fire Back immediately: retain this click briefly so
                // a second tap can be interpreted as Select.
                _buttonPendingClick = true;
                _buttonPendingClickAt = eventTime;
                Serial.println("[BTN] Single click pending");
            }
        }
    }

    // Trigger Home as soon as the hold threshold is reached, without waiting
    // for release. A later release edge is ignored for this same hold.
    if (!_usb.keyboardActive() && !_keyboardIgnoreRelease && !_usb.mouseMode() && !_usb.mouseButtonActive() && _buttonStableState == LOW && !_buttonHoldHandled &&
        (millis() - _buttonPressedAt) >= InputConfig::HOLD_TO_HOME_MS) {
        _buttonHoldHandled = true;
        _buttonPendingClick = false;
        _buttonSecondClickCandidate = false;
        if (_screen == Screen::IR_SAVE_WAIT || _screen == Screen::IR_COPY_WAIT) _ir.cancelScreenLearn();
        Serial.println("[BTN] Hold -> Home");
        returnHome();
    }

    // If no second click arrived within the double-click window, interpret
    // the pending single click as Back. Do not expire it while a second tap
    // is currently being held down.
    if (!_usb.keyboardActive() && !_keyboardIgnoreRelease && !_usb.mouseMode() && !_usb.mouseButtonActive() && _buttonPendingClick && _buttonStableState == HIGH &&
        (millis() - _buttonPendingClickAt) >= InputConfig::DOUBLE_PRESS_WINDOW_MS) {
        _buttonPendingClick = false;
        Serial.println("[BTN] Single click -> Back");
        back();
    }

    if (buttonQueueOverflow) {
        buttonQueueOverflow = false;
        Serial.println("[BTN] Warning: button event queue overflowed");
    }
}

void Application::pollTrackball() {
    if (millis() - _lastTrackballPoll < TrackballConfig::POLL_MS) return;
    _lastTrackballPoll = millis();
    uint8_t current = 0;
    const int pins[] = {TrackballConfig::PIN_UP, TrackballConfig::PIN_DOWN,
                        TrackballConfig::PIN_LEFT, TrackballConfig::PIN_RIGHT};
    for (int i = 0; i < 4; ++i) if (digitalRead(pins[i]) == HIGH) current |= (1U << i);
    const uint8_t falling = static_cast<uint8_t>(_trackballPrevious & ~current);
    // The module's printed labels do not match its mounted physical orientation.
    // Based on observed movement, map raw Hall outputs to on-screen actions:
    // physical UP (raw LEFT sensor) -> Previous item;
    // physical DOWN (raw RIGHT sensor) -> Next item;
    // physical LEFT (raw DOWN sensor) -> Back;
    // physical RIGHT (raw UP sensor) -> Select.
    if (falling & (1U << 0)) { portENTER_CRITICAL(&trackballMux); if (trackballRightEdges < 1000) ++trackballRightEdges; portEXIT_CRITICAL(&trackballMux); }
    if (falling & (1U << 1)) { portENTER_CRITICAL(&trackballMux); if (trackballLeftEdges < 1000) ++trackballLeftEdges; portEXIT_CRITICAL(&trackballMux); }
    if (falling & (1U << 2)) { portENTER_CRITICAL(&trackballMux); if (trackballUpEdges < 1000) ++trackballUpEdges; portEXIT_CRITICAL(&trackballMux); }
    if (falling & (1U << 3)) { portENTER_CRITICAL(&trackballMux); if (trackballDownEdges < 1000) ++trackballDownEdges; portEXIT_CRITICAL(&trackballMux); }
    _trackballPrevious = current;
}

void Application::setTrackballLed(int channel, bool on) {
    const int pins[] = {TrackballConfig::PIN_LED_RED, TrackballConfig::PIN_LED_GREEN,
                        TrackballConfig::PIN_LED_BLUE, TrackballConfig::PIN_LED_WHITE};
    if (channel < 0 || channel > 3) return;
    digitalWrite(pins[channel], on == TrackballConfig::LED_ACTIVE_HIGH ? HIGH : LOW);
}

void Application::setTrackballError(bool active) {
    _trackballError = active;
    setTrackballLed(0, active);
}

#include "app/Application.h"

#include "driver/gpio.h"
#include "esp_timer.h"
#include <Wire.h>

namespace {
constexpr uint8_t SX1509_REG_DATA_A = 0x11;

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
}

namespace {
constexpr uint8_t BUTTON_QUEUE_SIZE = 16;
volatile uint8_t buttonQueueHead = 0;
volatile uint8_t buttonQueueTail = 0;
volatile uint32_t buttonQueueTimes[BUTTON_QUEUE_SIZE] = {};
volatile bool buttonQueueStates[BUTTON_QUEUE_SIZE] = {};
volatile bool buttonQueueOverflow = false;

// Hall-effect trackball outputs pulse LOW as the ball rotates.
// Direction inputs are polled and drained exclusively by the application loop.
// Only the BOOT button queue is shared with an ISR.
constexpr uint16_t MAX_TRACKBALL_EDGES = 1000;
uint16_t trackballUpEdges = 0;
uint16_t trackballDownEdges = 0;
uint16_t trackballLeftEdges = 0;
uint16_t trackballRightEdges = 0;

uint8_t readTrackballLevels() {
    uint8_t levels = 0;
    const int pins[] = {TrackballConfig::PIN_UP, TrackballConfig::PIN_DOWN,
                        TrackballConfig::PIN_LEFT, TrackballConfig::PIN_RIGHT};
    for (int i = 0; i < 4; ++i) {
        if (digitalRead(pins[i]) == HIGH) levels |= (1U << i);
    }
    return levels;
}

void countTrackballEdge(uint16_t& edges) {
    if (edges < MAX_TRACKBALL_EDGES) ++edges;
}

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

    // Probe the shared I2C bus for future expansion. The current trackball
    // uses dedicated GPIOs; GPIO1/2 remain reserved for IR RMT.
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
    _trackballPrevious = readTrackballLevels();
    Serial0.println("[TRACKBALL] UP=4 DOWN=5 LEFT=6 RIGHT=7; LED R=8 G=9 B=10 W=11; BOOT=SELECT");
}

void Application::armInputAfterStartup() {
    // Re-baseline after the display, SD and IR have finished initialising.
    // Hall outputs may legitimately rest LOW; do not require all pins HIGH.
    const uint32_t now = millis();
    _inputStartupAt = now;
    _trackballQuietSince = now;
    _buttonQuietSince = now;
    _trackballArmed = false;
    _buttonArmed = false;
    _horizontalNav.reset();
    _trackballPrevious = readTrackballLevels();
    _lastTrackballPoll = now;
    trackballUpEdges = trackballDownEdges = trackballLeftEdges = trackballRightEdges = 0;

    // Discard button edges collected during hardware initialisation. Only the
    // interrupt producer changes the head; the loop advances the tail.
    buttonQueueTail = buttonQueueHead;
    buttonQueueOverflow = false;
    _buttonStableState = digitalRead(InputConfig::PIN_BOOT);
    _buttonLastAcceptedChange = now;
    _buttonPressedAt = now;
    _buttonPendingClick = false;
    _buttonSecondClickCandidate = false;
    _buttonHoldHandled = false;
    Serial0.printf("[INPUT] Startup baseline: Hall=0x%X BOOT=%s; navigation settling\n",
                   unsigned(_trackballPrevious), _buttonStableState ? "HIGH" : "LOW");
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
    if (!_trackballArmed) return;

    // Drain counters in the same loop that polls the GPIOs.
    const uint16_t upEdges = trackballUpEdges;
    const uint16_t downEdges = trackballDownEdges;
    const uint16_t leftEdges = trackballLeftEdges;
    const uint16_t rightEdges = trackballRightEdges;
    trackballUpEdges = 0;
    trackballDownEdges = 0;
    trackballLeftEdges = 0;
    trackballRightEdges = 0;

    if (_usb.keyboardActive()) {
        _horizontalNav.reset();
        return;
    }
    if (_usb.mouseMode()) {
        _horizontalNav.reset();
        _usb.updateMouse(upEdges, downEdges, leftEdges, rightEdges);
        return;
    }

    const auto action = _horizontalNav.update(millis(), upEdges, downEdges, leftEdges, rightEdges);
    const int trackballMovement = static_cast<int>(downEdges) - static_cast<int>(upEdges);
    if (trackballMovement != 0) {
        Serial.printf("[TRACKBALL] UP=%u DOWN=%u movement=%d\n",
                      upEdges, downEdges, trackballMovement);
        moveSelection(trackballMovement);
    }
    if (action == HorizontalNavigation::Action::Back) {
        Serial0.println("[INPUT] Trackball LEFT -> Back");
        back();
    } else if (action == HorizontalNavigation::Action::Select) {
        Serial0.println("[INPUT] Trackball RIGHT -> Select");
        select();
    }
}

void Application::updateButton() {
    if (!_buttonArmed) {
        const uint32_t now = millis();
        const bool level = digitalRead(InputConfig::PIN_BOOT);
        // Any queued transition restarts the quiet interval, including a
        // pulse that began and ended between two application iterations.
        const bool hadEdges = buttonQueueTail != buttonQueueHead || buttonQueueOverflow;
        buttonQueueTail = buttonQueueHead;
        buttonQueueOverflow = false;
        if (hadEdges || level != _buttonStableState || level == LOW)
            _buttonQuietSince = now;
        _buttonStableState = level;
        if (level == HIGH &&
            now - _inputStartupAt >= InputConfig::STARTUP_SETTLE_MS &&
            now - _buttonQuietSince >= InputConfig::STARTUP_QUIET_MS) {
            _buttonArmed = true;
            _buttonLastAcceptedChange = now;
            _buttonPressedAt = now;
            Serial0.println("[INPUT] BOOT button armed");
        }
        return;
    }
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
                    Serial.println("[BTN] Hold -> Home");
                    returnHome();
                }
                _buttonHoldHandled = false;
            } else if (_buttonHoldHandled) {
                _buttonHoldHandled = false;
            } else if (_buttonSecondClickCandidate) {
                _buttonPendingClick = false;
                _buttonSecondClickCandidate = false;
                Serial0.println("[BTN] Double click -> Select");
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
    const uint32_t now = millis();
    if (now - _lastTrackballPoll < TrackballConfig::POLL_MS) return;
    _lastTrackballPoll = now;
    const uint8_t current = readTrackballLevels();
    if (!_trackballArmed) {
        if (current != _trackballPrevious) _trackballQuietSince = now;
        _trackballPrevious = current;
        if (now - _inputStartupAt >= InputConfig::STARTUP_SETTLE_MS &&
            now - _trackballQuietSince >= InputConfig::STARTUP_QUIET_MS) {
            _trackballArmed = true;
            Serial0.printf("[INPUT] Trackball armed: Hall=0x%X\n", unsigned(current));
        }
        return; // Never generate an edge from the initial baseline.
    }
    const uint8_t falling = static_cast<uint8_t>(_trackballPrevious & ~current);
    // The module's printed labels do not match its mounted physical orientation.
    // Based on observed movement, map raw Hall outputs to on-screen actions:
    // physical UP (raw LEFT sensor) -> Previous item;
    // physical DOWN (raw RIGHT sensor) -> Next item;
    // physical LEFT (raw DOWN sensor) -> Back;
    // physical RIGHT (raw UP sensor) -> Select.
    if (falling & (1U << 0)) countTrackballEdge(trackballRightEdges);
    if (falling & (1U << 1)) countTrackballEdge(trackballLeftEdges);
    if (falling & (1U << 2)) countTrackballEdge(trackballUpEdges);
    if (falling & (1U << 3)) countTrackballEdge(trackballDownEdges);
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

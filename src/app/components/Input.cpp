#include "app/Application.h"

#include "driver/gpio.h"
#include "esp_timer.h"
#include <Wire.h>
#include "I2CDiagnostics.h"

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

    const bool busReady = Wire.begin(I2CConfig::PIN_SDA, I2CConfig::PIN_SCL, I2CConfig::CLOCK_HZ);
    Wire.setTimeOut(TrackballConfig::I2C_TIMEOUT_MS);
    Serial0.printf("[I2C] begin=%s SDA=GPIO%d SCL=GPIO%d clock=%lu Hz\n",
        busReady ? "OK" : "FAILED", I2CConfig::PIN_SDA, I2CConfig::PIN_SCL,
        static_cast<unsigned long>(I2CConfig::CLOCK_HZ));
    if (busReady) scanI2CBus();
    _bootRawHigh = digitalRead(InputConfig::PIN_BOOT) != LOW;
    _trackball.begin();
    trackballUpEdges = trackballDownEdges = trackballLeftEdges = trackballRightEdges = 0;
    sampleTrackball(_trackballPrevious, millis());
    _buttonStableState = combinedButtonHigh();
    Serial0.println("[TRACKBALL] SX1509 IO0-4: U/D/L/R/BTN; IO12-15: R/G/B/W");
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
    sampleTrackball(_trackballPrevious, now);
    _lastTrackballPoll = now;
    trackballUpEdges = trackballDownEdges = trackballLeftEdges = trackballRightEdges = 0;

    // Discard button edges collected during hardware initialisation. Only the
    // interrupt producer changes the head; the loop advances the tail.
    buttonQueueTail = buttonQueueHead;
    buttonQueueOverflow = false;
    _bootRawHigh = digitalRead(InputConfig::PIN_BOOT) != LOW;
    _buttonStableState = combinedButtonHigh();
    _buttonLastAcceptedChange = now;
    _buttonPressedAt = now;
    _buttonPendingClick = false;
    _buttonSecondClickCandidate = false;
    _buttonHoldHandled = false;
    Serial0.printf("[INPUT] Startup baseline: Hall=0x%X BOOT=%s; navigation settling\n",
                   unsigned(_trackballPrevious), _buttonStableState ? "HIGH" : "LOW");
}

bool Application::hasRunningTask() const {
    const auto mode=_motorProfile.mode();
    const auto& st=_motorDevice.status();
    // Runtime state, not the current menu. A connected, idle controller
    // does not count as running; neither does an ON Dev5 unit at level 0.
    return _motorRunning || _motorSavePending || _stopAllPending ||
        mode==MotorProfile::Mode::Recording || mode==MotorProfile::Mode::Playing ||
        st.target || st.actual || _motorDevice.buttonPending() ||
        (st.dev5Power && st.buttonsReady &&
          (st.buttonsBusy || (st.power1 && st.level1) || (st.power2 && st.level2))) ||
        _ir.taskActive() || _usb.keyboardActive();
}

void Application::updateTrackballLed() {
    const uint32_t now=millis();
    if(_ledManualOverride && now-_ledManualAt>=5000) {
        _ledManualOverride=false;
        _ledAnimationAt=now-TrackballConfig::LED_ANIMATION_MS;
    }
    if(!_ledManualOverride && now-_ledAnimationAt>=TrackballConfig::LED_ANIMATION_MS) {
        _ledAnimationAt=now;
        uint8_t r=0,g=0,b=0;
        if(_loadingLedDepth) {
            if((now-_loadingLedAt)%TrackballConfig::LED_LOADING_PERIOD_MS<TrackballConfig::LED_LOADING_ON_MS)
                b=TrackballConfig::LED_ON_BRIGHTNESS;
        } else if(hasRunningTask()) {
            const uint32_t phase=now%TrackballConfig::LED_TASK_PERIOD_MS;
            const uint32_t fade=TrackballConfig::LED_TASK_FADE_MS;
            const uint32_t ramp=phase<fade?phase:phase<2*fade?2*fade-phase:0;
            r=uint8_t(ramp*TrackballConfig::LED_YELLOW_RED/fade);
            g=uint8_t(ramp*TrackballConfig::LED_YELLOW_GREEN/fade);
            // Yellow always wins while a task is active.
            _blueBlinkRemaining=0; _blueLedOn=false;
        } else {
            const uint32_t phase=now%TrackballConfig::LED_IDLE_PERIOD_MS;
            if(_blueBlinkRemaining && static_cast<int32_t>(now-_blueBlinkNextAt)>=0) {
                _blueLedOn=!_blueLedOn;
                if(!_blueLedOn) --_blueBlinkRemaining;
                _blueBlinkNextAt=now+80;
            }
            if(_blueBlinkRemaining) b=_blueLedOn?TrackballConfig::LED_ON_BRIGHTNESS:0;
            else if(phase<TrackballConfig::LED_IDLE_ON_MS) b=TrackballConfig::LED_ON_BRIGHTNESS;
            // Errors are reported on screen/serial, never by a standby red pulse.
        }
        // Explicitly force all non-blue channels OFF for standby/loading.
        if(_loadingLedDepth || !hasRunningTask()) _trackball.setRGBW(0,0,b,0);
        else _trackball.setRGBW(r,g,0,0);
    }
    _trackball.updateLedOutput(now);
}

void Application::confirmSelection() {
    if(hasRunningTask() || _ledManualOverride) return;
    _blueBlinkRemaining=3; _blueLedOn=true;
    _blueBlinkNextAt=millis()+80;
    _ledAnimationAt=millis()-TrackballConfig::LED_ANIMATION_MS;
    // Flush now, before selection invokes synchronous storage or drawing.
    updateTrackballLed();
}

void Application::beginLoadingLed() {
    if(_loadingLedDepth++!=0) return;
    _loadingLedAt=millis();
    _blueBlinkRemaining=0; _blueLedOn=false;
    if(!_ledManualOverride) {
        _trackball.setRGBW(0,0,TrackballConfig::LED_ON_BRIGHTNESS,0);
        _trackball.updateLedOutput(_loadingLedAt);
    }
    _ledAnimationAt=_loadingLedAt-TrackballConfig::LED_ANIMATION_MS;
}
void Application::endLoadingLed() {
    if(!_loadingLedDepth || --_loadingLedDepth) return;
    // Resume yellow for running tasks or blue idle after the load.
    _ledAnimationAt=millis()-TrackballConfig::LED_ANIMATION_MS;
    updateTrackballLed();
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
        _verticalNav.reset();
        return;
    }
    if (_usb.mouseMode()) {
        _horizontalNav.reset();
        _verticalNav.reset();
        _usb.updateMouse(upEdges, downEdges, leftEdges, rightEdges);
        return;
    }

    const auto action = _horizontalNav.update(millis(), upEdges, downEdges, leftEdges, rightEdges);
    const int trackballMovement = _verticalNav.update(millis(), upEdges, downEdges);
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
        _bootRawHigh = digitalRead(InputConfig::PIN_BOOT) != LOW;
        const bool level = combinedButtonHigh();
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
    bool sampledExpander = false;
    while (buttonQueueTail != buttonQueueHead || !sampledExpander) {
        uint32_t eventTime;
        if (buttonQueueTail != buttonQueueHead) {
            const uint8_t tail = buttonQueueTail;
            eventTime = buttonQueueTimes[tail];
            _bootRawHigh = buttonQueueStates[tail];
            buttonQueueTail = static_cast<uint8_t>((tail + 1) % BUTTON_QUEUE_SIZE);
        } else {
            sampledExpander = true;
            eventTime = millis();
        }
        const bool reading = combinedButtonHigh();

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
    uint8_t current = 0;
    if (!sampleTrackball(current, now)) {
        _trackballArmed = false;
        _trackballQuietSince = now;
        _horizontalNav.reset();
        _verticalNav.reset();
        trackballUpEdges = trackballDownEdges = trackballLeftEdges = trackballRightEdges = 0;
        return;
    }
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
    const uint8_t falling = TrackballConfig::INPUT_ACTIVE_LOW
        ? static_cast<uint8_t>(_trackballPrevious & ~current)
        : static_cast<uint8_t>(~_trackballPrevious & current);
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

bool Application::sampleTrackball(uint8_t& levels, uint32_t now) {
    bool buttonHigh = true;
    if (!_trackball.sample(levels, buttonHigh, now)) {
        if (!_trackballButtonHigh && _bootRawHigh) {
            if (_usb.mouseButtonActive()) _usb.mouseButton(true, now);
            _buttonArmed = false;
            _buttonQuietSince = now;
            _buttonPendingClick = _buttonHoldHandled = _buttonSecondClickCandidate = false;
        }
        _trackballButtonHigh = _trackballButtonRaw = true;
        _trackballButtonChangedAt = now;
        return false;
    }
    if (buttonHigh != _trackballButtonRaw) {
        _trackballButtonRaw = buttonHigh;
        _trackballButtonChangedAt = now;
    }
    if (now - _trackballButtonChangedAt >= InputConfig::DEBOUNCE_MS)
        _trackballButtonHigh = _trackballButtonRaw;
    return true;
}
void Application::setTrackballLed(int channel, bool on) {
    _trackball.setLed(channel, on);
}

void Application::setTrackballError(bool active) {
    if(active) Serial0.println("[TRACKBALL] Persistent service error; see diagnostics");
}
void Application::signalTrackballError() {
    Serial0.println("[TRACKBALL] Operation error; see on-screen status");
}

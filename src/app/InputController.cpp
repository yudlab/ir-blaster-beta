#include "Application.h"
#include "config.h"

namespace {
constexpr int MOUSE_SENSITIVITY_LEVELS = 4;
}

void Application::moveSelection(int direction) {
    int count = 1;
    switch (_screen) {
        case Screen::HOME: count = 6; break;
        case Screen::MOUSE_MENU: count = 2; break;
        case Screen::MOUSE_SENSITIVITY: count = MOUSE_SENSITIVITY_LEVELS; break;
        case Screen::KEYBOARD_MENU: count = 2; break;
        case Screen::KEYBOARD_FILES: count = _keyboardFiles.empty() ? 1 : static_cast<int>(_keyboardFiles.size()); break;
        case Screen::IR_MENU: count = 6; break;
        case Screen::IR_COPY_BRANDS: count = _irItems.empty() ? 1 : static_cast<int>(_irItems.size()); break;
        case Screen::IR_COPY_MATCH: count = 2; break;
        case Screen::IR_RUN_SOURCE: count = 2; break;
        case Screen::IR_SAVE_TARGET: count = _irItems.empty() ? 1 : static_cast<int>(_irItems.size()); break;
        case Screen::IR_UNIVERSAL:
            count = static_cast<int>(_irItems.size()) +
                    (_universalOffset > 0 ? 1 : 0) + (_universalHasMore ? 1 : 0);
            if (count < 1) count = 1;
            break;
        case Screen::IR_BUTTON_ACTION: case Screen::IR_SHORTCUTS:
            count = _irItems.empty() ? 1 : static_cast<int>(_irItems.size());
            break;
        case Screen::IR_SAVED_REMOTES: case Screen::IR_SAVED_BUTTONS:
        case Screen::IR_DATABASE: case Screen::IR_SCRIPTS: count = _irItems.empty() ? 1 : static_cast<int>(_irItems.size()); break;
        case Screen::SD_TOOLBOX: count = 6; break;
        case Screen::SD_BROWSER:
            count = static_cast<int>(_directoryEntries.size()) + 4 +
                    (_directoryOffset > 0 ? 1 : 0) + (_directoryHasMore ? 1 : 0);
            break;
        case Screen::SD_FORMAT_CONFIRM: case Screen::SD_DELETE_CONFIRM: count = 2; break;
        default: return;
    }
    _selectedItem = (_selectedItem + direction + count) % count;
    if (_screen == Screen::SD_BROWSER) _selectedFile = _selectedItem;
    // Keep the current screen intact and repaint only the affected menu rows.
    _display.updateSelection(_selectedItem);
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


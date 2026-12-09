#include "app/Application.h"
#include <Preferences.h>

namespace {
constexpr uint16_t verticalEdges[] = {5, 4, 3, 2, 1};
constexpr uint16_t horizontalEdges[] = {7, 5, 3, 2, 1};
constexpr const char* names[] = {"Very low", "Low", "Normal", "High", "Very high"};
uint8_t checked(uint8_t n, uint8_t fallback) { return n < 5 ? n : fallback; }
}

void Application::loadTrackballSettings() {
    Preferences prefs;
    if (prefs.begin("trackball", true)) {
        _verticalSensitivity = checked(prefs.getUChar("vertical", 4), 4);
        _horizontalSensitivity = checked(prefs.getUChar("horizontal", 2), 2);
        prefs.end();
    }
    applyTrackballSettings();
}

bool Application::saveTrackballSettings() {
    Preferences prefs;
    if (!prefs.begin("trackball", false)) return false;
    const bool v = prefs.getUChar("vertical", 255) == _verticalSensitivity ||
        prefs.putUChar("vertical", _verticalSensitivity) == 1;
    const bool h = prefs.getUChar("horizontal", 255) == _horizontalSensitivity ||
        prefs.putUChar("horizontal", _horizontalSensitivity) == 1;
    prefs.end();
    return v && h;
}

void Application::applyTrackballSettings() {
    _verticalNav.setThreshold(verticalEdges[_verticalSensitivity]);
    _horizontalNav.setThreshold(horizontalEdges[_horizontalSensitivity]);
}

bool Application::isSettingsScreen() const {
    return _screen == Screen::SETTINGS || _screen == Screen::TRACKBALL_SETTINGS ||
        _screen == Screen::TRACKBALL_VERTICAL || _screen == Screen::TRACKBALL_HORIZONTAL;
}

void Application::renderSettings() {
    if (_screen == Screen::SETTINGS) {
        _display.drawList("SETTINGS", {"Trackball sensitivity"}, _selectedItem, "Navigation settings");
    } else if (_screen == Screen::TRACKBALL_SETTINGS) {
        _display.drawList("TRACKBALL SETTINGS",
            {String("Up / Down: ") + names[_verticalSensitivity],
             String("Left / Right: ") + names[_horizontalSensitivity], "Reset defaults"},
            _selectedItem, _settingsSaveFailed ? "Flash save failed; active for now" : "Saved in flash on selection");
    } else {
        const bool vertical = _screen == Screen::TRACKBALL_VERTICAL;
        std::vector<String> items;
        for (int i = 0; i < 5; ++i) {
            items.push_back(String(names[i]) + " (" +
                String(vertical ? verticalEdges[i] : horizontalEdges[i]) + " pulses)");
        }
        _display.drawList(vertical ? "UP / DOWN" : "LEFT / RIGHT", items, _selectedItem,
            "Select to apply and save");
    }
}

void Application::selectSettings() {
    if (_screen == Screen::SETTINGS) {
        _screen = Screen::TRACKBALL_SETTINGS;
        _selectedItem = 0;
    } else if (_screen == Screen::TRACKBALL_SETTINGS) {
        if (_selectedItem == 0) {
            _screen = Screen::TRACKBALL_VERTICAL;
            _selectedItem = _verticalSensitivity;
        } else if (_selectedItem == 1) {
            _screen = Screen::TRACKBALL_HORIZONTAL;
            _selectedItem = _horizontalSensitivity;
        } else {
            _verticalSensitivity = 4;
            _horizontalSensitivity = 2;
            applyTrackballSettings();
            _settingsSaveFailed = !saveTrackballSettings();
        }
    } else {
        const bool vertical = _screen == Screen::TRACKBALL_VERTICAL;
        if (vertical) _verticalSensitivity = _selectedItem;
        else _horizontalSensitivity = _selectedItem;
        applyTrackballSettings();
        _settingsSaveFailed = !saveTrackballSettings();
        _screen = Screen::TRACKBALL_SETTINGS;
        _selectedItem = vertical ? 0 : 1;
    }
    render();
}

void Application::backSettings() {
    if (_screen == Screen::SETTINGS) {
        _screen = Screen::HOME;
        _selectedItem = 10;
    } else if (_screen == Screen::TRACKBALL_SETTINGS) {
        _screen = Screen::SETTINGS;
        _selectedItem = 0;
    } else {
        _selectedItem = _screen == Screen::TRACKBALL_VERTICAL ? 0 : 1;
        _screen = Screen::TRACKBALL_SETTINGS;
    }
    render();
}

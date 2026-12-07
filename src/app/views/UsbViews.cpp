#include "app/Application.h"

void Application::selectUsb() {
    if (_screen == Screen::MOUSE_MENU) {
        if (_selectedItem == 0) {
            _usb.enterMouse();
            _screen = Screen::MOUSE_MODE;
            Serial0.println("[USB] Mouse Mode active; trackball controls pointer");
        } else {
            _screen = Screen::MOUSE_SENSITIVITY;
            _selectedItem = _usb.sensitivity();
        }
        render();
        return;
    }
    if (_screen == Screen::KEYBOARD_MENU) {
        if (_selectedItem == 0) {
            _messageTitle = "USB KEYBOARD";
            _messageBody = "USB HID keyboard ready.\nChoose a file to type or run.";
            _screen = Screen::MESSAGE;
        } else {
            loadKeyboardFiles();
            _screen = Screen::KEYBOARD_FILES;
            _selectedItem = 0;
        }
        render();
        return;
    }
    if (_screen == Screen::KEYBOARD_FILES) {
        if (_keyboardFiles.empty()) {
            _messageTitle = "NO KEYBOARD FILES";
            _messageBody = "Add .txt or .kbd files to /KEYBOARD on SD.";
            _screen = Screen::MESSAGE;
        } else runKeyboardFile(_keyboardFiles[_selectedItem].path);
        render();
        return;
    }
    if (_screen == Screen::MOUSE_SENSITIVITY) {
        _usb.setSensitivity(_selectedItem);
        _usb.saveMouseSettings(_storage);
        _screen = Screen::MOUSE_MENU;
        _selectedItem = 1;
        Serial0.printf("[MOUSE] Sensitivity set to level %d\n", _usb.sensitivity() + 1);
        render();
        return;
    }
}

void Application::backUsb() {
    if (_screen == Screen::KEYBOARD_FILES) {
        _screen = Screen::KEYBOARD_MENU; _selectedItem = 1; render(); return;
    }
    if (_screen == Screen::KEYBOARD_MENU) {
        _screen = Screen::HOME; _selectedItem = 5; render(); return;
    }
    if (_screen == Screen::MOUSE_SENSITIVITY) {
        _screen = Screen::MOUSE_MENU;
        _selectedItem = 1;
        render();
        return;
    }
    if (_screen == Screen::MOUSE_MENU) {
        _screen = Screen::HOME;
        _selectedItem = 4;
        render();
        return;
    }
    if (_screen == Screen::MOUSE_MODE) {
        exitMouseMode();
        return;
    }
}

void Application::renderUsb() {
    switch (_screen) {
        case Screen::MOUSE_MENU: {
            const std::vector<String> items = {"USB Mouse", "Mouse Sensitivity"};
            _display.drawList("MOUSE", items, _selectedItem, "Configure USB pointer");
            break;
        }
        case Screen::MOUSE_MODE:
            _display.drawMessage("MOUSE MODE",
                "USB HID mouse active.\nMove trackball to move pointer.\nBOOT: left click / drag.\nHold BOOT 1.5s: exit.");
            break;
        case Screen::KEYBOARD_MENU: {
            const std::vector<String> items = {"USB Keyboard Ready", "Keyboard Scripts / Text Files"};
            _display.drawList("KEYBOARD", items, _selectedItem, "USB OTG HID keyboard");
            break;
        }
        case Screen::KEYBOARD_FILES: {
            std::vector<String> labels;
            for (const StorageEntry& entry : _keyboardFiles) labels.push_back(entry.name);
            _display.drawList("KEYBOARD FILES", labels, _selectedItem,
                              "TXT: type text  KBD: run commands");
            break;
        }
        case Screen::MOUSE_SENSITIVITY: {
            const std::vector<String> levels = {
                "Slow", "Normal", "Fast (default)", "Very Fast"
            };
            _display.drawList("MOUSE SENSITIVITY", levels, _selectedItem,
                              "Select pointer speed");
            break;
        }
        default: break;
    }
}

void Application::loadKeyboardFiles() {
    if (!_storage.isMounted() && !_storage.begin()) { _keyboardFiles.clear(); return; }
    _storage.createDirectory("/KEYBOARD");
    _keyboardFiles = _storage.listDirectory("/KEYBOARD", 0, 40);
    for (size_t i = 0; i < _keyboardFiles.size();) {
        String name = _keyboardFiles[i].name; name.toLowerCase();
        if (_keyboardFiles[i].isDirectory || (!name.endsWith(".txt") && !name.endsWith(".kbd")))
            _keyboardFiles.erase(_keyboardFiles.begin() + i);
        else ++i;
    }
}

void Application::runKeyboardFile(const String& path) {
    if (!_storage.isMounted() && !_storage.begin()) {
        _messageTitle = "SD NOT READY";
        _messageBody = "Cannot read keyboard file.";
        _screen = Screen::MESSAGE;
        render();
        return;
    }
    File file = _storage.openFile(path, FILE_READ);
    if (!file) {
        _messageTitle = "FILE ERROR";
        _messageBody = "Could not open " + path;
        _screen = Screen::MESSAGE;
        render();
        return;
    }
    String lower = path;
    lower.toLowerCase();
    _messageTitle = lower.endsWith(".kbd") ? "RUNNING KEYBOARD" : "TYPING TEXT";
    _messageBody = "Sending to USB host...\nPress BOOT or trackball to stop.";
    _screen = Screen::MESSAGE;
    _usb.startKeyboard(file, path);
    render();
}

void Application::updateKeyboard() {
    if (!_usb.updateKeyboard(!combinedButtonHigh())) return;
    _keyboardIgnoreRelease = !combinedButtonHigh();
    _buttonPendingClick = false;
    _buttonSecondClickCandidate = false;
    _buttonHoldHandled = false;
    _messageTitle = _usb.keyboardCancelled() ? "KEYBOARD STOPPED" : "KEYBOARD FINISHED";
    _messageBody = "File: " + _usb.keyboardPath() + "\nCharacters typed: " + String(_usb.charactersTyped());
    _screen = Screen::MESSAGE;
    render();
}

void Application::exitMouseMode() {
    _usb.exitMouse();
    _screen = Screen::HOME;
    _selectedItem = 4;
    render();
    Serial0.println("[USB] Mouse Mode exited");
}

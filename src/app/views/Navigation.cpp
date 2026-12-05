#include "app/Application.h"

// Screen ranges correspond to the feature groups in Application::Screen.
bool Application::isUsbScreen() const {
    return _screen >= Screen::MOUSE_MENU && _screen <= Screen::KEYBOARD_FILES;
}
bool Application::isIrScreen() const {
    return _screen >= Screen::IR_MENU && _screen <= Screen::IR_SHORTCUTS;
}
bool Application::isStorageScreen() const {
    return _screen >= Screen::SD_TOOLBOX && _screen <= Screen::IMAGE_VIEWER;
}

void Application::moveSelection(int direction) {
    int count = 1;
    switch (_screen) {
        case Screen::HOME: count = 6; break;
        case Screen::MOUSE_MENU: count = 2; break;
        case Screen::MOUSE_SENSITIVITY: count = UsbHid::SENSITIVITY_LEVELS; break;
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
    _selectedItem = ((_selectedItem + direction) % count + count) % count;
    if (_screen == Screen::SD_BROWSER) _selectedFile = _selectedItem;
    // Keep the current screen intact and repaint only the affected menu rows.
    _display.updateSelection(_selectedItem);
}

void Application::select() {
    if (_usb.keyboardActive()) return;
    confirmSelection();
    if (_screen == Screen::HOME) openHomeItem();
    else if (isUsbScreen()) selectUsb();
    else if (isIrScreen()) selectIr();
    else if (isStorageScreen()) selectStorage();
    else if (_screen == Screen::SYSTEM_INFO || _screen == Screen::MESSAGE) returnHome();
}

void Application::back() {
    if (_usb.keyboardActive()) return;
    if (isUsbScreen()) backUsb();
    else if (isIrScreen()) backIr();
    else if (isStorageScreen()) backStorage();
    else returnHome();
}

void Application::openHomeItem() {
    switch (_selectedItem) {
        case 0: _screen = Screen::IR_MENU; _selectedItem = 0; break;
        case 1: _messageTitle = "TRACKBALL"; _messageBody = "UP / DOWN: move selection\nLEFT: back  RIGHT: open\nBOOT button: select"; _screen = Screen::MESSAGE; break;
        case 2:
            if (!_storage.isMounted()) _storage.begin();
            _screen = Screen::SD_TOOLBOX;
            _selectedItem = 0;
            break;
        case 3: _screen = Screen::SYSTEM_INFO; break;
        case 4:
            _screen = Screen::MOUSE_MENU;
            _selectedItem = 0;
            break;
        case 5:
            _screen = Screen::KEYBOARD_MENU;
            _selectedItem = 0;
            break;
    }
    render();
}

void Application::returnHome() {
    _screen = Screen::HOME;
    _selectedItem = 0;
    render();
}

void Application::render() {
    if (isUsbScreen()) renderUsb();
    else if (isIrScreen()) renderIr();
    else if (isStorageScreen()) renderStorage();
    else {
        switch (_screen) {
        case Screen::HOME:
            _display.drawHome(_selectedItem, _storage.isMounted() ? "SD card mounted" : "SD card not mounted");
            break;
        case Screen::SYSTEM_INFO: _display.drawSystemInfo(); break;
        case Screen::MESSAGE: _display.drawMessage(_messageTitle, _messageBody); break;
            default: break;
        }
    }
}

#include "app/Application.h"

// Screen ranges correspond to the feature groups in Application::Screen.
bool Application::isUsbScreen() const {
    return _screen >= Screen::MOUSE_MENU && _screen <= Screen::KEYBOARD_FILES;
}
bool Application::isIrScreen() const {
    return _screen >= Screen::IR_MENU && _screen <= Screen::IR_RESULT;
}
bool Application::isStorageScreen() const {
    return _screen >= Screen::SD_TOOLBOX && _screen <= Screen::IMAGE_VIEWER;
}

void Application::moveSelection(int direction) {
    int count = 1;
    switch (_screen) {
        case Screen::HOME: count = 12; break;
        case Screen::DEVICES_MENU: case Screen::DEVICE_BTS7690: case Screen::DEVICE_DEV5: case Screen::DEVICE_DEV5_SUB: count = deviceItemCount(); break;
        case Screen::DEVICE_BTS7960: case Screen::DEVICE_PROFILES: case Screen::DEVICE_PLAY: case Screen::DEVICE_SETTINGS: case Screen::DEVICE_COMP: case Screen::DEVICE_ONSET: case Screen::DEVICE_BOOST: case Screen::DEVICE_MAX: case Screen::DEVICE_PWM_FREQ: count = deviceItemCount(); break;
        case Screen::SETTINGS: count = 1; break;
        case Screen::TRACKBALL_SETTINGS: count = 3; break;
        case Screen::TRACKBALL_VERTICAL: case Screen::TRACKBALL_HORIZONTAL: count = 5; break;
        case Screen::BLE_MENU: case Screen::BLE_DEVICES: case Screen::BLE_CONNECTED:
        case Screen::BLE_SERVICES: case Screen::BLE_CHARACTERISTICS: case Screen::BLE_ACTION:
        case Screen::BLE_HEX: case Screen::BLE_CONFIRM: count = bluetoothItemCount(); break;
        case Screen::CAMERA_MENU: count = 2; break;
        case Screen::WIFI_MODE: count = 2; break;
        case Screen::WIFI_NETWORK: count = int(_wifi.savedNetworkCount()) + 1; break;
        case Screen::MOUSE_MENU: count = 2; break;
        case Screen::MOUSE_SENSITIVITY: count = UsbHid::SENSITIVITY_LEVELS; break;
        case Screen::KEYBOARD_MENU: count = 2; break;
        case Screen::KEYBOARD_FILES: count = _keyboardFiles.empty() ? 1 : static_cast<int>(_keyboardFiles.size()); break;
        case Screen::IR_MENU: count = 5; break;
        case Screen::IR_MULTI_NEXT: count = 2; break;
        case Screen::IR_REPLAY_LIST: count = irItemCount(); break;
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
    _horizontalNav.clearCandidate();
    _verticalNav.reset();
    if (_usb.keyboardActive()) return;
    confirmSelection();
    if (_screen == Screen::HOME) openHomeItem();
    else if (isDeviceScreen()) selectDevice();
    else if (isCameraScreen()) selectCamera();
    else if (isSettingsScreen()) selectSettings();
    else if (isUsbScreen()) selectUsb();
    else if (isIrScreen()) selectIr();
    else if (isStorageScreen()) selectStorage();
    else if (isWifiScreen()) selectWifi();
    else if (isBluetoothScreen()) selectBluetooth();
    else if (_screen == Screen::SYSTEM_INFO || _screen == Screen::MESSAGE) returnHome();
}

void Application::back() {
    _horizontalNav.clearCandidate();
    _verticalNav.reset();
    if (_usb.keyboardActive()) return;
    if (isDeviceScreen()) backDevice();
    else if (isCameraScreen()) backCamera();
    else if (isSettingsScreen()) backSettings();
    else if (isUsbScreen()) backUsb();
    else if (isIrScreen()) backIr();
    else if (isStorageScreen()) backStorage();
    else if (isWifiScreen()) backWifi();
    else if (isBluetoothScreen()) backBluetooth();
    else returnHome();
}

void Application::openHomeItem() {
    switch (_selectedItem) {
        case 0: _screen = Screen::IR_MENU; _selectedItem = 0; break;
        case 1: _messageTitle = "TRACKBALL"; _messageBody = "UP / DOWN: move selection\nLEFT: roll to back  RIGHT: roll to open\nBOOT/ball: double select, single back, hold home"; _screen = Screen::MESSAGE; break;
        case 2:
            // SD Explorer can rename/delete folders or remount a changed card.
            _ir.invalidateBrandIndex();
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
        case 6: openWifi(); return;
        case 7: openBluetooth(); return;
        case 8: _screen = Screen::CAMERA_MENU; _selectedItem = 0; break;
        case 9: _screen = Screen::PIN_OBSERVER; break;
        case 10: _screen = Screen::SETTINGS; _selectedItem = 0; break;
        case 11: _screen = Screen::DEVICES_MENU; _selectedItem = 0; break;
    }
    render();
}

void Application::returnHome() {
    if(_stopAllPending) return; // Keep the stop sequence alive until confirmed or failed.
    _horizontalNav.clearCandidate();
    _verticalNav.reset();
    if (isDeviceScreen() && _motorProfile.combined() && _motorProfile.mode()==MotorProfile::Mode::Playing) {
        finishCombinedReplay("Replay stopped from Home"); return;
    }
    if (isDeviceScreen()) stopDevices();
    if (isCameraScreen()) _camera.end();
    if (isIrScreen()) _ir.cancel();
    if (isWifiScreen()) _wifi.stop();
    if (isBluetoothScreen()) { _ble.stop(); _lastBleState = _ble.state(); }
    _screen = Screen::HOME;
    _selectedItem = 0;
    render();
}

void Application::render() {
    if (isDeviceScreen()) renderDevice();
    else if (isCameraScreen()) renderCamera();
    else if (isSettingsScreen()) renderSettings();
    else if (isUsbScreen()) renderUsb();
    else if (isIrScreen()) renderIr();
    else if (isStorageScreen()) renderStorage();
    else if (isWifiScreen()) renderWifi();
    else if (isBluetoothScreen()) renderBluetooth();
    else {
        switch (_screen) {
        case Screen::HOME:
            _display.drawHome(_selectedItem, _storage.isMounted() ? "SD card mounted" : "SD card not mounted");
            break;
        case Screen::SYSTEM_INFO: _display.drawSystemInfo(); break;
        case Screen::PIN_OBSERVER: renderPinObserver(true); break;
        case Screen::MESSAGE: _display.drawMessage(_messageTitle, _messageBody); break;
            default: break;
        }
    }
}

#include "Application.h"

void Application::begin() {
    Serial.println("[APP] Application::begin() starting");
    _usb.begin();
    Serial.println("[APP] Initialising TFT display...");
    _display.begin();
    beginInput();
    Serial.println("[APP] Initialising SD storage...");
    _storage.begin();
    _usb.loadMouseSettings(_storage);
    loadTrackballSettings();
    Serial.printf("[APP] SD mounted: %s\n", _storage.isMounted() ? "yes" : "no");
    _ir.begin();
    if (!_ir.ready()) setTrackballError(true);
    if (!_storage.isMounted()) signalTrackballError();
    Serial.println("[IR] Use the on-screen IR menu to save or replay commands.");
    render();
    armInputAfterStartup();
    Serial.println("[APP] Initial screen rendered");
}

void Application::update() {
    // Service the motor lease before UI work; never tie it to menu navigation.
    updateDevices();
    updateTrackballLed();
    updateIr();
    updateTrackball();
    updateCameraButton();
    updateButton();
    updateSerial();
    updateKeyboard();
    updateWifi();
    updateBluetooth();
    updateCamera();
    updatePinObserver();
}

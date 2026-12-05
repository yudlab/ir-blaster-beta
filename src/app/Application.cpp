#include "Application.h"

void Application::begin() {
    Serial0.println("[APP] Application::begin() starting");
    _usb.begin();
    beginInput();
    Serial0.println("[APP] Initialising TFT display...");
    _display.begin();
    Serial0.println("[APP] Initialising SD storage...");
    _storage.begin();
    _usb.loadMouseSettings(_storage);
    Serial0.printf("[APP] SD mounted: %s\n", _storage.isMounted() ? "yes" : "no");
    _ir.begin();
    if (!_ir.ready()) setTrackballError(true);
    Serial0.println("[IR] Type HELP in the USB serial monitor for remote/script commands.");
    render();
    Serial0.println("[APP] Initial screen rendered");
}

void Application::update() {
    updateTrackballLed();
    updateIr();
    updateTrackball();
    updateButton();
    updateSerial();
    updateKeyboard();
}

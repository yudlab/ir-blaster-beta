#include "app/Application.h"

bool Application::isCameraScreen() const {
    return _screen == Screen::CAMERA_MENU || _screen == Screen::CAMERA_PHOTO ||
        _screen == Screen::CAMERA_QR || _screen == Screen::CAMERA_RESULT;
}
void Application::renderCamera() {
    switch (_screen) {
        case Screen::CAMERA_MENU:
            _display.drawList("CAMERA", {"Take Photo", "Scan QR Code"}, _selectedItem, "Images and QR payloads saved to SD");
            break;
        case Screen::CAMERA_PHOTO:
            _display.drawMessage("CAMERA", "Starting preview... Select to capture");
            break;
        case Screen::CAMERA_QR:
            _display.drawMessage("SCAN QR CODE", "Point camera at a QR code.");
            break;
        case Screen::CAMERA_RESULT:
            _display.drawMessage(_cameraHasQr ? "QR FOUND - SELECT TO SAVE" : "CAMERA RESULT", _cameraResult);
            break;
        default: break;
    }
}
void Application::selectCamera() {
    if (_screen == Screen::CAMERA_MENU) {
        const bool qr = _selectedItem == 1;
        _cameraHasQr = false;
        _display.drawMessage("CAMERA", "Initialising camera...");
        if (!_camera.begin(qr)) {
            _cameraResult = "Camera init failed. Check PSRAM and camera cable. See serial log.";
            _screen = Screen::CAMERA_RESULT;
        } else {
            _screen = qr ? Screen::CAMERA_QR : Screen::CAMERA_PHOTO;
            _lastCameraFrame = 0;
        }
        render();
    } else if (_screen == Screen::CAMERA_PHOTO) {
        String path;
        const bool ok = _camera.savePhoto(_storage, path);
        _camera.end();
        _cameraHasQr = false;
        _cameraResult = ok ? "Saved: " + path : "Photo save failed. Check SD card.";
        _screen = Screen::CAMERA_RESULT;
        render();
    } else if (_screen == Screen::CAMERA_RESULT) {
        if (_cameraHasQr) {
            String path;
            if (_camera.saveQr(_storage, path)) {
                _cameraHasQr = false;
                _cameraResult = "Saved: " + path;
            } else {
                _cameraResult = "Save failed. Check SD and select to retry.\n" + _camera.qrPreview();
            }
            render();
        } else backCamera();
    }
}
void Application::backCamera() {
    _camera.end();
    _cameraHasQr = false;
    if (_screen == Screen::CAMERA_MENU) returnHome();
    else {
        _screen = Screen::CAMERA_MENU;
        _selectedItem = 0;
        render();
    }
}
void Application::updateCamera() {
    if (_screen != Screen::CAMERA_PHOTO && _screen != Screen::CAMERA_QR) return;
    const uint32_t now = millis();
    if (now - _lastCameraFrame < 200) return;
    _lastCameraFrame = now;
    if (_screen == Screen::CAMERA_PHOTO) _camera.preview(_display);
    else if (_camera.scan(_display)) {
        _camera.end();
        _cameraHasQr = true;
        _cameraResult = _camera.qrPreview() + "\n\nSelect: save to SD. Back: discard.";
        _screen = Screen::CAMERA_RESULT;
        render();
    }
}

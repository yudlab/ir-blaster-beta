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
            _display.beginCameraPreview(false);
            break;
        case Screen::CAMERA_QR:
            _display.beginCameraPreview(true);
            break;
        case Screen::CAMERA_RESULT:
            _display.drawMessage(_cameraHasQr ? "QR FOUND - BALL TO SAVE" : "CAMERA RESULT", _cameraResult);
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
            signalTrackballError();
            _cameraResult = "Camera init failed. Check PSRAM and camera cable. See serial log.";
            _screen = Screen::CAMERA_RESULT;
        } else {
            _screen = qr ? Screen::CAMERA_QR : Screen::CAMERA_PHOTO;
            _lastCameraFrame = 0;
            _cameraStatus = "";
            _cameraBallArmed = false;
        }
        render();
    } else if (_screen == Screen::CAMERA_PHOTO) {
        // Capture is reserved for the physical trackball button.
        return;
    } else if (_screen == Screen::CAMERA_RESULT) {
        if (_cameraHasQr) {
            String path;
            if (_camera.saveQr(_storage, path)) {
                _cameraHasQr = false;
                _cameraResult = "Saved: " + path;
            } else {
                signalTrackballError();
                _cameraResult = "Save failed. Check SD and press ball to retry.\n" + _camera.qrPreview();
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
    if (_screen == Screen::CAMERA_PHOTO) {
        if (_cameraStatus.length() && now - _cameraStatusAt >= 2500) _cameraStatus = "";
        _camera.preview(_display, _cameraStatus);
    }
    else if (_camera.scan(_display)) {
        _camera.end();
        _cameraHasQr = true;
        _cameraResult = _camera.qrPreview() + "\n\nTrackball: save to SD. BOOT: discard.";
        _screen = Screen::CAMERA_RESULT;
        render();
    }
}

bool Application::cameraBallAction() const {
    return _screen == Screen::CAMERA_PHOTO ||
        (_screen == Screen::CAMERA_RESULT && _cameraHasQr);
}

void Application::captureCameraPhoto() {
    String path;
    const bool ok = _camera.savePhoto(_storage, path);
    if (!ok) signalTrackballError();
    _cameraStatus = ok ? String("Saved: ") + path : "Capture failed - retry / check SD";
    _cameraStatusAt = millis();
    _display.drawCameraStatus(_cameraStatus);
}

void Application::updateCameraButton() {
    // Own the ball click in capture screens, including its release if a
    // successful QR save changes the screen. BOOT retains normal gestures.
    const bool active = cameraBallAction();
    if (!active) {
        _cameraBallScope = false;
        _cameraBallArmed = false;
    } else if (!_cameraBallScope) {
        _cameraBallScope = true;
        _cameraBallArmed = false;
    }
    if (!_trackball.inputsReady()) {
        _cameraBallArmed = false;
        _cameraBallClaimed = false;
        return;
    }
    if (_trackballButtonHigh) {
        _cameraBallClaimed = false;
        if (active) _cameraBallArmed = true;
        return;
    }
    if (!active || !_cameraBallArmed || _cameraBallClaimed || !_buttonArmed) return;
    _cameraBallArmed = false;
    _cameraBallClaimed = true;
    _buttonPendingClick = false;
    _buttonSecondClickCandidate = false;
    confirmSelection();
    if (_screen == Screen::CAMERA_PHOTO) captureCameraPhoto();
    else selectCamera();
}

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
        _cameraResult = _camera.qrPreview() + "\n\nBall: save. Hold: home. BOOT: discard.";
        _screen = Screen::CAMERA_RESULT;
        render();
    }
}

bool Application::cameraBallAction() const {
    return _screen == Screen::CAMERA_PHOTO || _screen == Screen::CAMERA_QR ||
        _screen == Screen::CAMERA_RESULT;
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
    // Own camera clicks until release, even when a hold has returned Home.
    // Never capture on press: a hold must not create an unwanted photo.
    const bool active = cameraBallAction();
    const uint32_t now = millis();
    if (!active) {
        _cameraBallScope = false;
        _cameraBallArmed = false;
        _cameraBallPressPending = false;
    } else if (!_cameraBallScope) {
        _cameraBallScope = true;
        _cameraBallArmed = false;
    }
    if (!_trackball.inputsReady()) {
        _cameraBallArmed = false;
        _cameraBallClaimed = false;
        _cameraBallPressPending = false;
        return;
    }
    if (_trackballButtonHigh) {
        const bool pending = _cameraBallPressPending;
        const uint32_t duration = now - _cameraBallPressedAt;
        _cameraBallClaimed = false;
        _cameraBallPressPending = false;
        if (active) _cameraBallArmed = true;
        if (active && pending) {
            if (duration >= InputConfig::HOLD_TO_HOME_MS) {
                confirmSelection();
                returnHome();
            } else if (_screen == _cameraBallPressScreen) {
                if (_screen == Screen::CAMERA_PHOTO) {
                    confirmSelection();
                    captureCameraPhoto();
                } else if (_screen == Screen::CAMERA_RESULT && _cameraHasQr) {
                    confirmSelection();
                    selectCamera();
                }
            }
        }
        return;
    }
    if (_cameraBallClaimed) {
        if (active && _cameraBallPressPending &&
            now - _cameraBallPressedAt >= InputConfig::HOLD_TO_HOME_MS) {
            _cameraBallPressPending = false;
            _cameraBallArmed = false;
            confirmSelection();
            returnHome(); // CameraService::end() releases buffers and camera.
            // Keep claimed until physical release; do not send a Home click.
        }
        return;
    }
    if (!active || !_cameraBallArmed || !_buttonArmed) return;
    _cameraBallArmed = false;
    _cameraBallClaimed = true;
    _cameraBallPressPending = true;
    _cameraBallPressedAt = now;
    _cameraBallPressScreen = _screen;
    _buttonPendingClick = false;
    _buttonSecondClickCandidate = false;
}

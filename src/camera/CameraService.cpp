#include "CameraService.h"
#include "config.h"
#include "display/TFTDisplay.h"
#include "storage/StorageManager.h"
#include <esp_camera.h>
#include <esp_heap_caps.h>
#include <cstring>
#include "quirc/quirc.h"

namespace {
bool saveBytes(StorageManager& storage, const char* dir, const char* prefix,
               const char* ext, const uint8_t* bytes, size_t len, String& path) {
    if (!storage.isMounted() && !storage.begin()) return false;
    if (!storage.exists(dir) && !storage.createDirectory(dir)) return false;
    const String base = String(dir) + "/" + prefix + String(millis());
    path = base + ext;
    for (unsigned i = 1; storage.exists(path); ++i) path = base + "_" + String(i) + ext;
    File file = storage.openFile(path, FILE_WRITE);
    if (!file) return false;
    const size_t written = file.write(bytes, len);
    file.close();
    if (written != len) { storage.remove(path); return false; }
    return true;
}
}
bool CameraService::begin(bool qrMode) {
    end();
    _payload.clear();
    _qrMode = qrMode;
    if (qrMode && !psramFound()) {
        Serial0.println("[CAM] QR scanning requires working PSRAM");
        return false;
    }
    camera_config_t c = {};
    c.ledc_channel = LEDC_CHANNEL_0; c.ledc_timer = LEDC_TIMER_0;
    c.pin_d0 = CameraConfig::PIN_Y2; c.pin_d1 = CameraConfig::PIN_Y3;
    c.pin_d2 = CameraConfig::PIN_Y4; c.pin_d3 = CameraConfig::PIN_Y5;
    c.pin_d4 = CameraConfig::PIN_Y6; c.pin_d5 = CameraConfig::PIN_Y7;
    c.pin_d6 = CameraConfig::PIN_Y8; c.pin_d7 = CameraConfig::PIN_Y9;
    c.pin_xclk = CameraConfig::PIN_XCLK; c.pin_pclk = CameraConfig::PIN_PCLK;
    c.pin_vsync = CameraConfig::PIN_VSYNC; c.pin_href = CameraConfig::PIN_HREF;
    c.pin_sccb_sda = CameraConfig::PIN_SIOD; c.pin_sccb_scl = CameraConfig::PIN_SIOC;
    c.pin_pwdn = CameraConfig::PIN_PWDN; c.pin_reset = CameraConfig::PIN_RESET;
    c.xclk_freq_hz = 20000000;
    c.pixel_format = qrMode ? PIXFORMAT_GRAYSCALE : PIXFORMAT_JPEG;
    c.frame_size = FRAMESIZE_QVGA; c.jpeg_quality = 12;
    c.fb_count = 1; c.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
    c.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
    const esp_err_t result = esp_camera_init(&c);
    if (result != ESP_OK) {
        Serial0.printf("[CAM] init failed: 0x%x\n", result);
        return false;
    }
    _ready = true;
    if (qrMode) {
        _decoder = quirc_new();
        if (!_decoder || quirc_resize(_decoder, 320, 240) < 0) { end(); return false; }
    }
    return true;
}
void CameraService::releasePreview() {
    if (_previewFrame) { esp_camera_fb_return(_previewFrame); _previewFrame = nullptr; }
}
void CameraService::end() {
    releasePreview();
    if (_decoder) { quirc_destroy(_decoder); _decoder = nullptr; }
    if (_ready) { esp_camera_deinit(); _ready = false; }
}
bool CameraService::preview(TFTDisplay& display, const String& status) {
    if (!_ready || _qrMode) return false;
    releasePreview();
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) return false;
    const bool ok = fb->format == PIXFORMAT_JPEG && fb->buf && fb->len &&
        display.drawCameraJpeg(fb->buf, fb->len, status);
    if (ok) _previewFrame = fb; // Borrow driver buffer until next preview or exit.
    else esp_camera_fb_return(fb);
    return ok;
}
bool CameraService::scan(TFTDisplay& display) {
    if (!_ready || !_decoder) return false;
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) return false;
    const bool valid = fb->format == PIXFORMAT_GRAYSCALE && fb->buf &&
        fb->width == 320 && fb->height == 240 && fb->len >= 320U * 240U;
    if (valid) {
        display.drawCameraGray(fb->buf, fb->width, fb->height);
        uint8_t* img = quirc_begin(_decoder, nullptr, nullptr);
        memcpy(img, fb->buf, 320U * 240U);
    }
    esp_camera_fb_return(fb);
    if (!valid) return false;
    quirc_end(_decoder);
    auto* code = static_cast<struct quirc_code*>(heap_caps_malloc(sizeof(struct quirc_code), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    auto* data = static_cast<struct quirc_data*>(heap_caps_malloc(sizeof(struct quirc_data), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    bool found = false;
    if (code && data) {
        for (int i = 0; i < quirc_count(_decoder); ++i) {
            quirc_extract(_decoder, i, code);
            if (quirc_decode(code, data) == QUIRC_SUCCESS && data->payload_len > 0 &&
                static_cast<size_t>(data->payload_len) <= sizeof(data->payload)) {
                _payload.assign(data->payload, data->payload + data->payload_len);
                found = true; break;
            }
        }
    }
    free(code); free(data);
    return found;
}
String CameraService::qrPreview() const {
    String result;
    const size_t limit = _payload.size() < 250 ? _payload.size() : 250;
    for (size_t i = 0; i < limit; ++i) {
        const uint8_t c = _payload[i];
        result += (c >= 32 && c <= 126) || c == '\n' ? char(c) : '.';
    }
    if (_payload.size() > limit) result += "...";
    return result;
}
bool CameraService::saveQr(StorageManager& storage, String& path) {
    if (_payload.empty()) return false;
    return saveBytes(storage, "/QR_CODES", "QR_", ".txt", _payload.data(), _payload.size(), path);
}
bool CameraService::savePhoto(StorageManager& storage, String& path) {
    if (!_ready || _qrMode) return false;
    if (!_previewFrame) {
        Serial0.println("[CAM] Capture: no preview frame yet");
        return false;
    }
    const bool ok = saveBytes(storage, "/DCIM", "IMG_", ".jpg",
        _previewFrame->buf, _previewFrame->len, path);
    Serial0.printf("[CAM] Capture %s: %s (%u bytes)\n",
        ok ? "saved" : "failed", path.c_str(), unsigned(_previewFrame->len));
    return ok;
}

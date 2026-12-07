#pragma once
#include <Arduino.h>
#include <vector>
struct quirc;
class TFTDisplay;
class StorageManager;
class CameraService {
public:
    bool begin(bool qrMode);
    void end();
    bool preview(TFTDisplay& display);
    bool scan(TFTDisplay& display);
    bool savePhoto(StorageManager& storage, String& path);
    bool saveQr(StorageManager& storage, String& path);
    String qrPreview() const;
private:
    bool _ready = false;
    bool _qrMode = false;
    struct quirc* _decoder = nullptr;
    std::vector<uint8_t> _payload;
};

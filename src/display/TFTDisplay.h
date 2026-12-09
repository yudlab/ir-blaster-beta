#pragma once

#include <Arduino.h>
#include <Adafruit_ST7789.h>
#include <TJpg_Decoder.h>
#include <FS.h>
#include <vector>

#include "config.h"

class TFTDisplay {
public:
    TFTDisplay();

    bool begin();
    void drawHome(int selectedItem, const String& status);
    void drawMessage(const String& title, const String& message);
    void drawSystemInfo();
    void drawPinObserver(const String (&rows)[7], bool initial);
    void drawList(const String& title, const std::vector<String>& items,
                  int selectedItem, const String& footer);
    void updateSelection(int selectedItem);
    void drawDeviceStatus(const String& first,const String& second);
    bool drawCameraJpeg(const uint8_t* jpeg, size_t len, const String& status);
    void drawCameraStatus(const String& status);
    void beginCameraPreview(bool qr);
    void drawCameraGray(const uint8_t* pixels, int width, int height);
    bool drawJpegFromFS(fs::FS& filesystem, const String& path);

private:
    Adafruit_ST7789 _tft;
    static TFTDisplay* _jpegTarget;
    static bool cameraJpegOutput(int16_t x, int16_t y, uint16_t width, uint16_t height, uint16_t* bitmap);
    enum class MenuMode : uint8_t { NONE, HOME, LIST };
    MenuMode _menuMode = MenuMode::NONE;
    int _lastSelected = 0;
    String _lastTitle;
    String _lastFooter;
    String _lastHomeStatus;
    std::vector<String> _lastItems;
    String _lastObserverRows[7];

    void drawListRow(int visibleRow, const String& label, bool selected);
    static bool jpegOutput(int16_t x, int16_t y, uint16_t width,
                           uint16_t height, uint16_t* bitmap);

    void drawHeader(const String& title);
    void drawMenuItem(int y, const String& label, bool selected);
    void drawText(const String& text, int16_t x, int16_t y, uint8_t size,
                  uint16_t foreground, uint16_t background);
};
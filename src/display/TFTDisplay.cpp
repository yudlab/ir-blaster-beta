#include "TFTDisplay.h"

#include <SPI.h>

TFTDisplay* TFTDisplay::_jpegTarget = nullptr;

TFTDisplay::TFTDisplay()
    : _tft(&SPI, DisplayConfig::PIN_CS, DisplayConfig::PIN_DC,
           DisplayConfig::PIN_RESET) {}

bool TFTDisplay::begin() {
    SPI.begin(DisplayConfig::PIN_SCLK, DisplayConfig::PIN_MISO,
              DisplayConfig::PIN_MOSI, DisplayConfig::PIN_CS);
    _tft.init(DisplayConfig::WIDTH, DisplayConfig::HEIGHT);
    _tft.setRotation(DisplayConfig::ROTATION);
    
    _tft.setTextWrap(true);
    _tft.fillScreen(ST77XX_BLACK);
    drawMessage("ESP IR BLASTER", "Display initialised");
    return true;
}

void TFTDisplay::drawText(const String& text, int16_t x, int16_t y,
                          uint8_t size, uint16_t foreground, uint16_t background) {
    _tft.setTextSize(size);
    _tft.setTextColor(foreground, background);
    _tft.setCursor(x, y);
    _tft.print(text);
}

void TFTDisplay::drawHeader(const String& title) {
    _tft.fillRect(0, 0, _tft.width(), 34, ST77XX_BLUE);
    drawText(title, 8, 9, 2, ST77XX_WHITE, ST77XX_BLUE);
    _tft.drawFastHLine(0, 34, _tft.width(), ST77XX_GREEN);
}

void TFTDisplay::drawMenuItem(int y, const String& label, bool selected) {
    const uint16_t bg = selected ? ST77XX_RED : ST77XX_BLACK;
    _tft.fillRoundRect(8, y, _tft.width() - 16, 30, 5, bg);
    drawText(String(selected ? "> " : "  ") + label, 16, y + 7, 2, ST77XX_WHITE, bg);
}

void TFTDisplay::drawHome(int selectedItem, const String& status) {
    _tft.setRotation(DisplayConfig::ROTATION);
    _tft.fillScreen(ST77XX_BLACK);
    drawHeader("ESP IR BLASTER");
    drawMenuItem(40, "IR", selectedItem == 0);
    drawMenuItem(76, "Trackball", selectedItem == 1);
    drawMenuItem(112, "SD Toolbox", selectedItem == 2);
    drawMenuItem(148, "System Information", selectedItem == 3);
    drawText(status, 8, 190, 1, ST77XX_GREEN, ST77XX_BLACK);
    drawText("Short: next  Double: select", 8, 214, 1, ST77XX_WHITE, ST77XX_BLACK);
}

void TFTDisplay::drawList(const String& title, const std::vector<String>& items,
                          int selectedItem, const String& footer) {
    _tft.setRotation(DisplayConfig::ROTATION);
    _tft.fillScreen(ST77XX_BLACK);
    drawHeader(title);
    const int maxVisible = 5;
    const int start = selectedItem >= maxVisible ? selectedItem - maxVisible + 1 : 0;
    for (int row = 0; row < maxVisible && start + row < static_cast<int>(items.size()); ++row) {
        const int y = 42 + row * 31;
        const bool selected = (start + row) == selectedItem;
        const uint16_t bg = selected ? ST77XX_RED : ST77XX_BLACK;
        _tft.fillRoundRect(6, y, _tft.width() - 12, 28, 4, bg);
        drawText(String(selected ? "> " : "  ") + items[start + row],
                 12, y + 6, 1, ST77XX_WHITE, bg);
    }
    drawText(footer, 8, 204, 1, ST77XX_GREEN, ST77XX_BLACK);
    drawText("Short: next  Double: open  Hold: back", 8, 222, 1, ST77XX_WHITE, ST77XX_BLACK);
}

bool TFTDisplay::jpegOutput(int16_t x, int16_t y, uint16_t width,
                            uint16_t height, uint16_t* bitmap) {
    if (!_jpegTarget || !bitmap) return false;
    _jpegTarget->_tft.drawRGBBitmap(x, y, bitmap, width, height);
    return true;
}

bool TFTDisplay::drawJpegFromFS(fs::FS& filesystem, const String& path) {
    
    _tft.fillScreen(ST77XX_BLACK);
    _jpegTarget = this;
    TJpgDec.setJpgScale(1);
    TJpgDec._swap = false;
    TJpgDec.setCallback(jpegOutput);
    const JRESULT decodeResult = TJpgDec.drawFsJpg(0, 0, path.c_str(), filesystem);
    _jpegTarget = nullptr;
    if (decodeResult != JDR_OK) return false;

    _tft.fillRect(0, 220, _tft.width(), 20, ST77XX_BLACK);
    _tft.setTextWrap(false);
    drawText("Hold BOOT: back", 4, 226, 1, ST77XX_GREEN, ST77XX_BLACK);
    _tft.setTextWrap(true);
    return true;
}

void TFTDisplay::drawMessage(const String& title, const String& message) {
    _tft.setRotation(DisplayConfig::ROTATION);
    _tft.fillScreen(ST77XX_BLACK);
    drawHeader(title);
    drawText(message, 12, 65, 1, ST77XX_YELLOW, ST77XX_BLACK);
    drawText("Long press to continue", 12, 222, 1, ST77XX_GREEN, ST77XX_BLACK);
}

void TFTDisplay::drawSystemInfo() {
    _tft.setRotation(DisplayConfig::ROTATION);
    _tft.fillScreen(ST77XX_BLACK);
    drawHeader("SYSTEM INFORMATION");
    drawText("Board: GOOUUU S3-CAM", 8, 48, 1, ST77XX_WHITE, ST77XX_BLACK);
    drawText("Flash: " + String(ESP.getFlashChipSize() / (1024 * 1024)) + " MB", 8, 72, 1, ST77XX_WHITE, ST77XX_BLACK);
    drawText("Free heap: " + String(ESP.getFreeHeap() / 1024) + " KB", 8, 96, 1, ST77XX_WHITE, ST77XX_BLACK);
    drawText(String("PSRAM: ") + (psramFound() ? "Available" : "Not found"), 8, 120, 1, ST77XX_WHITE, ST77XX_BLACK);
    drawText("SD: SDMMC 1-bit", 8, 144, 1, ST77XX_WHITE, ST77XX_BLACK);
    drawText("IR database: irdb by Simon Peter and contributors", 8, 174, 1, ST77XX_YELLOW, ST77XX_BLACK);
    drawText("Long press to return", 8, 222, 1, ST77XX_GREEN, ST77XX_BLACK);
}
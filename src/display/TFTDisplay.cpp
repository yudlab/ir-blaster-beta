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

void TFTDisplay::drawListRow(int visibleRow, const String& label, bool selected) {
    const int y = 42 + visibleRow * 31;
    const uint16_t bg = selected ? ST77XX_RED : ST77XX_BLACK;
    _tft.fillRoundRect(6, y, _tft.width() - 12, 28, 4, bg);
    drawText(String(selected ? "> " : "  ") + label, 12, y + 6, 1, ST77XX_WHITE, bg);
}

void TFTDisplay::drawHome(int selectedItem, const String& status) {
    _menuMode = MenuMode::HOME;
    _lastSelected = selectedItem;
    _lastHomeStatus = status;
    _tft.setRotation(DisplayConfig::ROTATION);
    _tft.fillScreen(ST77XX_BLACK);
    drawHeader("ESP IR BLASTER");
    drawMenuItem(36, "IR", selectedItem == 0);
    drawMenuItem(66, "Trackball", selectedItem == 1);
    drawMenuItem(96, "SD Toolbox", selectedItem == 2);
    drawMenuItem(126, "System Information", selectedItem == 3);
    drawMenuItem(156, "Mouse Mode", selectedItem == 4);
    drawMenuItem(186, "Mouse Sensitivity", selectedItem == 5);
    drawText(status, 8, 218, 1, ST77XX_GREEN, ST77XX_BLACK);
}

void TFTDisplay::drawList(const String& title, const std::vector<String>& items,
                          int selectedItem, const String& footer) {
    _menuMode = MenuMode::LIST;
    _lastTitle = title;
    _lastItems = items;
    _lastFooter = footer;
    _lastSelected = selectedItem;
    _tft.setRotation(DisplayConfig::ROTATION);
    _tft.fillScreen(ST77XX_BLACK);
    drawHeader(title);
    const int maxVisible = 5;
    const int start = selectedItem >= maxVisible ? selectedItem - maxVisible + 1 : 0;
    for (int row = 0; row < maxVisible && start + row < static_cast<int>(items.size()); ++row) {
        drawListRow(row, items[start + row], (start + row) == selectedItem);
    }
    drawText(footer, 8, 204, 1, ST77XX_GREEN, ST77XX_BLACK);
    drawText("Short: next  Double: open  Hold: back", 8, 222, 1, ST77XX_WHITE, ST77XX_BLACK);
}


void TFTDisplay::updateSelection(int selectedItem) {
    if (selectedItem == _lastSelected) return;

    if (_menuMode == MenuMode::HOME) {
        const char* labels[] = {"IR", "Trackball", "SD Toolbox", "System Information", "Mouse Mode", "Mouse Sensitivity"};
        const int rowY[] = {36, 66, 96, 126, 156, 186};
        if (_lastSelected >= 0 && _lastSelected < 6)
            drawMenuItem(rowY[_lastSelected], labels[_lastSelected], false);
        if (selectedItem >= 0 && selectedItem < 6)
            drawMenuItem(rowY[selectedItem], labels[selectedItem], true);
        _lastSelected = selectedItem;
        return;
    }

    if (_menuMode != MenuMode::LIST) return;

    const int oldStart = _lastSelected >= 5 ? _lastSelected - 4 : 0;
    const int newStart = selectedItem >= 5 ? selectedItem - 4 : 0;
    if (oldStart != newStart) {
        // Keep the header and footer intact; refresh only the scrolling list viewport.
        _tft.fillRect(0, 36, _tft.width(), 162, ST77XX_BLACK);
        for (int row = 0; row < 5 && newStart + row < static_cast<int>(_lastItems.size()); ++row)
            drawListRow(row, _lastItems[newStart + row], newStart + row == selectedItem);
        _lastSelected = selectedItem;
        return;
    }

    const int oldRow = _lastSelected - oldStart;
    const int newRow = selectedItem - newStart;
    if (oldRow >= 0 && oldRow < 5 &&
        _lastSelected >= 0 && _lastSelected < static_cast<int>(_lastItems.size()))
        drawListRow(oldRow, _lastItems[_lastSelected], false);
    if (newRow >= 0 && newRow < 5 &&
        selectedItem >= 0 && selectedItem < static_cast<int>(_lastItems.size()))
        drawListRow(newRow, _lastItems[selectedItem], true);
    _lastSelected = selectedItem;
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
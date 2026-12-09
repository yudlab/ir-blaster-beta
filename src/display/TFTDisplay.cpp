#include "TFTDisplay.h"

#include <SPI.h>

TFTDisplay* TFTDisplay::_jpegTarget = nullptr;

TFTDisplay::TFTDisplay()
    : _tft(&SPI, DisplayConfig::PIN_CS, DisplayConfig::PIN_DC,
           DisplayConfig::PIN_RESET) {}

bool TFTDisplay::begin() {
    SPI.begin(DisplayConfig::PIN_SCLK, DisplayConfig::PIN_MISO,
              DisplayConfig::PIN_MOSI, DisplayConfig::PIN_CS);
    Serial0.printf("[TFT] MOSI=%d SCLK=%d CS=%d DC=%d RST=%d BL=%d\n",
        DisplayConfig::PIN_MOSI, DisplayConfig::PIN_SCLK, DisplayConfig::PIN_CS,
        DisplayConfig::PIN_DC, DisplayConfig::PIN_RESET, DisplayConfig::PIN_BACKLIGHT);
    if (DisplayConfig::PIN_BACKLIGHT >= 0) {
        pinMode(DisplayConfig::PIN_BACKLIGHT, OUTPUT);
        digitalWrite(DisplayConfig::PIN_BACKLIGHT, DisplayConfig::BACKLIGHT_ACTIVE_HIGH ? HIGH : LOW);
    }
    _tft.init(DisplayConfig::WIDTH, DisplayConfig::HEIGHT);
    _tft.setSPISpeed(DisplayConfig::SPI_CLOCK_HZ);
    _tft.setRotation(DisplayConfig::ROTATION);
    
    _tft.setTextWrap(true);
    if (DisplayConfig::STARTUP_COLOR_TEST) {
        Serial0.println("[TFT] Startup colour test: RED, GREEN, BLUE");
        _tft.fillScreen(ST77XX_RED); delay(250);
        _tft.fillScreen(ST77XX_GREEN); delay(250);
        _tft.fillScreen(ST77XX_BLUE); delay(250);
    }
    _tft.fillScreen(ST77XX_BLACK);
    drawMessage("ESP-TOOLBOX", "Display initialised");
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

namespace {
const char* const HOME_ITEMS[] = {"IR", "Trackball", "SD Toolbox", "System Information", "Mouse", "Keyboard", "Wi-Fi Explorer", "Bluetooth", "Camera", "Pin Observer", "Settings", "Devices"};
constexpr int HOME_COUNT = sizeof(HOME_ITEMS) / sizeof(HOME_ITEMS[0]);
constexpr int HOME_VISIBLE = 6;
int homeStart(int selection) { return selection >= HOME_VISIBLE ? selection - HOME_VISIBLE + 1 : 0; }
int homeY(int row) { return 36 + row * 29; }
}

void TFTDisplay::drawHome(int selectedItem, const String& status) {
    _menuMode = MenuMode::HOME;
    _lastSelected = selectedItem;
    _lastHomeStatus = status;
    _tft.setRotation(DisplayConfig::ROTATION);
    _tft.fillScreen(ST77XX_BLACK);
    drawHeader("ESP-TOOLBOX");
    const int start = homeStart(selectedItem);
    for (int row = 0; row < HOME_VISIBLE && start + row < HOME_COUNT; ++row)
        drawMenuItem(homeY(row), HOME_ITEMS[start + row], start + row == selectedItem);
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
    drawText("Short: back  Double: open  Hold: home", 8, 222, 1, ST77XX_WHITE, ST77XX_BLACK);
}


void TFTDisplay::updateSelection(int selectedItem) {
    if (selectedItem == _lastSelected) return;

    if (_menuMode == MenuMode::HOME) {
        const int start = homeStart(selectedItem);
        if (homeStart(_lastSelected) != start) {
            drawHome(selectedItem, _lastHomeStatus);
            return;
        }
        if (_lastSelected >= start && _lastSelected < HOME_COUNT)
            drawMenuItem(homeY(_lastSelected - start), HOME_ITEMS[_lastSelected], false);
        if (selectedItem >= start && selectedItem < HOME_COUNT)
            drawMenuItem(homeY(selectedItem - start), HOME_ITEMS[selectedItem], true);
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
    drawText("BOOT: short back, hold home", 4, 226, 1, ST77XX_GREEN, ST77XX_BLACK);
    _tft.setTextWrap(true);
    return true;
}

void TFTDisplay::drawMessage(const String& title, const String& message) {
    _tft.setRotation(DisplayConfig::ROTATION);
    _tft.fillScreen(ST77XX_BLACK);
    drawHeader(title);
    drawText(message, 12, 65, 1, ST77XX_YELLOW, ST77XX_BLACK);
    drawText("BOOT: short back, hold home", 12, 222, 1, ST77XX_GREEN, ST77XX_BLACK);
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
    drawText("IR: raw command capture and replay", 8, 174, 1, ST77XX_YELLOW, ST77XX_BLACK);
    drawText("BOOT: short back, hold home", 8, 222, 1, ST77XX_GREEN, ST77XX_BLACK);
}
// QVGA rotated 90 degrees CCW, then center-cropped to the full
// 320x240 landscape screen. No stretching and no full RGB framebuffer.
// The rotated source is 240x320; the visible source area is 240x180.
namespace {
constexpr int SRC_W=320, SRC_H=240;
constexpr int VIEW_W=DisplayConfig::HEIGHT, VIEW_H=DisplayConfig::WIDTH;
constexpr int CROP_W=SRC_H, CROP_H=SRC_H*VIEW_H/VIEW_W;
constexpr int CROP_TOP=(SRC_W-CROP_H)/2;
static_assert(VIEW_W==320 && VIEW_H==240 && CROP_H==180,
              "Update camera viewport geometry if display dimensions change");
int ceilScale(int n,int out,int in) { return (n*out+in-1)/in; }
}
bool TFTDisplay::cameraJpegOutput(int16_t x,int16_t y,uint16_t width,
                                  uint16_t height,uint16_t* bitmap) {
    if (!_jpegTarget || !bitmap) return false;
    if (x<0 || y<0 || x>=SRC_W || y>=SRC_H) return true;
    const int xEnd=min(int(x)+int(width),SRC_W);
    const int yEnd=min(int(y)+int(height),SRC_H);
    const int dx0=ceilScale(y,VIEW_W,CROP_W);
    const int dx1=ceilScale(yEnd,VIEW_W,CROP_W);
    // Reverse source X to rotate CCW, then intersect with the center crop.
    const int top=max(0,SRC_W-xEnd-CROP_TOP);
    const int bottom=min(CROP_H,SRC_W-x-CROP_TOP);
    if (bottom<=top || dx1<=dx0) return true;
    const int dy0=ceilScale(top,VIEW_H,CROP_H);
    const int dy1=ceilScale(bottom,VIEW_H,CROP_H);
    const int tileWidth=dx1-dx0;
    uint16_t tile[VIEW_W*4];
    for(int dy=dy0;dy<dy1;dy+=4) {
        const int rows=min(4,dy1-dy);
        for(int r=0;r<rows;++r) {
            const int sx=SRC_W-1-CROP_TOP-(dy+r)*CROP_H/VIEW_H;
            for(int dx=dx0;dx<dx1;++dx) {
                const int sy=dx*CROP_W/VIEW_W;
                tile[r*tileWidth+dx-dx0]=bitmap[(sy-y)*width+sx-x];
            }
        }
        _jpegTarget->_tft.drawRGBBitmap(dx0,dy,tile,tileWidth,rows);
    }
    return true;
}

void TFTDisplay::beginCameraPreview(bool qr) {
    _menuMode=MenuMode::NONE;
    _tft.setRotation(DisplayConfig::ROTATION);
    _tft.fillScreen(ST77XX_BLACK);
    drawCameraStatus(qr?"Scanning QR... Hold ball: home":"Waiting for frame... Hold ball: home");
}

void TFTDisplay::drawCameraStatus(const String& status) {
    // No permanent footer: show the full image when no status is pending.
    if (!status.length()) return;
    const int maxChars=(_tft.width()-16)/6;
    String label=status.substring(0,maxChars);
    if (status.length()>unsigned(maxChars)) label=label.substring(0,maxChars-3)+"...";
    _tft.fillRect(0,_tft.height()-16,_tft.width(),16,ST77XX_BLACK);
    drawText(label,8,_tft.height()-12,1,ST77XX_GREEN,ST77XX_BLACK);
}

bool TFTDisplay::drawCameraJpeg(const uint8_t* jpeg,size_t len,const String& status) {
    _jpegTarget=this;
    TJpgDec.setJpgScale(1);
    TJpgDec._swap=false;
    TJpgDec.setCallback(cameraJpegOutput);
    const JRESULT result=TJpgDec.drawJpg(0,0,jpeg,len);
    _jpegTarget=nullptr;
    drawCameraStatus(status);
    return result==JDR_OK;
}

void TFTDisplay::drawCameraGray(const uint8_t* pixels,int width,int height) {
    if (!pixels || width!=SRC_W || height!=SRC_H) return;
    uint16_t strip[VIEW_W*4];
    for(int y=0;y<VIEW_H;y+=4) {
        const int rows=min(4,VIEW_H-y);
        for(int r=0;r<rows;++r) {
            const int sx=SRC_W-1-CROP_TOP-(y+r)*CROP_H/VIEW_H;
            for(int x=0;x<VIEW_W;++x) {
                const uint8_t v=pixels[(x*CROP_W/VIEW_W)*width+sx];
                strip[r*VIEW_W+x]=_tft.color565(v,v,v);
            }
        }
        _tft.drawRGBBitmap(0,y,strip,VIEW_W,rows);
    }
}

void TFTDisplay::drawPinObserver(const String (&rows)[7], bool initial) {
    _menuMode = MenuMode::NONE;
    if (initial) {
        _tft.setRotation(DisplayConfig::ROTATION);
        _tft.fillScreen(ST77XX_BLACK);
        drawHeader("PIN OBSERVER");
        drawText("Short: back   Hold: home", 8, 222, 1, ST77XX_WHITE, ST77XX_BLACK);
    }
    for (int i = 0; i < 7; ++i) {
        if (!initial && rows[i] == _lastObserverRows[i]) continue;
        const int y = 43 + i * 24;
        _tft.fillRect(0, y, _tft.width(), 20, ST77XX_BLACK);
        drawText(rows[i], 8, y + 2, 1, ST77XX_WHITE, ST77XX_BLACK);
        _lastObserverRows[i] = rows[i];
    }
}

void TFTDisplay::drawDeviceStatus(const String& first,const String& second) {
    _tft.fillRect(0,155,_tft.width(),65,ST77XX_BLACK);
    drawText(first.substring(0,50),8,160,1,ST77XX_GREEN,ST77XX_BLACK);
    drawText(second.substring(0,50),8,176,1,ST77XX_WHITE,ST77XX_BLACK);
    drawText("Pot switch OFF: stop   Hold: home",8,204,1,ST77XX_YELLOW,ST77XX_BLACK);
}

#pragma once

#include <Arduino.h>
#include <vector>

#include "display/TFTDisplay.h"
#include "storage/StorageManager.h"
#include "ir/IRService.h"
#include "app/components/UsbHid.h"

class Application {
public:
    void begin();
    void update();
    void moveSelection(int direction);
    void select();
    void back();

private:
    enum class Screen {
        HOME, MOUSE_MENU, MOUSE_MODE, MOUSE_SENSITIVITY, KEYBOARD_MENU, KEYBOARD_FILES, IR_MENU, IR_BRAND_LETTERS, IR_BRAND_LIST, IR_COPY_WAIT, IR_COPY_MATCH, IR_RUN_SOURCE, IR_SAVE_TARGET, IR_SAVE_WAIT, IR_STATUS, IR_SAVED_REMOTES,
        IR_SAVED_BUTTONS, IR_DATABASE, IR_SCRIPTS, IR_UNIVERSAL, IR_BUTTON_ACTION, IR_SHORTCUTS,
        SD_TOOLBOX, SD_BROWSER, SD_INFO, SD_RESULT,
        SD_FORMAT_CONFIRM, SD_DELETE_CONFIRM, IMAGE_VIEWER, SYSTEM_INFO, MESSAGE
    };

    TFTDisplay _display;
    StorageManager _storage;
    IRService _ir;
    UsbHid _usb;

    Screen _screen = Screen::HOME;
    int _selectedItem = 0;
    int _selectedFile = 0;
    int _viewerReturnSelection = 0;
    bool _buttonStableState = true;
    uint32_t _buttonLastAcceptedChange = 0;
    uint32_t _buttonPressedAt = 0;
    uint32_t _buttonPendingClickAt = 0;
    bool _buttonPendingClick = false;
    bool _buttonHoldHandled = false;
    bool _buttonSecondClickCandidate = false;
    String _currentPath = "/";
    String _viewerReturnPath = "/";
    String _viewingImagePath;
    Screen _resultReturnScreen = Screen::SD_TOOLBOX;
    int _resultReturnSelection = 0;
    String _messageTitle;
    String _messageBody;
    String _resultTitle;
    String _resultBody;
    String _pendingDeletePath;
    std::vector<StorageEntry> _directoryEntries;
    size_t _directoryOffset = 0;
    bool _directoryHasMore = false;
    static constexpr size_t DIRECTORY_PAGE_SIZE = 40;
    std::vector<String> _irItems;
    String _selectedRemote;
    String _selectedDatabaseCode;
    String _selectedButton;
    String _universalBrand;
    String _universalCategory;
    String _universalFile;
    String _universalCsvPath;
    String _selectedUniversalLabel;
    size_t _selectedUniversalRow = 0;
    int _universalLevel = 0;
    size_t _universalOffset = 0;
    bool _universalHasMore = false;
    static constexpr size_t UNIVERSAL_PAGE_SIZE = 32;
    bool _buttonActionIsUniversal = false;
    bool _brandForCopy = false;
    char _brandInitial = 'A';
    size_t _brandOffset = 0;
    bool _brandHasMore = false;
    int _brandSelection = 0;
    uint8_t _copyButtonIndex = 0;
    String _copyModelPath;
    uint8_t _copyMatchedButtons = 0;

    void render();
    void openImageViewer(const String& path);
    void openHomeItem();
    void refreshDirectory();
    void openSelectedFile();
    void returnHome();
    void runSDAction(int action);
    void showResult(const String& title, const String& body);
    void pollTrackball();
    void setTrackballLed(int channel, bool on);
    void setTrackballError(bool active);
    void loadKeyboardFiles();
    void runKeyboardFile(const String& path);
    std::vector<StorageEntry> _keyboardFiles;

    bool _sx1509PrimaryReady = false;
    bool _sx1509SecondaryReady = false;
    uint8_t _trackballPrevious = 0x0F;
    uint32_t _lastTrackballPoll = 0;
    bool _trackballError = false;
    uint8_t _whiteBlinkRemaining = 0;
    bool _whiteLedOn = false;
    uint32_t _whiteBlinkNextAt = 0;
    bool _keyboardIgnoreRelease = false;
    void beginInput();
    void updateTrackballLed();
    void confirmSelection();
    void updateIr();
    void updateTrackball();
    void updateButton();
    void updateSerial();
    void updateKeyboard();
    void exitMouseMode();
    void selectUsb();
    void backUsb();
    void renderUsb();
    void openBrandLetters(bool forCopy);
    void loadBrandLetters();
    void loadBrandPage();
    void selectBrand();
    void backBrand();
    void renderBrand();
    int brandItemCount() const;
    void startCopyBrand(const String& brand);
    void selectIr();
    void backIr();
    void renderIr();
    void selectStorage();
    void backStorage();
    void renderStorage();
    bool isUsbScreen() const;
    bool isIrScreen() const;
    bool isStorageScreen() const;
};

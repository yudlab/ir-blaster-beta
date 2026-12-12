#pragma once

#include <Arduino.h>
#include <vector>

#include "display/TFTDisplay.h"
#include "storage/StorageManager.h"
#include "ir/IRService.h"
#include "app/components/UsbHid.h"
#include "app/components/HorizontalNavigation.h"
#include "app/components/VerticalNavigation.h"
#include "config.h"
#include "camera/CameraService.h"
#include "app/components/Sx1509Trackball.h"
#include "app/components/Potentiometer.h"
#include "wifi/WifiExplorer.h"
#include "bluetooth/BluetoothService.h"
#include "devices/WifiWebSocketTransport.h"
#include "devices/Bts7960Device.h"
#include "devices/MotorProfile.h"

class Application {
public:
    void begin();
    void update();
    void moveSelection(int direction);
    void select();
    void back();

private:
    enum class Screen {
        HOME, MOUSE_MENU, MOUSE_MODE, MOUSE_SENSITIVITY, KEYBOARD_MENU, KEYBOARD_FILES, IR_MENU, IR_CAPTURE, IR_MULTI_NEXT, IR_REPLAY_LIST, IR_REPLAY_WAIT, IR_RESULT,
        SD_TOOLBOX, SD_BROWSER, SD_INFO, SD_RESULT,
        SD_FORMAT_CONFIRM, SD_DELETE_CONFIRM, IMAGE_VIEWER, WIFI_MODE, WIFI_NETWORK, WIFI_SESSION, BLE_MENU, BLE_PROGRESS, BLE_DEVICES, BLE_CONNECTED,
        BLE_SERVICES, BLE_CHARACTERISTICS, BLE_ACTION, BLE_HEX, BLE_CONFIRM, BLE_MESSAGE, SYSTEM_INFO, MESSAGE, CAMERA_MENU, CAMERA_PHOTO, CAMERA_QR, CAMERA_RESULT, PIN_OBSERVER, SETTINGS, TRACKBALL_SETTINGS, TRACKBALL_VERTICAL, TRACKBALL_HORIZONTAL, DEVICES_MENU, DEVICE_BTS7690, DEVICE_BTS7960, DEVICE_PROFILES, DEVICE_PLAY, DEVICE_SETTINGS, DEVICE_COMP, DEVICE_ONSET, DEVICE_BOOST, DEVICE_MAX, DEVICE_DEV5, DEVICE_DEV5_SUB
    };

    TFTDisplay _display;
    CameraService _camera;
    Sx1509Trackball _trackball;
    Potentiometer _pot;
    uint32_t _lastPinObserver = 0;
    void updatePinObserver();
    void renderPinObserver(bool initial);
    String _cameraResult;
    bool _cameraHasQr = false;
    uint32_t _lastCameraFrame = 0;
    void updateCamera();
    bool cameraBallAction() const;
    void updateCameraButton();
    void captureCameraPhoto();
    bool _cameraBallArmed = false;
    bool _cameraBallClaimed = false;
    bool _cameraBallScope = false;
    bool _cameraBallPressPending = false;
    uint32_t _cameraBallPressedAt = 0;
    Screen _cameraBallPressScreen = Screen::HOME;
    String _cameraStatus;
    uint32_t _cameraStatusAt = 0;
    void loadTrackballSettings();
    bool saveTrackballSettings();
    void applyTrackballSettings();
    bool isSettingsScreen() const;
    void renderSettings();
    void selectSettings();
    void backSettings();
    uint8_t _verticalSensitivity = 4;
    uint8_t _horizontalSensitivity = 2;
    VerticalNavigation _verticalNav;
    bool _settingsSaveFailed = false;
    void selectCamera();
    void renderCamera();
    bool isCameraScreen() const;
    void backCamera();
    StorageManager _storage;
    IRService _ir;
    UsbHid _usb;
    WifiExplorer _wifi{_storage};
    WifiExplorer::State _lastWifiState = WifiExplorer::State::Off;
    BluetoothService _ble;
    WifiWebSocketTransport _deviceTransport;
    Bts7960Device _motorDevice{_deviceTransport};
    MotorProfile _motorProfile{_storage};
    String _motorNote;
    uint8_t _motorMinimum=30, _motorMaximum=100, _motorOnset=50, _motorBoost=0;
    bool _motorRunning=false;
    bool _motorCompEnabled=false; // session only; never restore an enabled state
    unsigned motorComp() const;
    bool saveMotorComp(uint8_t onset,uint8_t boost);
    void serviceMotorIdle();
    void loadMotorSettings();
    bool saveMotorMinimum(uint8_t value);
    bool saveMotorMaximum(uint8_t value);
    std::vector<StorageEntry> _motorFiles;
    size_t _motorFileOffset=0;
    bool _motorFilesMore=false;
    uint32_t _motorStatusAt=0;
    bool _motorSavePending=false;
    uint32_t _motorSaveAt=0;
    void completeMotorRecording();
    int deviceItemCount() const;
    void loadMotorFiles();
    void finishMotorRecording(uint32_t now);
    void returnMotorPage(const String& note);
    void finishCombinedReplay(const String& note);
    String _motorLastStatus, _motorLastDetail;
    bool isDeviceScreen() const;
    void selectDevice();
    void backDevice();
    void renderDevice();
    void updateDevices();
    void updateMotorDevice();
    void stopDevices();
    void startStopAllTasks();
    void updateStopAllTasks();
    bool _stopAllPending=false;
    uint32_t _stopAllAt=0, _stopAllAckAt=0;
    String _stopAllNote, _replayShutdownNote;
    bool isMotorScreen() const;
    void ensureMotorConnection();
    bool isControllerMenu() const;
    String controllerMotorLabel() const;
    String controllerStatus() const;
    void updateControllerMenu();
    String _controllerLastView;
    void renderDev5();
    void updateDev5View();
    uint8_t _dev5Unit=0;
    String _dev5LastView;
    void drawMotorStatus();
    bool motorInputsValid() const;
    BluetoothService::State _lastBleState = BluetoothService::State::Off;

    Screen _screen = Screen::HOME;
    Screen _bleReturn = Screen::BLE_MENU;
    size_t _bleService = 0, _bleCharacteristic = 0;
    String _bleMessage;
    std::vector<uint8_t> _bleBytes;
    int _bleNibble = -1;
    int _selectedItem = 0;
    int _selectedFile = 0;
    int _viewerReturnSelection = 0;
    HorizontalNavigation _horizontalNav{TrackballConfig::NAV_HORIZONTAL_EDGES,
        TrackballConfig::NAV_HORIZONTAL_WINDOW_MS, TrackballConfig::NAV_VERTICAL_GUARD_MS,
        TrackballConfig::NAV_HORIZONTAL_RELEASE_MS};
    bool _trackballArmed = false;
    bool _buttonArmed = false;
    uint32_t _inputStartupAt = 0;
    uint32_t _trackballQuietSince = 0;
    uint32_t _buttonQuietSince = 0;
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
    int _irMenuSelection = 0;
    bool _irMultiple = false;
    String _irFolder, _irRoot, _irCsv;
    bool _irDatabase = false, _irFromStorage = false;
    char _irBrandLetter = 0;
    size_t _irFolderOffset = 0;
    int _irFolderSelection = 0, _irReturnSelection = 0, _irStorageSelection = 0;
    std::vector<IRDbCommand> _irDbItems;
    void openIrBrowser(const String& root, bool database);
    void openIrFileFromStorage(const String& path, bool csv);
    void startIrReplay(const String& path);
    void returnIrList();
    size_t _irOffset = 0;
    bool _irHasMore = false;
    static constexpr size_t IR_PAGE_SIZE = 32;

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

    bool _trackballButtonHigh = true;
    bool _bootRawHigh = true;
    bool _trackballButtonRaw = true;
    uint32_t _trackballButtonChangedAt = 0;
    bool combinedButtonHigh() const { return _bootRawHigh && (_cameraBallClaimed || cameraBallAction() || _trackballButtonHigh); }
    bool sampleTrackball(uint8_t& levels, uint32_t now);
    uint8_t _trackballPrevious = 0x0F;
    uint32_t _lastTrackballPoll = 0;
    bool _trackballError = false;
    bool _temporaryTrackballError = false;
    uint32_t _trackballErrorUntil = 0;
    void signalTrackballError();
    uint8_t _blueBlinkRemaining = 0;
    bool _blueLedOn = false;
    uint32_t _blueBlinkNextAt = 0;
    bool _keyboardIgnoreRelease = false;
    void beginInput();
    void armInputAfterStartup();
    void updateTrackballLed();
    void beginLoadingLed();
    void endLoadingLed();
    unsigned _loadingLedDepth=0;
    uint32_t _loadingLedAt=0;
    struct LoadingLedScope {
        Application& app;
        explicit LoadingLedScope(Application& a):app(a) { app.beginLoadingLed(); }
        ~LoadingLedScope() { app.endLoadingLed(); }
        LoadingLedScope(const LoadingLedScope&)=delete;
        LoadingLedScope& operator=(const LoadingLedScope&)=delete;
    };
    bool hasRunningTask() const;
    bool _ledManualOverride=false;
    uint32_t _ledManualAt=0, _ledAnimationAt=0;
    void confirmSelection();
    void updateIr();
    void updateTrackball();
    void updateButton();
    void updateSerial();
    void updateKeyboard();
    void updateWifi();
    void updateBluetooth();
    void openBluetooth();
    void scanBluetooth();
    void selectBluetooth();
    void backBluetooth();
    void renderBluetooth();
    bool isBluetoothScreen() const;
    int bluetoothItemCount();
    std::vector<String> bluetoothItems();
    void bleShowMessage(const String& text, Screen backTo);
    void openWifi();
    void selectWifi();
    void backWifi();
    void renderWifi();
    bool isWifiScreen() const;
    void exitMouseMode();
    void selectUsb();
    void backUsb();
    void renderUsb();
    void loadIrRecordings(char restoreLetter=0);
    void showIrResult(const String& title, const String& body);
    void finishIrRecording();
    int irItemCount() const;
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

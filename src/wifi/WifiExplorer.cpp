#include "WifiExplorer.h"
#include <esp_system.h>

namespace {
constexpr char SETTINGS[] = "/WIFI.CFG";
constexpr char SETTINGS_TEMP[] = "/WIFI.TMP";
constexpr char SETTINGS_BACKUP[] = "/WIFI.BAK";
constexpr uint32_t CONNECT_TIMEOUT_MS = 20000;

bool readSettings(File& file, String& mode, String& ssid, String& password) {
    if (!file || file.isDirectory() || file.size() > 256) return false;
    String version = file.readStringUntil('\n');
    mode = file.readStringUntil('\n');
    ssid = file.readStringUntil('\n');
    password = file.readStringUntil('\n');
    version.trim();
    mode.trim();
    return version == "WIFI1" && (mode == "hotspot" || mode == "network") &&
           ssid.length() <= 32 && password.length() <= 63;
}
}

void WifiExplorer::loadSettings() {
    _ssid = _networkPassword = _lastMode = "";
    _settingsSaved = true;
    File file = _storage.openFile(SETTINGS, FILE_READ);
    bool ok = readSettings(file, _lastMode, _ssid, _networkPassword);
    file.close();
    if (!ok) {
        file = _storage.openFile(SETTINGS_BACKUP, FILE_READ);
        ok = readSettings(file, _lastMode, _ssid, _networkPassword);
        file.close();
    }
    if (!ok) _ssid = _networkPassword = _lastMode = "";
}

bool WifiExplorer::saveSettings() {
    if (!_storage.isMounted()) return false;
    if (SD_MMC.exists(SETTINGS_TEMP) && !SD_MMC.remove(SETTINGS_TEMP)) return false;
    File file = _storage.openFile(SETTINGS_TEMP, FILE_WRITE);
    if (!file) return false;
    const String data = String("WIFI1\n") + _lastMode + "\n" + _ssid + "\n" + _networkPassword + "\n";
    const bool written = file.print(data) == data.length();
    file.flush();
    const bool ok = written && !file.getWriteError();
    file.close();
    if (!ok) { SD_MMC.remove(SETTINGS_TEMP); return false; }
    if (SD_MMC.exists(SETTINGS)) {
        if (SD_MMC.exists(SETTINGS_BACKUP) && !SD_MMC.remove(SETTINGS_BACKUP)) return false;
        if (!SD_MMC.rename(SETTINGS, SETTINGS_BACKUP)) return false;
    }
    if (!SD_MMC.rename(SETTINGS_TEMP, SETTINGS)) {
        if (SD_MMC.exists(SETTINGS_BACKUP)) SD_MMC.rename(SETTINGS_BACKUP, SETTINGS);
        return false;
    }
    if (SD_MMC.exists(SETTINGS_BACKUP)) SD_MMC.remove(SETTINGS_BACKUP);
    return true;
}

void WifiExplorer::newSession() {
    char pass[17];
    snprintf(pass, sizeof(pass), "%08lx%04lx", static_cast<unsigned long>(esp_random()),
             static_cast<unsigned long>(esp_random() & 0xffff));
    _sessionPassword = pass;
    char name[24];
    snprintf(name, sizeof(name), "ESP-Explorer-%04lX",
             static_cast<unsigned long>(ESP.getEfuseMac() & 0xffff));
    _apName = name;
    _error = "";
    _settingsSaved = true;
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
}

bool WifiExplorer::startHotspot(bool setupOnly) {
    stop();
    newSession();
    WiFi.mode(WIFI_AP);
    if (!WiFi.softAP(_apName.c_str(), _sessionPassword.c_str(), 1, false, 2)) {
        fail("Could not start hotspot.");
        return false;
    }
    _state = setupOnly ? State::Setup : State::Hotspot;
    if (!setupOnly) {
        _lastMode = "hotspot";
        _settingsSaved = saveSettings();
    }
    startServer();
    return true;
}

bool WifiExplorer::startSavedNetwork() {
    if (!hasSavedNetwork()) return false;
    stop();
    newSession();
    _newNetwork = false;
    return startNetwork(_ssid, _networkPassword);
}

bool WifiExplorer::startNetwork(const String& ssid, const String& password) {
    stopServer();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
    _pendingSsid = ssid;
    _pendingPassword = password;
    WiFi.begin(_pendingSsid.c_str(), _pendingPassword.length() ? _pendingPassword.c_str() : nullptr);
    _connectStarted = millis();
    _state = State::Connecting;
    return true;
}

void WifiExplorer::update() {
    if (_serverRunning) {
        _server.handleClient();
        // A disconnected multipart request must not leave a partial file behind.
        if (_uploadSeen) clearUpload();
    }
    if (_pendingNetwork && static_cast<int32_t>(millis() - _switchAt) >= 0) {
        _pendingNetwork = false;
        _newNetwork = true;
        startNetwork(_pendingSsid, _pendingPassword);
    }
    if (_state == State::Connecting) {
        if (WiFi.status() == WL_CONNECTED) {
            if (_newNetwork) { _ssid = _pendingSsid; _networkPassword = _pendingPassword; }
            _pendingSsid = _pendingPassword = "";
            _lastMode = "network";
            _settingsSaved = saveSettings();
            _state = State::Network;
            startServer();
        } else if (millis() - _connectStarted >= CONNECT_TIMEOUT_MS) {
            fail("Connection timed out. Check network name/password. Use setup to retry.");
        }
    } else if (_state == State::Network && WiFi.status() != WL_CONNECTED) {
        fail("Wi-Fi disconnected. Select a connection mode again.");
    }
}

void WifiExplorer::fail(const String& message) {
    stop();
    _error = message;
    _state = State::Error;
}

void WifiExplorer::stop() {
    stopServer();
    _pendingNetwork = false;
    _pendingSsid = _pendingPassword = "";
    _newNetwork = false;
    if (_state != State::Off || WiFi.getMode() != WIFI_OFF) {
        WiFi.disconnect(false, false);
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_OFF);
    }
    _sessionPassword = "";
    _state = State::Off;
}

String WifiExplorer::address() const {
    if (_state == State::Hotspot || _state == State::Setup) return WiFi.softAPIP().toString();
    if (_state == State::Network) return WiFi.localIP().toString();
    return "";
}

void WifiExplorer::startServer() {
    if (!_routesReady) { registerRoutes(); _routesReady = true; }
    _server.begin();
    _serverRunning = true;
}

void WifiExplorer::stopServer() {
    clearUpload();
    if (_serverRunning) _server.stop();
    _serverRunning = false;
}

#include "WifiExplorer.h"
#include <esp_system.h>

namespace {
constexpr uint32_t CONNECT_TIMEOUT_MS = 20000;
String randomPassword() {
    char pass[17];
    snprintf(pass,sizeof(pass),"%08lx%04lx",static_cast<unsigned long>(esp_random()),
        static_cast<unsigned long>(esp_random() & 0xffff));
    return String(pass);
}
}
void WifiExplorer::loadSettings() {
    _settingsSaved=_settings.load();
}
void WifiExplorer::newSession() {
    _sessionPassword = randomPassword();
    char name[24];
    snprintf(name, sizeof(name), "ESP-Explorer-%04lX",
             static_cast<unsigned long>(ESP.getEfuseMac() & 0xffff));
    _apName = name;
    _error = "";
    WiFi.persistent(false);
    WiFi.setAutoReconnect(false);
}

bool WifiExplorer::startHotspot(bool setupOnly) {
    stop();
    newSession();
    if (!_settings.hotspotPassword().length()) _settings.setHotspotPassword(_sessionPassword);
    else _sessionPassword=_settings.hotspotPassword();
    WiFi.mode(WIFI_AP);
    if (!WiFi.softAP(_apName.c_str(), _sessionPassword.c_str(), 1, false, 2)) {
        fail("Could not start hotspot.");
        return false;
    }
    _state = setupOnly ? State::Setup : State::Hotspot;
    if (!setupOnly) _settings.setLastMode("hotspot");
    _settingsSaved = _settings.save();
    startServer();
    return true;
}

bool WifiExplorer::startSavedNetwork(size_t index) {
    if(index>=_settings.profiles().size()) return false;
    const auto profile=_settings.profiles()[index];
    stop();
    newSession();
    return startNetwork(profile.ssid,profile.password);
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
        startNetwork(_pendingSsid, _pendingPassword);
    }
    if (_state == State::Connecting) {
        if (WiFi.status() == WL_CONNECTED) {
            _settingsSaved = _settings.remember(_pendingSsid,_pendingPassword) && _settings.save();
            _pendingSsid = _pendingPassword = "";
            // Do not reuse the persistent hotspot secret for LAN HTTP Basic auth.
            _sessionPassword=randomPassword();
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

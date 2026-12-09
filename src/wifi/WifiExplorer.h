#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "storage/StorageManager.h"
#include "WifiSettings.h"

class WifiExplorer {
public:
    enum class State { Off, Connecting, Hotspot, Setup, Network, Error };
    explicit WifiExplorer(StorageManager& storage) : _storage(storage), _settings(storage) {}
    void loadSettings();
    bool startHotspot(bool setupOnly = false);
    bool startSavedNetwork(size_t index);
    void update();
    void stop();

    State state() const { return _state; }
    size_t savedNetworkCount() const { return _settings.profiles().size(); }
    const String& networkSsid(size_t index) const { return _settings.profiles()[index].ssid; }
    const String& savedSsid() const { return _settings.lastSsid(); }
    const String& lastMode() const { return _settings.lastMode(); }
    const String& hotspotName() const { return _apName; }
    const String& sessionPassword() const { return _sessionPassword; }
    const String& error() const { return _error; }
    String address() const;
    bool settingsSaved() const { return _settingsSaved; }

private:
    StorageManager& _storage;
    WifiSettings _settings;
    WebServer _server{80};
    State _state = State::Off;
    bool _routesReady = false, _serverRunning = false;
    bool _settingsSaved = true, _pendingNetwork = false;
    uint32_t _connectStarted = 0, _switchAt = 0;
    String _apName, _sessionPassword, _error;
    String _pendingSsid, _pendingPassword;

    void newSession();
    bool startNetwork(const String& ssid, const String& password);
    void fail(const String& message);
    void startServer();
    void stopServer();
    void registerRoutes();
    bool authenticate(bool mutation = false);
    bool requireFiles(bool mutation = false);
    void listFiles();
    void downloadFile();
    void mutateFile(const char* action);
    void configureNetwork();
    void uploadChunk();
    void uploadComplete();
    void clearUpload();

    File _uploadFile;
    String _uploadTarget;
    bool _uploadSeen = false, _uploadReady = false, _uploadOwnsTemp = false;
    int _uploadStatus = 400;
    String _uploadMessage;
};

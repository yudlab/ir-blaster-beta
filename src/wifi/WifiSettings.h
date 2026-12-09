#pragma once
#include <Arduino.h>
#include <vector>
#include "storage/StorageManager.h"

// SD-backed Wi-Fi Explorer settings. Credentials are plaintext on the SD.
// WIFI1 is migrated on the next successful save; WIFI2 stores multiple profiles.
class WifiSettings {
public:
    struct Profile { String ssid, password; };
    static constexpr size_t MaxProfiles=32;
    explicit WifiSettings(StorageManager& storage):_storage(storage){}
    bool load();
    bool save();
    bool canStore(const String& ssid) const;
    bool remember(const String& ssid,const String& password);
    static bool validNetwork(const String& ssid,const String& password);
    const std::vector<Profile>& profiles() const { return _profiles; }
    const String& lastSsid() const { return _lastSsid; }
    const String& lastMode() const { return _lastMode; }
    const String& hotspotPassword() const { return _hotspotPassword; }
    void setHotspotPassword(const String& value) { _hotspotPassword=value; }
    void setLastMode(const String& value) { _lastMode=value; }
private:
    StorageManager& _storage;
    std::vector<Profile> _profiles;
    String _lastSsid,_lastMode="hotspot",_hotspotPassword;
    bool _writable=false;
    int indexOf(const String& ssid) const;
    static bool read(File& file,WifiSettings& out);
    bool readPath(const char* path,WifiSettings& out);
};

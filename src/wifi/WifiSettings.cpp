#include "WifiSettings.h"
#include <utility>

namespace {
constexpr char SETTINGS[]="/WIFI.CFG";
constexpr char TEMP[]="/WIFI.TMP";
constexpr char BACKUP[]="/WIFI.BAK";
constexpr size_t MAX_BYTES=4096;
bool validText(const String& s) {
    for(size_t i=0;i<s.length();++i) {
        const unsigned char c=s[i];
        if(c<32 || c==127) return false;
    }
    return true;
}
bool line(File& file,String& value,size_t maxLength) {
    value="";
    while(file.available()) {
        const int c=file.read();
        if(c=='\n') return true;
        if(c<32 || c==127 || value.length()>=maxLength) return false;
        if(!value.concat(char(c))) return false;
    }
    return false; // incomplete final line
}
bool validMode(const String& mode) { return mode=="hotspot" || mode=="network"; }
bool validHotspot(const String& pass) {
    return !pass.length() || (pass.length()>=8 && pass.length()<=63 && validText(pass));
}
}
bool WifiSettings::validNetwork(const String& ssid,const String& password) {
    return ssid.length()>0 && ssid.length()<=32 && validText(ssid) &&
        (!password.length() || (password.length()>=8 && password.length()<=63 && validText(password)));
}
int WifiSettings::indexOf(const String& ssid) const {
    for(size_t i=0;i<_profiles.size();++i) if(_profiles[i].ssid==ssid) return int(i);
    return -1;
}
bool WifiSettings::canStore(const String& ssid) const {
    return indexOf(ssid)>=0 || _profiles.size()<MaxProfiles;
}
bool WifiSettings::remember(const String& ssid,const String& password) {
    if(!validNetwork(ssid,password) || !canStore(ssid)) return false;
    const int i=indexOf(ssid);
    if(i>=0) _profiles[i].password=password;
    else _profiles.push_back({ssid,password});
    _lastSsid=ssid;
    _lastMode="network";
    return true;
}
bool WifiSettings::read(File& file,WifiSettings& out) {
    if(!file || file.isDirectory() || !file.size() || file.size()>MAX_BYTES) return false;
    String version,mode,hotspot,last,ssid,password,countText;
    if(!line(file,version,5) || !line(file,mode,7) || !validMode(mode)) return false;
    std::vector<Profile> profiles;
    if(version=="WIFI1") {
        if(!line(file,ssid,32) || !line(file,password,63)) return false;
        if(ssid.length()) {
            if(!validNetwork(ssid,password)) return false;
            profiles.push_back({ssid,password}); last=ssid;
        } else if(password.length()) return false;
    } else if(version=="WIFI2") {
        if(!line(file,hotspot,63) || !validHotspot(hotspot) ||
           !line(file,last,32) || !line(file,countText,2) || !countText.length()) return false;
        size_t count=0;
        for(size_t i=0;i<countText.length();++i) {
            const char c=countText[i];
            if(c<'0' || c>'9') return false;
            count=count*10+size_t(c-'0');
        }
        if(count>MaxProfiles) return false;
        profiles.reserve(count);
        for(size_t i=0;i<count;++i) {
            if(!line(file,ssid,32) || !line(file,password,63) || !validNetwork(ssid,password)) return false;
            for(const auto& profile:profiles) if(profile.ssid==ssid) return false;
            profiles.push_back({ssid,password});
        }
    } else return false;
    if(file.available()) return false;
    bool found=!last.length();
    for(const auto& profile:profiles) if(profile.ssid==last) found=true;
    if(!found || (mode=="network" && !last.length())) return false;
    out._profiles=std::move(profiles);
    out._lastSsid=last; out._lastMode=mode; out._hotspotPassword=hotspot;
    return true;
}
bool WifiSettings::readPath(const char* path,WifiSettings& out) {
    File file=_storage.openFile(path,FILE_READ);
    const bool ok=read(file,out);
    if(file) file.close();
    return ok;
}
bool WifiSettings::load() {
    _profiles.clear(); _lastSsid=""; _lastMode="hotspot"; _hotspotPassword="";
    _writable=false;
    if(!_storage.isMounted()) return false;
    if(readPath(SETTINGS,*this) || readPath(BACKUP,*this)) { _writable=true; return true; }
    // A first save may have been interrupted before publication.
    if(!_storage.exists(SETTINGS) && !_storage.exists(BACKUP)) {
        if(_storage.exists(TEMP)) {
            if(!readPath(TEMP,*this)) return false;
            if(!_storage.rename(TEMP,SETTINGS)) return false;
        }
        _writable=true; return true;
    }
    // Do not replace unrecoverable credential files silently.
    return false;
}
bool WifiSettings::save() {
    if(!_writable || !_storage.isMounted() || !validMode(_lastMode) ||
       !validHotspot(_hotspotPassword) || _profiles.size()>MaxProfiles ||
       (_lastMode=="network" && indexOf(_lastSsid)<0)) return false;
    if(_storage.exists(TEMP) && !_storage.remove(TEMP)) return false;
    File file=_storage.openFile(TEMP,FILE_WRITE);
    if(!file) return false;
    bool ok=true;
    auto writeLine=[&](const String& s) {
        if(file.print(s)!=s.length() || file.write(uint8_t('\n'))!=1) ok=false;
    };
    writeLine("WIFI2"); writeLine(_lastMode); writeLine(_hotspotPassword);
    writeLine(_lastSsid); writeLine(String(_profiles.size()));
    for(const auto& profile:_profiles) {
        writeLine(profile.ssid); writeLine(profile.password);
    }
    file.flush(); ok=ok && !file.getWriteError(); file.close();
    WifiSettings verified(_storage);
    if(!ok || !readPath(TEMP,verified)) { _storage.remove(TEMP); return false; }
    if(_storage.exists(SETTINGS)) {
        WifiSettings previous(_storage);
        if(readPath(SETTINGS,previous)) {
            if(_storage.exists(BACKUP) && !_storage.remove(BACKUP)) return false;
            if(!_storage.rename(SETTINGS,BACKUP)) return false;
        } else {
            // Keep the last valid backup when recovering a corrupt main file.
            if(!readPath(BACKUP,previous) || !_storage.remove(SETTINGS)) return false;
        }
    }
    if(!_storage.rename(TEMP,SETTINGS)) {
        if(_storage.exists(BACKUP) && !_storage.exists(SETTINGS)) _storage.rename(BACKUP,SETTINGS);
        return false;
    }
    if(_storage.exists(BACKUP)) _storage.remove(BACKUP);
    return true;
}

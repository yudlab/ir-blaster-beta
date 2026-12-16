#include "WifiWebSocketTransport.h"
#include "devices/Bts7960WifiConfig.h"
#include <WiFi.h>
#include <cstring>
#include <utility>

namespace {
void logWifiEvent(arduino_event_id_t event, arduino_event_info_t info) {
    switch(event) {
        case ARDUINO_EVENT_WIFI_STA_CONNECTED:
            Serial0.println("[BTS WiFi] Associated with AP; waiting for DHCP"); break;
        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
            Serial0.printf("[BTS WiFi] Disconnected, reason=%u\n",unsigned(info.wifi_sta_disconnected.reason)); break;
        case ARDUINO_EVENT_WIFI_STA_GOT_IP:
            Serial0.println("[BTS WiFi] DHCP address acquired"); break;
        case ARDUINO_EVENT_WIFI_STA_LOST_IP:
            Serial0.println("[BTS WiFi] IP lost"); break;
        default: break;
    }
}
}


bool WifiWebSocketTransport::begin(Handler handler) {
    stop(); handler_=std::move(handler); error_=""; receivedText_=false;
    const size_t n=strlen(BtsConfig::Password);
    if(n<12 || n>63 || strcmp(BtsConfig::Password,"REPLACE_WITH_YOUR_PRIVATE_PASSWORD")==0) {
        error_="Set Bts7960WifiLocal.h password"; return false;
    }
    const size_t ssidLength=strlen(BtsConfig::Ssid);
    if(!ssidLength || ssidLength>32) { error_="Invalid motor SSID length"; return false; }
    WiFi.persistent(false);
    if(!WiFi.mode(WIFI_STA)) { error_="Wi-Fi station startup failed"; return false; }
    WiFi.setAutoReconnect(false);
    WiFi.disconnect(false,true);
    WiFi.setSleep(false);
    WiFi.setMinSecurity(WIFI_AUTH_WPA2_PSK);
    wifiEventId_=WiFi.onEvent(logWifiEvent);
    eventRegistered_=true;
    Serial0.printf("[BTS WiFi] Looking for SSID '%s' (%u bytes); password length=%u\n",
        BtsConfig::Ssid,unsigned(ssidLength),unsigned(n));
    active_=true; failed_=false; scanning_=true; started_=millis();
    lastWifiStatus_=-1;
    WiFi.scanDelete();
    const int result=WiFi.scanNetworks(true,false);
    if(result==WIFI_SCAN_FAILED) { scanning_=false; join(); }
    return true;
}
void WifiWebSocketTransport::join() {
    scanning_=false;
    started_=millis();
    const auto result=WiFi.begin(BtsConfig::Ssid,BtsConfig::Password);
    Serial0.printf("[BTS WiFi] WiFi.begin status=%d\n",int(result));
}
void WifiWebSocketTransport::tryOtherEndpoint() {
    if(!receivedText_) legacyPath_=!legacyPath_;
}
void WifiWebSocketTransport::fail(const char* reason) {
    if(!active_ || failed_) return;
    error_=reason; failed_=true; connected_=false;
    Serial0.printf("[BTS WiFi] %s\n",reason);
    if(handler_) handler_(Event::Error,nullptr,0);
}
void WifiWebSocketTransport::loop() {
    if(!active_ || failed_) return;
    if(scanning_) {
        const int count=WiFi.scanComplete();
        if(count==WIFI_SCAN_RUNNING) {
            if(millis()-started_>=BtsConfig::ScanMs) fail("Wi-Fi scan timed out");
            return;
        }
        bool found=false;
        if(count>=0) {
            Serial0.printf("[BTS WiFi] Scan found %d networks\n",count);
            for(int i=0;i<count && i<256;++i) {
                const String ssid=WiFi.SSID(i);
                Serial0.printf("[BTS WiFi] SSID='%s' ch=%ld RSSI=%ld auth=%d\n",
                    ssid.c_str(),long(WiFi.channel(i)),long(WiFi.RSSI(i)),int(WiFi.encryptionType(i)));
                if(ssid==BtsConfig::Ssid) found=true;
            }
        } else Serial0.println("[BTS WiFi] Scan failed; attempting direct join");
        WiFi.scanDelete();
        if(count>=0 && !found) {
            fail("Motor SSID not found - check AP"); return;
        }
        join();
    }
    if(!socketStarted_) {
        const int status=int(WiFi.status());
        if(status!=lastWifiStatus_) {
            lastWifiStatus_=status;
            Serial0.printf("[BTS WiFi] Station status=%d\n",status);
        }
        if(status!=WL_CONNECTED) {
            if(millis()-started_>=BtsConfig::ConnectMs) {
                if(status==WL_NO_SSID_AVAIL) fail("AP unavailable - check SSID");
                else if(status==WL_CONNECT_FAILED) fail("Wi-Fi auth/connect failed");
                else fail("Wi-Fi join/IP timeout - see serial");
            }
            return;
        }
        Serial0.printf("[BTS WiFi] IP=%s gateway=%s RSSI=%ld\n",
            WiFi.localIP().toString().c_str(),WiFi.gatewayIP().toString().c_str(),long(WiFi.RSSI()));
        started_=millis(); // separate WebSocket handshake deadline
        const char* path=legacyPath_?BtsConfig::LegacyPath:BtsConfig::Path;
        Serial0.printf("[BTS WiFi] WebSocket endpoint %s\n",path);
        socket_.begin(BtsConfig::Host,BtsConfig::Port,path);
        socket_.setAuthorization("toolbox",BtsConfig::Password);
        socket_.setReconnectInterval(1000);
        socket_.onEvent([this](WStype_t t,uint8_t* p,size_t n) {
            if(!active_ || failed_) return;
            if(t==WStype_CONNECTED) {
                connected_=true;
                if(handler_) handler_(Event::Connected,nullptr,0);
            } else if(t==WStype_DISCONNECTED) {
                // A server may complete the HTTP upgrade then reject the path.
                // Try the legacy endpoint on the next connection attempt.
                if(connected_) { tryOtherEndpoint(); fail("WebSocket disconnected"); }
            } else if(t==WStype_TEXT) {
                receivedText_=true;
                if(handler_) handler_(Event::Text,p,n);
            } else if(t!=WStype_PING && t!=WStype_PONG) fail("Invalid WebSocket message");
        });
        socketStarted_=true;
    }
    if(WiFi.status()!=WL_CONNECTED) { fail("Wi-Fi disconnected"); return; }
    socket_.loop();
    if(!failed_ && !connected_ && millis()-started_>=BtsConfig::ConnectMs) { tryOtherEndpoint(); fail("WebSocket connection timed out"); }
}
bool WifiWebSocketTransport::send(const char* text) {
    return active_ && !failed_ && connected_ && socket_.sendTXT(text);
}
void WifiWebSocketTransport::stop() {
    const bool wasActive=active_;
    // A handshake with no initial status also merits trying the other path.
    if(connected_ && !receivedText_) tryOtherEndpoint();
    active_=false; failed_=false; connected_=false; scanning_=false;
    if(eventRegistered_) { WiFi.removeEvent(wifiEventId_); eventRegistered_=false; }
    if(socketStarted_) socket_.disconnect();
    socketStarted_=false;
    if(wasActive) { WiFi.disconnect(false,false); WiFi.mode(WIFI_OFF); WiFi.scanDelete(); }
}

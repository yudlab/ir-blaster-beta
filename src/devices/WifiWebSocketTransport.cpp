#include "WifiWebSocketTransport.h"
#include "devices/Bts7960WifiConfig.h"
#include <WiFi.h>
#include <cstring>
#include <utility>

bool WifiWebSocketTransport::begin(Handler handler) {
    stop(); handler_=std::move(handler); error_="";
    const size_t n=strlen(BtsConfig::Password);
    if(n<12 || n>63 || strcmp(BtsConfig::Password,"REPLACE_WITH_YOUR_PRIVATE_PASSWORD")==0) {
        error_="Set Bts7960WifiLocal.h password"; return false;
    }
    WiFi.persistent(false); WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(false);
    WiFi.begin(BtsConfig::Ssid,BtsConfig::Password);
    started_=millis(); active_=true; failed_=false;
    return true;
}
void WifiWebSocketTransport::fail(const char* reason) {
    if(!active_ || failed_) return;
    error_=reason; failed_=true; connected_=false;
    if(handler_) handler_(Event::Error,nullptr,0);
}
void WifiWebSocketTransport::loop() {
    if(!active_ || failed_) return;
    if(!socketStarted_) {
        if(WiFi.status()!=WL_CONNECTED) {
            if(millis()-started_>=BtsConfig::ConnectMs) fail("Wi-Fi connection timed out");
            return;
        }
        socket_.begin(BtsConfig::Host,BtsConfig::Port,BtsConfig::Path);
        socket_.setAuthorization("toolbox",BtsConfig::Password);
        socket_.setReconnectInterval(1000);
        socket_.onEvent([this](WStype_t t,uint8_t* p,size_t n) {
            if(!active_ || failed_) return;
            if(t==WStype_CONNECTED) {
                connected_=true;
                if(handler_) handler_(Event::Connected,nullptr,0);
            } else if(t==WStype_DISCONNECTED) {
                // Before the first handshake, allow connection retries within
                // the connection deadline. Never auto-reconnect an active link.
                if(connected_) fail("WebSocket disconnected");
            } else if(t==WStype_TEXT) {
                if(handler_) handler_(Event::Text,p,n);
            } else if(t!=WStype_PING && t!=WStype_PONG) fail("Invalid WebSocket message");
        });
        socketStarted_=true;
    }
    if(WiFi.status()!=WL_CONNECTED) { fail("Wi-Fi disconnected"); return; }
    socket_.loop();
    if(!connected_ && millis()-started_>=BtsConfig::ConnectMs) fail("WebSocket connection timed out");
}
bool WifiWebSocketTransport::send(const char* text) {
    return active_ && !failed_ && connected_ && socket_.sendTXT(text);
}
void WifiWebSocketTransport::stop() {
    const bool wasActive=active_;
    active_=false; failed_=false; connected_=false;
    if(socketStarted_) socket_.disconnect();
    socketStarted_=false;
    if(wasActive) { WiFi.disconnect(false,false); WiFi.mode(WIFI_OFF); }
}

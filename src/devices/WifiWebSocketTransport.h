#pragma once
#include "DeviceTransport.h"
#include <NetworkClientSecure.h> // Arduino-ESP32 3.x: explicit bundled dependency for LDF.
#include <WebSocketsClient.h>

class WifiWebSocketTransport final : public DeviceTransport {
public:
    bool begin(Handler handler) override;
    void loop() override;
    bool send(const char* text) override;
    void stop() override;
    const char* error() const override { return error_; }
private:
    WebSocketsClient socket_;
    Handler handler_;
    bool active_=false, socketStarted_=false, connected_=false;
    bool failed_=false, scanning_=false, eventRegistered_=false;
    bool legacyPath_=false, receivedText_=false;
    void tryOtherEndpoint();
    size_t wifiEventId_=0;
    int lastWifiStatus_=-1;
    void join();
    uint32_t started_=0;
    const char* error_="";
    void fail(const char* reason);
};

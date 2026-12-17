#pragma once
#include "DeviceTransport.h"
#include "devices/UartFrame.h"

class UartTransport final : public DeviceTransport {
public:
    bool begin(Handler handler) override;
    void loop() override;
    bool send(const char* text) override;
    void stop() override;
    const char* error() const override { return error_; }
private:
    Handler handler_;
    UartFrame::Reader reader_;
    bool open_=false;
    const char* error_="UART disconnected";
};

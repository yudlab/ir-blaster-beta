#pragma once
#include <Arduino.h>
#include <functional>

// Device protocols depend only on text messages, not the physical transport.
// UART implements this interface; application state remains transport-independent.
class DeviceTransport {
public:
    enum class Event { Connected, Disconnected, Text, Error };
    using Handler=std::function<void(Event,const uint8_t*,size_t)>;
    virtual ~DeviceTransport()=default;
    virtual bool begin(Handler handler)=0;
    virtual void loop()=0;
    virtual bool send(const char* text)=0;
    virtual void stop()=0;
    virtual const char* error() const=0;
};

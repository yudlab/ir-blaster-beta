#pragma once
#include "DeviceTransport.h"
#include "devices/BtsWire.h"

class Bts7960Device {
public:
    enum class State { Off, Connecting, Ready, Arming, Running, Disarming, Fault };
    explicit Bts7960Device(DeviceTransport& transport):transport_(transport){}
    bool begin();
    void update(bool inputValid,int livePot,int desiredPot,uint8_t minimum,bool legacy=false);
    bool arm(bool inputValid,int pot);
    void disarm(const char* reason="Stopped - connected");
    int lastSentPot() const { return lastPot_; }
    bool busy() const { return state_==State::Arming || state_==State::Running || state_==State::Disarming; }
    void stop(const char* reason="Stopped; reconnect to arm");
    State state() const { return state_; }
    const BtsWire::Status& status() const { return status_; }
    const String& message() const { return message_; }
private:
    DeviceTransport& transport_;
    State state_=State::Off;
    BtsWire::Status status_{};
    String message_,disarmReason_;
    bool pending_=false, closePending_=false;
    char lastAction_=0;
    uint32_t sentAt_=0, lastAck_=0, connectedAt_=0;
    bool linkUp_=false;
    int lastPot_=-1;
    uint32_t lastDutyAt_=0;
    void event(DeviceTransport::Event event,const uint8_t* p,size_t n);
    bool send(char action,unsigned value);
    void fault(const char* reason);
};

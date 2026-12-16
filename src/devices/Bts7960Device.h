#pragma once
#include "DeviceTransport.h"
#include "devices/BtsWire.h"

class Bts7960Device {
public:
    enum class State { Off, Connecting, Ready, Starting, Active, Fault };
    explicit Bts7960Device(DeviceTransport& transport):transport_(transport){}
    bool begin();
    void update(bool inputValid,bool allowStart,int pot,uint8_t minimum,bool legacy,unsigned compensation,unsigned maximum=100,bool rawDuty=false,unsigned pwmHz=BtsWire::DefaultPwmHz);
    bool queueButton(unsigned command);
    void requestStopAll();
    void finishStopAll() { stopAllRequested_=stopAllAcked_=false; readyAt_=millis(); }
    void recover(const char* reason) { fault(reason); }
    bool stopAllAcknowledged() const { return stopAllAcked_; }
    bool buttonPending() const { return queuedButton_>=0 || (pending_ && lastAction_=='B'); }
    int lastSentPot() const { return lastPot_; }
    uint32_t buttonAckSerial() const { return buttonAckSerial_; }
    unsigned buttonAckCommand() const { return sentButton_; }
    bool buttonAckAccepted() const { return buttonAckAccepted_; }
    void cancelQueuedButton() { queuedButton_=-1; }
    bool zeroConfirmed() const { return state_==State::Active && lastPot_==0 &&
        status_.armed && !status_.target && !status_.actual; }
    bool frequencyConfirmed(unsigned requested) const {
        return status_.nonce && status_.pwmHz==requested && !(pending_ && lastAction_=='F');
    }
    bool frequencySupported() const { return status_.nonce && status_.pwmHz!=0; }
    bool frequencyReady(unsigned requested) const {
        return status_.nonce && (!frequencySupported() || frequencyConfirmed(requested));
    }
    bool compensationConfirmed(unsigned requested) const {
        return status_.nonce && appliedComp_==requested && !(pending_ && lastAction_=='C');
    }
    bool idle() const { return state_==State::Off || state_==State::Fault ||
        state_==State::Ready || zeroConfirmed(); }
    void stop(const char* reason="Disconnected");
    State state() const { return state_; }
    const BtsWire::Status& status() const { return status_; }
    const String& message() const { return message_; }
private:
    DeviceTransport& transport_;
    State state_=State::Off;
    BtsWire::Status status_{};
    String message_;
    bool pending_=false, closePending_=false, zeroPending_=false, linkUp_=false;
    bool stopAllRequested_=false, stopAllAcked_=false;
    char lastAction_=0;
    uint32_t retryAt_=0;
    uint32_t sentAt_=0,lastAck_=0,connectedAt_=0,readyAt_=0,lastDutyAt_=0;
    int lastPot_=-1, queuedButton_=-1;
    uint32_t queuedButtonAt_=0, buttonAckSerial_=0;
    unsigned sentButton_=0;
    bool buttonAckAccepted_=false;
    unsigned appliedComp_=UINT32_MAX,sentComp_=0,sentPwmHz_=0;
    void event(DeviceTransport::Event event,const uint8_t* p,size_t n);
    bool send(char action,unsigned value);
    void fault(const char* reason);
};

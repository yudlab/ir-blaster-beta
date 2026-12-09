#include "Bts7960Device.h"
#include "devices/Bts7960WifiConfig.h"

bool Bts7960Device::begin() {
    stop(); closePending_=false; status_={};
    state_=State::Connecting; message_="Connecting to motor AP";
    if(!transport_.begin([this](DeviceTransport::Event e,const uint8_t* p,size_t n){event(e,p,n);})) {
        state_=State::Fault; message_=transport_.error(); return false;
    }
    return true;
}
void Bts7960Device::fault(const char* reason) {
    state_=State::Fault; message_=reason; closePending_=true; pending_=false;
}
void Bts7960Device::event(DeviceTransport::Event e,const uint8_t* p,size_t n) {
    if(closePending_ || state_==State::Off || state_==State::Fault) return;
    if(e==DeviceTransport::Event::Connected) {
        linkUp_=true; connectedAt_=millis(); message_="Waiting for motor status"; return;
    }
    if(e==DeviceTransport::Event::Disconnected || e==DeviceTransport::Event::Error) {
        fault(transport_.error()); return;
    }
    BtsWire::Status next{};
    if(e!=DeviceTransport::Event::Text || !BtsWire::parseStatus(p,n,next) ||
       (!pending_ && state_!=State::Connecting) ||
       (status_.nonce && next.nonce==status_.nonce)) { fault("Invalid motor response"); return; }
    const char action=lastAction_;
    pending_=false; status_=next; lastAck_=millis();
    if(!next.ready || (next.armed && !next.interlock)) { fault("Motor/interlock fault"); return; }
    if(next.armed) {
        if((state_!=State::Arming && state_!=State::Running) ||
           (action!='A' && action!='D')) { fault("Unexpected armed state"); return; }
        state_=State::Running; message_="Armed - switch OFF to stop";
    } else if(state_==State::Running) { fault("Remote motor disarmed"); }
    else {
        const bool rejected=state_==State::Arming;
        state_=State::Ready;
        message_=rejected?"Arm refused; check interlock":"Connected - disarmed";
    }
}
bool Bts7960Device::send(char action,unsigned value) {
    if(pending_ || !status_.nonce) return false;
    BtsWire::Command c{status_.nonce,action,value};
    char text[96]; BtsWire::formatCommand(text,c);
    pending_=true; lastAction_=action; sentAt_=millis();
    if(!transport_.send(text)) { fault("Command send failed"); return false; }
    return true;
}
bool Bts7960Device::arm(bool reverse,bool inputValid,bool switchOn,int pot) {
    if(state_!=State::Ready) return false;
    if(!inputValid || !switchOn || pot<0 || pot>BtsConfig::ZeroDeadband) {
        message_="Switch ON and set pot to 0"; return false;
    }
    if(!status_.ready || !status_.interlock) { message_="Motor interlock open"; return false; }
    if(pending_) { message_="Waiting for status; select again"; return false; }
    state_=State::Arming; message_="Arming at zero";
    return send('A',reverse?1:0);
}
void Bts7960Device::stop(const char* reason) {
    // STOP is accepted even if the previous command is still in flight.
    if(linkUp_) transport_.send("BTS1 0 S 0");
    transport_.stop(); state_=State::Off; pending_=false; closePending_=false;
    linkUp_=false; status_={}; lastAction_=0; message_=reason;
}
void Bts7960Device::update(bool inputValid,bool switchOn,int pot) {
    if(state_==State::Off || (state_==State::Fault && !closePending_)) return;
    if((state_==State::Running || state_==State::Arming) &&
        (!inputValid || !switchOn || pot<0 || pot>100)) {
        stop("Pot switch OFF / input unavailable"); return;
    }
    transport_.loop();
    const uint32_t now=millis();
    if(!closePending_ && ((pending_ && now-sentAt_>=BtsConfig::AckMs) ||
        (state_==State::Connecting && linkUp_ && now-connectedAt_>=BtsConfig::AckMs)))
        fault("Motor response timed out");
    if(closePending_) {
        if(linkUp_) transport_.send("BTS1 0 S 0");
        transport_.stop(); linkUp_=false; closePending_=false; status_={}; return;
    }
    if(pending_ || !status_.nonce || now-lastAck_<BtsConfig::CommandMs) return;
    if(state_==State::Ready) send('Q',0);
    else if(state_==State::Running) {
        unsigned duty=pot<=BtsConfig::ZeroDeadband?0:(unsigned(pot)*status_.cap+50)/100;
        send('D',duty);
    }
}

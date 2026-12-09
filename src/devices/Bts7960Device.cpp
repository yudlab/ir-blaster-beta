#include "Bts7960Device.h"
#include "devices/Bts7960WifiConfig.h"
#include "devices/MotorScale.h"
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
    Serial0.printf("[BTS] %s\n",reason);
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
    if(!next.ready || next.reverse || (next.armed && !next.interlock)) { fault("Motor/interlock fault"); return; }
    if(state_==State::Disarming) {
        if(action=='Q') {
            if(next.armed) { fault("Disarm refused"); return; }
            state_=State::Ready; lastPot_=-1; message_=disarmReason_;
            Serial0.println("[BTS] Disarmed; connection retained");
        }
        // An outstanding ARM/duty reply may precede the disarm query.
        // Never return to Running or send another duty while stopping.
        return;
    }
    if(next.armed) {
        if((state_!=State::Arming && state_!=State::Running) ||
           (action!='A' && action!='D')) { fault("Unexpected armed state"); return; }
        if(state_==State::Arming) {
            lastPot_=-1; message_="Armed - knob 0% stops";
            Serial0.println("[BTS] ARM acknowledged");
        }
        state_=State::Running;
    } else if(state_==State::Running) { fault("Remote motor disarmed"); }
    else if(state_==State::Arming && action=='Q') {
        // An idle query was in flight when Arm was selected. Keep the
        // explicit request queued; send it after this acknowledgement.
        if(!next.interlock) { state_=State::Ready; message_="Remote interlock OPEN (D7)"; }
    } else if(state_==State::Arming) {
        state_=State::Ready;
        message_=next.interlock?"Arm refused - retry after 1.5s":"Remote interlock OPEN (D7)";
        Serial0.printf("[BTS] %s\n",message_.c_str());
    } else if(state_==State::Connecting) {
        state_=State::Ready;
        message_=next.interlock?"Connected - disarmed":"Remote interlock OPEN (D7)";
    } else if(!next.interlock) message_="Remote interlock OPEN (D7)";
    else if(message_=="Remote interlock OPEN (D7)") message_="Interlock closed - disarmed";
}
bool Bts7960Device::send(char action,unsigned value) {
    if(pending_ || !status_.nonce) return false;
    BtsWire::Command c{status_.nonce,action,value};
    char text[96]; BtsWire::formatCommand(text,c);
    pending_=true; lastAction_=action; sentAt_=millis();
    if(!transport_.send(text)) { fault("Command send failed"); return false; }
    return true;
}
bool Bts7960Device::arm(bool inputValid,int pot) {
    if(state_!=State::Ready) return false;
    if(!inputValid) { message_="Pot input unavailable"; return false; }
    if(pot<=0 || pot>BtsConfig::ArmKnobLimit) { message_="Set knob to 1-30% to arm"; return false; }
    if(!status_.ready || !status_.interlock) { message_="Remote interlock OPEN (D7)"; return false; }
    state_=State::Arming; message_="Arm requested - waiting for ACK";
    Serial0.printf("[BTS] Arm requested, pot=%d%% pending=%d cap=%u\n",pot,int(pending_),status_.cap);
    // Queue even if an idle poll is awaiting its response.
    return true;
}
void Bts7960Device::disarm(const char* reason) {
    if(state_!=State::Arming && state_!=State::Running) return;
    disarmReason_=reason; message_="Disarming - keep Wi-Fi";
    // If only an idle poll is pending, its response already proves the
    // motor is disarmed. Otherwise wait for the outstanding reply then Q.
    state_=State::Disarming;
    if(!pending_ && status_.nonce) send('Q',0);
}
void Bts7960Device::stop(const char* reason) {
    if(linkUp_) transport_.send("BTS1 0 S 0");
    transport_.stop(); state_=State::Off; pending_=false; closePending_=false;
    linkUp_=false; status_={}; lastAction_=0; lastPot_=-1; message_=reason;
}
void Bts7960Device::update(bool inputValid,int livePot,int pot,uint8_t minimum,bool legacy) {
    if(state_==State::Off || (state_==State::Fault && !closePending_)) return;
    if(state_==State::Arming || state_==State::Running) {
        if(!inputValid || livePot<0 || livePot>100 || pot<0 || pot>100)
            disarm("Input unavailable - disarmed");
        else if(livePot==0 || pot==0) disarm("Knob 0% - disarmed");
        else if(state_==State::Arming && livePot>BtsConfig::ArmKnobLimit)
            disarm("Knob above arm range - disarmed");
    }
    // Check the deadline before accepting a potentially late reply.
    const uint32_t before=millis();
    if(pending_ && before-sentAt_>=BtsConfig::AckMs) fault("Motor response timed out");
    if(!closePending_) transport_.loop();
    const uint32_t now=millis();
    if(!closePending_ && ((pending_ && now-sentAt_>=BtsConfig::AckMs) ||
        (state_==State::Connecting && linkUp_ && now-connectedAt_>=BtsConfig::AckMs)))
        fault("Motor response timed out");
    if(closePending_) {
        if(linkUp_) transport_.send("BTS1 0 S 0");
        transport_.stop(); linkUp_=false; closePending_=false; status_={}; lastPot_=-1; return;
    }
    if(pending_ || !status_.nonce) return;
    if(state_==State::Disarming) { send('Q',0); return; }
    if(state_==State::Arming) { send('A',0); return; }
    if(state_==State::Ready && now-lastAck_>=BtsConfig::CommandMs) send('Q',0);
    else if(state_==State::Running &&
        (lastPot_<0 || (pot!=lastPot_ && now-lastDutyAt_>=BtsConfig::ChangeMs) ||
         now-lastAck_>=BtsConfig::CommandMs)) {
        if(send('D',MotorScale::duty(unsigned(pot),minimum,status_.cap,legacy))) { lastPot_=pot; lastDutyAt_=now; }
    }
}

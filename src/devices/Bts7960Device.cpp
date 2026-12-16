#include "Bts7960Device.h"
#include "devices/Bts7960WifiConfig.h"
#include "devices/MotorScale.h"

bool Bts7960Device::begin() {
    stop(); state_=State::Connecting; message_="Connecting to motor AP";
    if(!transport_.begin([this](DeviceTransport::Event e,const uint8_t* p,size_t n){event(e,p,n);})) {
        fault(transport_.error()); return false;
    }
    return true;
}
void Bts7960Device::fault(const char* reason) {
    state_=State::Fault; message_=reason; closePending_=true; pending_=false; queuedButton_=-1;
    retryAt_=millis();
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
       (pending_ && millis()-sentAt_>=BtsConfig::AckMs) ||
       (status_.nonce && next.nonce==status_.nonce)) { fault("Invalid/late motor response"); return; }
    const char action=lastAction_;
    pending_=false; status_=next; lastAck_=millis();
    if(next.extended) appliedComp_=next.compensation;
    // Shutdown must be possible even with an invalid pot/interlock or a disarmed motor.
    // Drain any older in-flight reply, then send X before any further duty commands.
    if(stopAllRequested_) {
        if(action=='X' || stopAllAcked_) {
            if(next.armed || next.target || next.actual) { fault("Stop all motor ACK invalid"); return; }
            stopAllAcked_=true; state_=State::Ready;
        } else if(state_==State::Connecting) state_=State::Ready;
        return;
    }
    if(!next.ready || next.reverse || (!next.interlock && (next.armed || next.target || next.actual))) { fault("Motor/interlock fault - reconnect"); return; }
    if(state_==State::Connecting) {
        if(next.armed) { fault("Unexpected active motor"); return; }
        state_=State::Ready; readyAt_=lastAck_;
        message_=!next.interlock?"Connected - interlock open":next.pwmHz?"Connected - stopped":"Connected - legacy PWM fixed";
    } else if(action=='F') {
        if(next.target || next.actual || next.armed!=(state_==State::Active) || next.pwmHz!=sentPwmHz_) {
            fault("PWM frequency ACK invalid"); return;
        }
        message_="PWM frequency applied";
    } else if(action=='C') {
        if(next.target || next.actual || next.armed!=(state_==State::Active)) { fault("Compensation ACK invalid"); return; }
        if(!next.extended) { fault("Missing compensation status"); return; }
        if(next.compensation!=sentComp_) {
            if(next.compensation!=sentComp_/100*100 || sentComp_%100<=next.boostLimit) {
                fault("Compensation ACK mismatch"); return;
            }
            message_="Boost unavailable - disabled";
            Serial0.println("[BTS] Receiver reports boost disabled");
        }
    } else if(action=='B') {
        if(!next.dev5 || next.armed!=(state_==State::Active) || !next.buttonResult) { fault("Invalid auxiliary ACK"); return; }
        ++buttonAckSerial_; buttonAckAccepted_=next.buttonResult==1;
    } else if(state_==State::Starting && action=='A') {
        if(!next.armed) { state_=State::Ready; readyAt_=lastAck_; message_="Connected - control not ready"; return; }
        state_=State::Active; lastPot_=-1; message_="Control ready";
    } else if(state_==State::Active) {
        if(action=='D' && !next.armed && lastPot_==0 && !next.target && !next.actual) {
            state_=State::Ready; readyAt_=lastAck_; lastPot_=-1; zeroPending_=false;
            message_="Motor disarmed; link retained"; return;
        }
        if(!next.armed || action!='D') { fault("Remote control lost - reconnect"); return; }
    } else if(next.armed || action!='Q') fault("Unexpected motor state");
    else if(state_==State::Ready) message_=!next.interlock?"Connected - interlock open":next.pwmHz?"Connected - stopped":"Connected - legacy PWM fixed";
}
bool Bts7960Device::send(char action,unsigned value) {
    if(pending_ || !status_.nonce) return false;
    if(action=='B') sentButton_=value;
    BtsWire::Command c{status_.nonce,action,value};
    char text[96]; BtsWire::formatCommand(text,c);
    pending_=true; lastAction_=action; sentAt_=millis();
    if(!transport_.send(text)) { fault("Command send failed"); return false; }
    return true;
}
void Bts7960Device::requestStopAll() {
    queuedButton_=-1; stopAllRequested_=true; stopAllAcked_=false;
}
bool Bts7960Device::queueButton(unsigned command) {
    if(stopAllRequested_ || command>5 || command%3==2 || (state_!=State::Active && state_!=State::Ready) || !status_.dev5Power || !status_.buttonsReady ||
       status_.buttonsBusy || buttonPending()) return false;
    queuedButton_=int(command); queuedButtonAt_=millis(); return true;
}
void Bts7960Device::stop(const char* reason) {
    queuedButton_=-1; stopAllRequested_=stopAllAcked_=false;
    if(linkUp_) transport_.send("BTS1 0 S 0");
    transport_.stop(); state_=State::Off; pending_=closePending_=zeroPending_=linkUp_=false;
    status_={}; lastAction_=0; lastPot_=-1; appliedComp_=UINT32_MAX; message_=reason;
}
void Bts7960Device::update(bool inputValid,bool allowStart,int pot,uint8_t minimum,bool legacy,unsigned comp,unsigned maximum,bool rawDuty,unsigned pwmHz) {
    if(state_==State::Off) return;
    if(state_==State::Fault && !closePending_) {
        if(millis()-retryAt_>=BtsConfig::ReconnectMs) begin();
        return; // never send duty from the failed session
    }
    if(!stopAllRequested_ && (state_==State::Starting || state_==State::Active) &&
        (!inputValid || pot<0 || pot>100)) {
        if(status_.target || status_.actual || lastPot_>0) fault("Pot input unavailable - reconnect");
        else pot=0;
    }
    if(!allowStart) pot=0;
    if(state_==State::Active && pot==0 && lastPot_!=0) zeroPending_=true;
    if(pending_ && millis()-sentAt_>=BtsConfig::AckMs) fault("Motor response timed out");
    if(!closePending_) transport_.loop();
    const uint32_t now=millis();
    if(!closePending_ && ((pending_ && now-sentAt_>=BtsConfig::AckMs) ||
       (state_==State::Connecting && linkUp_ && now-connectedAt_>=BtsConfig::AckMs))) fault("Motor response timed out");
    if(closePending_) {
        if(linkUp_) transport_.send("BTS1 0 S 0");
        transport_.stop(); linkUp_=false; closePending_=false; status_={}; lastPot_=-1; zeroPending_=false; return;
    }
    // A queued physical button press must not fire much later after duty traffic.
    if(queuedButton_>=0 && now-queuedButtonAt_>=600) queuedButton_=-1;
    if(pending_ || !status_.nonce) return;
    if(stopAllRequested_) {
        if(!stopAllAcked_) send('X',0);
        else if(now-lastAck_>=BtsConfig::CommandMs) send('Q',0);
        return;
    }
    // Legacy servers expose no verified current-sense capability. Do not send
    // C to them; their new-session default is uncompensated control.
    if(!status_.extended) appliedComp_=comp=5000;
    else if(comp%100>status_.boostLimit) comp=comp/100*100;
    if(!BtsWire::validPwmHz(pwmHz)) { fault("Invalid PWM frequency"); return; }
    if(state_==State::Ready) {
        if(frequencySupported() && !frequencyConfirmed(pwmHz)) { sentPwmHz_=pwmHz; send('F',pwmHz); }
        else if(queuedButton_>=0) {
            const unsigned command=unsigned(queuedButton_); queuedButton_=-1;
            if(status_.dev5Power && status_.buttonsReady && !status_.buttonsBusy) send('B',command);
        } else if(appliedComp_!=comp) { sentComp_=comp; send('C',comp); }
        else if(inputValid && allowStart && status_.interlock && now-readyAt_>=BtsConfig::SessionStartMs) {
            state_=State::Starting; message_="Starting control session"; send('A',0);
        } else if(now-lastAck_>=BtsConfig::CommandMs) send('Q',0);
        return;
    }
    if(state_!=State::Active) return;
    if(frequencySupported() && !frequencyConfirmed(pwmHz)) {
        if(zeroConfirmed()) { sentPwmHz_=pwmHz; send('F',pwmHz); return; }
        pot=0;
    }
    if(appliedComp_!=comp) {
        if(zeroConfirmed()) { sentComp_=comp; send('C',comp); return; }
        pot=0;
    }
    if(zeroPending_) pot=0;
    if(lastPot_<0 || (pot!=lastPot_ && (pot==0 || now-lastDutyAt_>=BtsConfig::ChangeMs)) ||
       now-lastAck_>=BtsConfig::CommandMs) {
        if(send('D',MotorScale::boundedDuty(rawDuty?unsigned(pot):MotorScale::duty(unsigned(pot),minimum,status_.cap,legacy),maximum,status_.cap,appliedComp_%100))) {
            lastPot_=pot; lastDutyAt_=now; if(pot==0) zeroPending_=false;
        }
    } else if(queuedButton_>=0) {
        const unsigned command=unsigned(queuedButton_); queuedButton_=-1;
        // Duty changes/keepalive have priority. Auxiliary presses cannot renew the motor lease.
        if(status_.dev5Power && status_.buttonsReady && !status_.buttonsBusy) send('B',command);
    }
}

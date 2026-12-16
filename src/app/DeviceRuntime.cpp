#include "app/Application.h"
#include "devices/Bts7960WifiConfig.h"
#include "devices/MotorScale.h"

namespace {
using State=Bts7960Device::State;
using Mode=MotorProfile::Mode;
}

// Persistent service dispatcher. Add each future device service here without
// coupling its lifetime to the visible page or another device's state.
void Application::updateDevices() {
    if(_stopAllPending) { updateStopAllTasks(); return; }
    updateMotorDevice();
    updateControllerMenu();
    if(_screen==Screen::DEVICE_DEV5 || _screen==Screen::DEVICE_DEV5_SUB) updateDev5View();
}

void Application::updateMotorDevice() {
    // The service runs independently of the visible page; a device may be active
    // while the user controls another device. Only paint the currently visible view.
    if(_motorDevice.state()==State::Off && !_motorSavePending) return;
    uint32_t now=millis(); _pot.update(now);
    const bool valid=motorInputsValid();
    const int knob=_pot.percentage();
    const auto old=_motorDevice.state();
    // A fault may originate in a menu helper between service ticks. Clear all
    // motion intent before the reconnect state machine gets another turn.
    if(old==State::Fault) {
        _motorRunning=false; _motorCompEnabled=false;
        if(_motorProfile.mode()!=Mode::Idle) _motorProfile.cancel();
        _motorSavePending=false;
    }
    const auto mode=_motorProfile.mode();
    const bool manual=_screen==Screen::DEVICE_BTS7960;
    const bool motorView=isMotorScreen();
    const bool playing=mode==Mode::Playing;
    if(playing) {
        if(!valid || old!=State::Active) { returnMotorPage("Replay stopped"); return; }
        const bool combined=_motorProfile.combined();
        const auto step=combined?_motorProfile.advanceSession(now,_motorDevice):_motorProfile.advance(now,_motorDevice.lastSentPot());
        if(step!=MotorProfile::Step::Continue) {
            const String note=step==MotorProfile::Step::Finished?"Replay finished; stopped":_motorProfile.error();
            if(step==MotorProfile::Step::Error) signalTrackballError();
            if(combined) finishCombinedReplay(note); else returnMotorPage(note); return;
        }
    }
    const int desired=_motorSavePending?0:playing?_motorProfile.value():valid?
        int(MotorScale::manualLevel(_motorRunning,unsigned(knob),_motorMinimum,_motorMaximum)):0;
    _motorDevice.update(valid,true,desired,
        playing?_motorProfile.minimum():0,playing && _motorProfile.legacy(),motorComp(),_motorMaximum,playing && _motorProfile.combined(),_motorPwmHz);
    now=millis(); const auto state=_motorDevice.state();
    const auto& status=_motorDevice.status();
    if(old==State::Active && state==State::Ready) {
        _motorRunning=false; _motorCompEnabled=false;
        _motorProfile.cancel(); _motorSavePending=false;
        _motorNote="Motor disarmed; connection retained";
        if(motorView && !manual) { _screen=Screen::DEVICE_BTS7960; _selectedItem=0; }
        if(isDeviceScreen()) render();
        return;
    }
    if(_motorCompEnabled && (state==State::Fault || state==State::Off ||
       (status.nonce && motorComp()==5000))) {
        _motorCompEnabled=false;
        _motorRunning=false;
        _motorNote="Compensation disabled";
    }
    if(_motorNote=="Applying PWM frequency" && _motorDevice.frequencyConfirmed(_motorPwmHz)) {
        _motorNote=String("PWM applied: ")+String(_motorPwmHz)+" Hz";
        if(manual) drawMotorStatus();
    }
    if(_motorNote=="Stop requested" && _motorDevice.zeroConfirmed()) _motorNote="Motor stopped";
    if(_screen==Screen::DEVICE_COMP && _motorNote=="Applying compensation" &&
       _motorDevice.compensationConfirmed(motorComp())) {
        _motorNote="Compensation ON"; render(); return;
    }
    if(_motorSavePending) {
        if(_motorProfile.combined()) {
            // Freeze PWM at the stop timestamp but account for an already
            // transmitted auxiliary press, then wait for its completion.
            if(state!=State::Active || !_motorProfile.sampleSession(_motorSaveAt,_motorDevice,true)) {
                _motorNote=state!=State::Active?String("Session save aborted: control lost"):_motorProfile.error();
                _motorProfile.cancel(); _motorSavePending=false;
                _motorDevice.recover("Session save failed"); signalTrackballError(); render(); return;
            }
            if(!_motorProfile.sessionSettled() || _motorDevice.buttonPending() || status.buttonsBusy) return;
        }
        if(_motorDevice.zeroConfirmed() || state==State::Off || state==State::Fault) completeMotorRecording();
        else if(manual || _screen==Screen::DEVICE_PLAY) drawMotorStatus();
        return;
    }
    if(state==State::Fault && old!=state) {
        if(playing && _motorProfile.combined()) { signalTrackballError(); finishCombinedReplay("Replay connection fault"); return; }
        _motorRunning=false; _motorCompEnabled=false; signalTrackballError(); _motorNote=_motorDevice.message();
        if(playing || mode==Mode::Recording) _motorProfile.cancel();
        if(motorView && !manual) { _motorProfile.cancel(); _screen=Screen::DEVICE_BTS7960; _selectedItem=0; }
        if(isDeviceScreen()) render(); return;
    }
    if(playing && state!=State::Active) { returnMotorPage("Replay stopped: control lost"); return; }
    if(mode==Mode::Recording) {
        if(state!=State::Active || _motorDevice.lastSentPot()<0) {
            _motorProfile.cancel(); _motorNote="Recording aborted: control lost"; signalTrackballError(); if(isDeviceScreen()) render();
        } else if(!(_motorProfile.combined()?_motorProfile.sampleSession(now,_motorDevice):_motorProfile.sample(now,uint8_t(_motorDevice.lastSentPot())))) {
            const String note=_motorProfile.error(); _motorDevice.recover("SD write failed"); _motorRunning=false;
            _motorNote=note; signalTrackballError(); if(isDeviceScreen()) render();
        } else if(_motorProfile.elapsed(now)>=BtsConfig::MaxProfileMs) { finishMotorRecording(now); return; }
    }
    if(old!=state && (state==State::Connecting || state==State::Active)) _motorNote="";
    if(old!=state && isControllerMenu()) render();
    if(manual || _screen==Screen::DEVICE_PLAY) drawMotorStatus();
}

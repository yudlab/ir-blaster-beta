#include "app/Application.h"

namespace {
using State=Bts7960Device::State;
using Mode=MotorProfile::Mode;
constexpr uint32_t StopAllTimeoutMs=4000;
}
void Application::startStopAllTasks() {
    if(_stopAllPending) return;
    _stopAllPending=true; _stopAllAt=millis();
    _motorRunning=false; _motorCompEnabled=false;
    if(_motorProfile.mode()==Mode::Recording) {
        if(!_motorSavePending) _motorSaveAt=_stopAllAt;
        _motorSavePending=true;
    } else { _motorProfile.cancel(); _motorSavePending=false; }
    if(_motorDevice.state()==State::Off) ensureMotorConnection();
    else if(_motorDevice.state()==State::Fault) _motorDevice.begin();
    _motorDevice.requestStopAll();
    _stopAllNote="Requesting motor stop";
    _selectedItem=0; render();
}
void Application::updateStopAllTasks() {
    _motorDevice.update(true,false,0,0,false,5000,_motorMaximum);
    const auto& s=_motorDevice.status();
    const bool finished=_motorDevice.stopAllAcknowledged() && !s.armed && !s.target && !s.actual;
    const bool failed=_motorDevice.state()==State::Fault || _motorDevice.state()==State::Off ||
        millis()-_stopAllAt>=StopAllTimeoutMs;
    if(!finished && !failed) return;
    if(finished) _motorDevice.finishStopAll();
    else _motorDevice.recover("Stop unconfirmed; reconnecting");
    const bool saving=_motorSavePending;
    bool saved=true;
    if(saving) {
        saved=_motorProfile.save(_motorSaveAt);
        _motorNote=saved?String("Saved: ")+_motorProfile.path():_motorProfile.error();
    } else _motorNote="Stopped";
    _motorSavePending=false; _stopAllPending=false;
    _stopAllNote=finished?"Motor stopped":"Stop unconfirmed - check motor";
    if(saving) _stopAllNote+=saved?"; REC saved":"; REC save failed";
    if(failed || !saved) signalTrackballError();
    render();
}

#include "app/Application.h"

namespace {
using State=Bts7960Device::State;
using Mode=MotorProfile::Mode;
constexpr uint32_t StopAllTimeoutMs=65000, ShutdownTimeoutMs=20000;
}
void Application::startStopAllTasks() {
    if(_stopAllPending) return;
    _replayShutdownNote="";
    _stopAllPending=true; _stopAllAt=millis(); _stopAllAckAt=0;
    _motorRunning=false; _motorCompEnabled=false;
    // Freeze the recording at the moment Stop All is selected, not at the end
    // of the auxiliary shutdown sequence. Never replay or resume it.
    if(_motorProfile.mode()==Mode::Recording) {
        if(!_motorSavePending) _motorSaveAt=_stopAllAt;
        _motorSavePending=true;
    } else { _motorProfile.cancel(); _motorSavePending=false; }
    if(_motorDevice.state()==State::Off) ensureMotorConnection();
    else if(_motorDevice.state()==State::Fault) _motorDevice.begin();
    _motorDevice.requestStopAll();
    _stopAllNote="Requesting motor / Dev5 stop";
    _selectedItem=0; render();
}
void Application::updateStopAllTasks() {
    // Do not sample the knob, arm or send normal duty while stopping.
    _motorDevice.update(true,false,0,0,false,5000,_motorMaximum);
    const uint32_t now=millis();
    const auto& s=_motorDevice.status();
    const bool ack=_motorDevice.stopAllAcknowledged();
    if(ack && !_stopAllAckAt) _stopAllAckAt=now;
    const bool finished=ack && !s.armed && !s.target && !s.actual && (!s.dev5 || (s.dev5Power && s.buttonsReady && !s.buttonsBusy && !s.level1 && !s.level2));
    const bool failed=_motorDevice.state()==State::Fault || _motorDevice.state()==State::Off ||
        (ack && s.dev5 && (!s.dev5Power || !s.buttonsReady)) ||
        now-_stopAllAt>=StopAllTimeoutMs ||
        (_stopAllAckAt && now-_stopAllAckAt>=ShutdownTimeoutMs);
    if(!finished && !failed) {
        const String note=ack?String("Motor stopped; resetting Dev5 levels"):String("Requesting motor / Dev5 stop");
        if(note!=_stopAllNote) { _stopAllNote=note; render(); }
        return;
    }
    const bool simulated=s.simulated;
    const bool motorOnly=!s.dev5;
    // Stop tasks without dropping a healthy connection. A failed shutdown
    // inhibits movement and retries the link; never resume old commands.
    if(finished) _motorDevice.finishStopAll();
    else _motorDevice.recover("Stop all unconfirmed; reconnecting");
    const bool saving=_motorSavePending;
    bool saved=true;
    if(saving) {
        saved=_motorProfile.save(_motorSaveAt);
        _motorNote=saved?String("Saved: ")+_motorProfile.path():_motorProfile.error();
    } else _motorNote="Stopped";
    _motorSavePending=false; _stopAllPending=false;
    _stopAllNote=finished?(motorOnly?"Motor stopped":simulated?"Stopped (Dev5 SIM)":"Motor stopped; Dev5 zero, not OFF"):
        "Stop unconfirmed - check devices";
    if(saving) _stopAllNote+=saved?"; REC saved":"; REC save failed";
    if(_replayShutdownNote.length()) {
        _stopAllNote=_replayShutdownNote+String(finished?"; motor stopped / Dev5 zero":"; stop unconfirmed");
        _replayShutdownNote="";
    }
    if(failed || !saved) signalTrackballError();
    render();
}

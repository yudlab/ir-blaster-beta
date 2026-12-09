#include "app/Application.h"

bool Application::isDeviceScreen() const {
    return _screen==Screen::DEVICES_MENU || _screen==Screen::DEVICE_BTS7960;
}
bool Application::motorInputsValid() const { return _pot.valid() && _trackball.inputsReady(); }
bool Application::motorSwitchOn() const { return _trackball.inputsReady() && !_trackball.potSwitchHigh(); }
void Application::stopDevices() { _motorDevice.stop(); }
void Application::selectDevice() {
    using State=Bts7960Device::State;
    if(_screen==Screen::DEVICES_MENU) {
        _wifi.stop(); // shared Wi-Fi radio: Explorer and Devices are exclusive
        _motorReverse=false; _motorDevice.begin();
        _screen=Screen::DEVICE_BTS7960; _selectedItem=0; render(); return;
    }
    if(_screen!=Screen::DEVICE_BTS7960) return;
    auto state=_motorDevice.state();
    if(_selectedItem==0) {
        if(state==State::Running || state==State::Arming) _motorDevice.stop();
        else if(!_motorDevice.arm(_motorReverse,motorInputsValid(),motorSwitchOn(),_pot.percentage()))
            signalTrackballError();
    } else if(_selectedItem==1) {
        if(state==State::Running || state==State::Arming) signalTrackballError();
        else _motorReverse=!_motorReverse;
    } else if(_selectedItem==2) {
        _motorDevice.stop(); _motorDevice.begin();
    }
    render();
}
void Application::backDevice() {
    if(_screen==Screen::DEVICES_MENU) { returnHome(); return; }
    stopDevices(); _screen=Screen::DEVICES_MENU; _selectedItem=0; render();
}
void Application::updateDevices() {
    if(_screen!=Screen::DEVICE_BTS7960) return;
    _pot.update(millis());
    const auto old=_motorDevice.state();
    _motorDevice.update(motorInputsValid(),motorSwitchOn(),_pot.percentage());
    if(old!=_motorDevice.state() && _motorDevice.state()==Bts7960Device::State::Fault) signalTrackballError();
    drawMotorStatus();
}
void Application::renderDevice() {
    if(_screen==Screen::DEVICES_MENU) {
        _display.drawList("DEVICES",{"BTS7960[WiFi]"},_selectedItem,"External devices"); return;
    }
    _display.drawList("BTS7960[WiFi]",{"Arm / STOP",_motorReverse?"Direction: Reverse":"Direction: Forward","Connect / reconnect"},
        _selectedItem,"");
    _motorLastStatus=""; _motorLastDetail=""; drawMotorStatus();
}
void Application::drawMotorStatus() {
    using State=Bts7960Device::State;
    const auto state=_motorDevice.state();
    const auto& st=_motorDevice.status();
    const String pot=motorInputsValid()?String(_pot.percentage())+"%":"--";
    const String first=String("Pot ")+pot+(motorSwitchOn()?" ON":" OFF")+
        "  PWM "+String(st.actual)+"/"+String(st.target)+"  Max "+String(st.cap)+"%";
    const String second=_motorDevice.message();
    if(first==_motorLastStatus && second==_motorLastDetail) return;
    _motorLastStatus=first; _motorLastDetail=second;
    _display.drawDeviceStatus(first,second);
}

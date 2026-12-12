#include "app/Application.h"
namespace {
String unitStatus(bool powered,unsigned mode,unsigned level) {
    if(!powered) return "OFF";
    return String("M")+String(mode)+"/8 L"+String(level)+"/19";
}
bool known(const BtsWire::Status& st) { return st.dev5Power && st.buttonsReady; }
String hint(const Bts7960Device& motor) {
    const auto& st=motor.status();
    if(motor.state()==Bts7960Device::State::Fault) return "Reconnect via BTS7960";
    if(!st.nonce) return "Connecting to controller...";
    if(!st.dev5) return "Dev5 not advertised by receiver";
    if(!st.dev5Power) return "Receiver needs Dev5 power update";
    if(!st.buttonsReady) return "SX1509 offline - check wiring";
    const String prefix=st.simulated?"SIM: ":"";
    if(motor.state()!=Bts7960Device::State::Active) return prefix+"Waiting for control session";
    if(motor.buttonPending() || st.buttonsBusy) return prefix+"Button pulse / release gap";
    if(st.buttonResult==2) return prefix+"Press refused - try again";
    return st.simulated?"SIM: no physical output":"Estimated state; no feedback";
}
String key(const Bts7960Device& motor) {
    const auto& s=motor.status();
    return (known(s)?unitStatus(s.power1,s.mode1,s.level1):String("--"))+"|"+
        (known(s)?unitStatus(s.power2,s.mode2,s.level2):String("--"))+"|"+hint(motor);
}
}
void Application::renderDev5() {
    const auto& st=_motorDevice.status();
    const String message=_motorProfile.mode()==MotorProfile::Mode::Playing?String("Replay: manual buttons locked"):
        _motorSavePending?String("Saving: buttons locked"):hint(_motorDevice);
    const String first=known(st)?unitStatus(st.power1,st.mode1,st.level1):String("--");
    const String second=known(st)?unitStatus(st.power2,st.mode2,st.level2):String("--");
    _dev5LastView=key(_motorDevice)+String(unsigned(_motorProfile.mode()))+String(_motorSavePending?1:0);
    if(_screen==Screen::DEVICE_DEV5) {
        _display.drawList(st.simulated?"Dev5+4444 [SIM]":"Dev5+4444",{String("Sub-device 1: ")+first,String("Sub-device 2: ")+second},
            _selectedItem,message); return;
    }
    const unsigned mode=_dev5Unit?st.mode2:st.mode1, level=_dev5Unit?st.level2:st.level1;
    const bool powered=_dev5Unit?st.power2:st.power1;
    const String label=String("Dev5+4444 / ")+String(unsigned(_dev5Unit)+1)+(st.simulated?" [SIM]":"");
    String m="Mode: --", plus="Level +: --", minus="Level -: --";
    if(known(st)) {
        if(!powered) { m="Mode: OFF"; plus="Level +: Power ON"; minus="Level -: OFF"; }
        else {
            m=String("Mode: ")+String(mode)+"/8";
            plus=String("Level +: ")+String(level)+"/19";
            minus=level?String("Level -: ")+String(level)+"/19":String("Level -: Power OFF");
        }
    }
    _display.drawList(label,{m,plus,minus},_selectedItem,message);
}
void Application::updateDev5View() {
    if(key(_motorDevice)+String(unsigned(_motorProfile.mode()))+String(_motorSavePending?1:0)!=_dev5LastView) renderDev5();
}

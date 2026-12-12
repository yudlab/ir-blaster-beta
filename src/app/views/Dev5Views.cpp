#include "app/Application.h"
namespace {
String unitStatus(unsigned mode,unsigned level) {
    return String("M")+String(mode)+"/8 L"+String(level)+"/19";
}
String hint(const Bts7960Device& motor) {
    const auto& st=motor.status();
    if(motor.state()==Bts7960Device::State::Fault) return "Reconnect via BTS7960";
    if(!st.nonce || motor.state()!=Bts7960Device::State::Active) return "Connecting to controller...";
    if(!st.dev5) return "Dev5 disabled / update receiver";
    if(!st.buttonsReady) return "Expander offline - check wiring";
    if(motor.buttonPending() || st.buttonsBusy) return "Button pulse in progress";
    if(st.buttonResult==2) return "Press refused - try after gap";
    return "Estimated state; no feedback";
}
}
void Application::renderDev5() {
    const auto& st=_motorDevice.status();
    const String message=hint(_motorDevice);
    const bool known=st.dev5 && st.buttonsReady;
    const String first=known?unitStatus(st.mode1,st.level1):String("--");
    const String second=known?unitStatus(st.mode2,st.level2):String("--");
    _dev5LastView=first+"|"+second+"|"+message;
    if(_screen==Screen::DEVICE_DEV5) {
        _display.drawList("Dev5+4444",{String("Sub-device 1: ")+first,String("Sub-device 2: ")+second},
            _selectedItem,message); return;
    }
    const unsigned mode=_dev5Unit?st.mode2:st.mode1, level=_dev5Unit?st.level2:st.level1;
    const String label=String("Dev5+4444 / ")+String(unsigned(_dev5Unit)+1);
    _display.drawList(label,{known?String("Mode: ")+String(mode)+"/8":String("Mode: --"),
        known?String("Level +: ")+String(level)+"/19":String("Level +: --"),
        known?String("Level -: ")+String(level)+"/19":String("Level -: --")},_selectedItem,message);
}
void Application::updateDev5View() {
    const auto& st=_motorDevice.status();
    const bool known=st.dev5 && st.buttonsReady;
    const String first=known?unitStatus(st.mode1,st.level1):String("--");
    const String second=known?unitStatus(st.mode2,st.level2):String("--");
    if(first+"|"+second+"|"+hint(_motorDevice)!=_dev5LastView) renderDev5();
}

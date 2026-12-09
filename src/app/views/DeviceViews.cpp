#include "app/Application.h"
#include "devices/Bts7960WifiConfig.h"
#include "devices/MotorScale.h"
#include <Preferences.h>

namespace {
constexpr char PROFILE_DIR[]="/BTS7960";
constexpr size_t PROFILE_PAGE=16;
using State=Bts7960Device::State;
using Mode=MotorProfile::Mode;
}
bool Application::isDeviceScreen() const {
    return _screen>=Screen::DEVICES_MENU && _screen<=Screen::DEVICE_SETTINGS;
}
bool Application::motorInputsValid() const { return _pot.valid(); }
void Application::stopDevices() { _motorDevice.stop(); _motorProfile.cancel(); _motorSavePending=false; _motorNote=""; }
int Application::deviceItemCount() const {
    if(_screen==Screen::DEVICE_BTS7960) return 5;
    if(_screen==Screen::DEVICE_SETTINGS) return 100/BtsConfig::MinimumStep+1;
    if(_screen==Screen::DEVICE_PLAY) return 3;
    if(_screen==Screen::DEVICE_PROFILES)
        return int(_motorFiles.size())+(_motorFileOffset?1:0)+(_motorFilesMore?1:0)+1;
    return 1;
}
void Application::loadMotorSettings() {
    Preferences prefs;
    _motorMinimum=BtsConfig::DefaultMinimum;
    if(prefs.begin("bts7960",true)) {
        const uint8_t value=prefs.getUChar("minimum",BtsConfig::DefaultMinimum);
        if(value<=100 && value%BtsConfig::MinimumStep==0) _motorMinimum=value;
        prefs.end();
    }
}
bool Application::saveMotorMinimum(uint8_t value) {
    Preferences prefs;
    if(value>100 || value%BtsConfig::MinimumStep || !prefs.begin("bts7960",false)) return false;
    const bool ok=prefs.getUChar("minimum",255)==value || prefs.putUChar("minimum",value)==1;
    prefs.end();
    if(ok) _motorMinimum=value;
    return ok;
}
void Application::loadMotorFiles() {
    _motorFiles.clear(); _motorFilesMore=false;
    if(!_storage.isMounted() && !_storage.begin()) { _motorNote="SD not ready"; return; }
    if(!_storage.exists(PROFILE_DIR)) return;
    auto entries=_storage.listDirectory(PROFILE_DIR,_motorFileOffset,PROFILE_PAGE,&_motorFilesMore);
    for(const auto& e:entries) {
        String name=e.name; name.toLowerCase();
        if(!e.isDirectory && name.endsWith(".btr")) _motorFiles.push_back(e);
    }
}
void Application::returnMotorPage(const String& note) {
    _motorDevice.disarm(); _motorProfile.cancel(); _motorSavePending=false; _motorNote=note;
    _screen=Screen::DEVICE_BTS7960; _selectedItem=0; render();
}
void Application::finishMotorRecording(uint32_t now) {
    if(_motorSavePending) return;
    _motorSavePending=true; _motorSaveAt=now;
    _motorDevice.disarm("Recording stopped - connected");
    _motorNote="Disarming before saving";
}
void Application::completeMotorRecording() {
    _motorSavePending=false;
    const bool ok=_motorProfile.save(_motorSaveAt);
    _motorNote=ok?String("Saved: ")+_motorProfile.path():_motorProfile.error();
    if(!ok) signalTrackballError();
    render();
}
void Application::selectDevice() {
    if(_screen==Screen::DEVICES_MENU) {
        _wifi.stop(); stopDevices(); loadMotorSettings(); _motorDevice.begin();
        _screen=Screen::DEVICE_BTS7960; _selectedItem=0; render(); return;
    }
    if(_screen==Screen::DEVICE_SETTINGS) {
        const uint8_t value=uint8_t(_selectedItem*BtsConfig::MinimumStep);
        if(!saveMotorMinimum(value)) {
            _motorNote="Flash save failed - setting unchanged";
            signalTrackballError(); render(); return;
        }
        returnMotorPage("Minimum saved; reconnect to arm"); return;
    }
    if(_screen==Screen::DEVICE_PROFILES) {
        const int count=int(_motorFiles.size());
        if(_selectedItem<count) {
            const String path=_motorFiles[_selectedItem].path;
            _motorDevice.stop();
            if(!_motorProfile.prepare(path)) {
                _motorNote=_motorProfile.error(); signalTrackballError(); render(); return;
            }
            _motorNote="Profile ready; verify starting position";
            _motorDevice.begin();
            _screen=Screen::DEVICE_PLAY; _selectedItem=0; render(); return;
        }
        int choice=_selectedItem-count;
        if(_motorFileOffset) {
            if(choice==0) { _motorFileOffset-=PROFILE_PAGE; loadMotorFiles(); _selectedItem=0; render(); return; }
            --choice;
        }
        if(_motorFilesMore && choice==0) {
            _motorFileOffset+=PROFILE_PAGE; loadMotorFiles(); _selectedItem=0; render(); return;
        }
        returnMotorPage("Reconnect to control motor"); return;
    }
    if(_screen==Screen::DEVICE_PLAY) {
        _motorNote="";
        if(_selectedItem==0) {
            if(_motorDevice.busy()) { returnMotorPage("Replay stopped"); return; }
            if(_motorProfile.mode()!=Mode::Prepared) { returnMotorPage("Select a profile again"); return; }
            if(_motorDevice.state()!=State::Ready) _motorNote="Connect first";
            else if(_motorDevice.status().cap!=_motorProfile.cap()) _motorNote="Profile cap differs from motor cap";
            else if(!_motorDevice.arm(motorInputsValid(),_pot.percentage())) signalTrackballError();
        } else if(_selectedItem==1) {
            if(_motorDevice.busy()) { returnMotorPage("Replay stopped"); return; }
            _motorDevice.begin();
        } else { returnMotorPage("Replay cancelled"); return; }
        render(); return;
    }
    if(_screen!=Screen::DEVICE_BTS7960) return;
    if(_motorSavePending) return;
    _motorNote="";
    if(_selectedItem==0) {
        if(_motorProfile.mode()==Mode::Recording) { finishMotorRecording(millis()); return; }
        if(_motorDevice.busy()) _motorDevice.disarm();
        else if(_motorDevice.state()==State::Off || _motorDevice.state()==State::Fault) _motorDevice.begin();
        else if(!_motorDevice.arm(motorInputsValid(),_pot.percentage())) signalTrackballError();
    } else if(_selectedItem==1) {
        if(_motorProfile.mode()==Mode::Recording) { finishMotorRecording(millis()); return; }
        if(_motorDevice.state()!=State::Running || _motorDevice.lastSentPot()<0) {
            _motorNote="Arm motor first to record"; signalTrackballError();
        } else if(!_motorProfile.beginRecord(millis(),uint8_t(_motorDevice.lastSentPot()),uint8_t(_motorDevice.status().cap),_motorMinimum)) {
            _motorNote=_motorProfile.error(); signalTrackballError();
        } else _motorNote="Recording started";
    } else if(_selectedItem==2) {
        if(_motorDevice.busy() || _motorProfile.mode()==Mode::Recording) {
            _motorNote="Stop and save before browsing"; signalTrackballError();
        } else {
            _motorDevice.stop(); _motorFileOffset=0; loadMotorFiles();
            _screen=Screen::DEVICE_PROFILES; _selectedItem=0; render(); return;
        }
    } else if(_selectedItem==3) {
        if(_motorProfile.mode()==Mode::Recording) { finishMotorRecording(millis()); return; }
        _motorDevice.stop(); _motorDevice.begin();
    } else {
        if(_motorDevice.busy() || _motorProfile.mode()==Mode::Recording) {
            _motorNote="Stop motor before changing minimum"; signalTrackballError();
        } else {
            stopDevices(); _screen=Screen::DEVICE_SETTINGS;
            _selectedItem=_motorMinimum/BtsConfig::MinimumStep; render(); return;
        }
    }
    render();
}
void Application::backDevice() {
    if(_screen==Screen::DEVICES_MENU) { returnHome(); return; }
    if(_screen==Screen::DEVICE_PROFILES || _screen==Screen::DEVICE_PLAY || _screen==Screen::DEVICE_SETTINGS) {
        returnMotorPage("Stopped; reconnect to arm"); return;
    }
    stopDevices(); _screen=Screen::DEVICES_MENU; _selectedItem=0; render();
}
void Application::updateDevices() {
    if(_screen!=Screen::DEVICE_BTS7960 && _screen!=Screen::DEVICE_PLAY) return;
    uint32_t now=millis();
    _pot.update(now);
    const bool valid=motorInputsValid();
    const int knob=_pot.percentage();
    const auto old=_motorDevice.state();
    const auto mode=_motorProfile.mode();
    if(mode==Mode::Recording && valid && knob==0) finishMotorRecording(now);
    if(mode==Mode::Playing) {
        if(!valid || knob==0 || old!=State::Running) {
            returnMotorPage("Replay stopped - knob 0% / input / link"); return;
        }
        const auto step=_motorProfile.advance(now,_motorDevice.lastSentPot());
        if(step!=MotorProfile::Step::Continue) {
            const String note=step==MotorProfile::Step::Finished?"Replay finished":_motorProfile.error();
            if(step==MotorProfile::Step::Error) signalTrackballError();
            returnMotorPage(note); return;
        }
    }
    const int desired=mode==Mode::Prepared || mode==Mode::Playing?_motorProfile.value():knob;
    const bool profile=mode==Mode::Prepared || mode==Mode::Playing;
    _motorDevice.update(valid,knob,desired,profile?_motorProfile.minimum():_motorMinimum,profile && _motorProfile.legacy());
    now=millis();
    const auto state=_motorDevice.state();
    if(_motorSavePending) {
        if(state==State::Ready || state==State::Off || state==State::Fault) completeMotorRecording();
        else drawMotorStatus();
        return;
    }
    if(state==State::Fault && old!=state) signalTrackballError();
    if(mode==Mode::Prepared && state==State::Running) {
        _motorProfile.startPlayback(now); _motorNote=""; render();
    } else if(mode==Mode::Playing && state!=State::Running) {
        const String note=_motorDevice.message();
        returnMotorPage(note); return;
    } else if(mode==Mode::Recording) {
        if(state!=State::Running || _motorDevice.lastSentPot()<0) {
            _motorProfile.cancel(); _motorNote="Recording aborted: motor stopped"; signalTrackballError(); render();
        } else if(!_motorProfile.sample(now,uint8_t(_motorDevice.lastSentPot()))) {
            _motorNote=_motorProfile.error(); _motorDevice.disarm(); signalTrackballError(); render();
        } else if(_motorProfile.elapsed(now)>=BtsConfig::MaxProfileMs) {
            finishMotorRecording(now); return;
        }
    }
    if(old!=state && (state==State::Connecting || state==State::Running || state==State::Fault)) _motorNote="";
    drawMotorStatus();
}
void Application::renderDevice() {
    if(_screen==Screen::DEVICES_MENU) {
        _display.drawList("DEVICES",{"BTS7960[WiFi]"},_selectedItem,"External devices"); return;
    }
    if(_screen==Screen::DEVICE_SETTINGS) {
        std::vector<String> items;
        for(unsigned minimum=0;minimum<=100;minimum+=BtsConfig::MinimumStep) {
            items.push_back(String("Minimum ")+String(minimum)+" / Max "+String(minimum+100)+
                " (PWM "+String(MotorScale::duty(0,minimum,100))+"%)");
        }
        _display.drawList("MINIMUM SPEED",items,_selectedItem,
            _motorNote.length()?_motorNote:"Select to save; motor stays stopped"); return;
    }
    if(_screen==Screen::DEVICE_PROFILES) {
        std::vector<String> items;
        for(const auto& e:_motorFiles) items.push_back(e.name);
        if(_motorFileOffset) items.emplace_back("< Previous page");
        if(_motorFilesMore) items.emplace_back("Next page >");
        items.emplace_back("Back");
        _display.drawList("SAVED RECORDINGS",items,_selectedItem,
            _motorNote.length()?_motorNote:"Select recording to prepare"); return;
    }
    if(_screen==Screen::DEVICE_PLAY) {
        _display.drawList("REPLAY RECORDING",{"Play once / STOP","Connect / reconnect","Cancel"},_selectedItem,"");
    } else {
        _display.drawList("BTS7960[WiFi]",{"Arm / STOP",_motorProfile.mode()==Mode::Recording?"Stop & save recording":"Start recording",
            "Replay recordings","Connect / reconnect",String("Minimum speed: ")+String(_motorMinimum)},_selectedItem,"");
    }
    _motorLastStatus=""; _motorLastDetail=""; _motorStatusAt=0; drawMotorStatus();
}
void Application::drawMotorStatus() {
    const uint32_t now=millis();
    if(_motorStatusAt && now-_motorStatusAt<100) return;
    _motorStatusAt=now;
    const auto& st=_motorDevice.status();
    const String pot=motorInputsValid()?String(_pot.percentage())+"%":"--";
    const auto mode=_motorProfile.mode();
    const bool profile=mode==Mode::Prepared || mode==Mode::Playing;
    const unsigned minimum=profile?_motorProfile.minimum():_motorMinimum;
    const unsigned raw=profile?_motorProfile.value():unsigned(_pot.percentage());
    const bool legacy=profile && _motorProfile.legacy();
    const unsigned level=legacy?(raw<30?30:raw):minimum+raw;
    const unsigned top=legacy?100:minimum+100;
    String first=String("Pot ")+pot+" L "+
        String(_motorDevice.state()==State::Running?level:0)+"/"+String(top)+
        " PWM "+String(st.actual)+"%";
    String second=_motorNote.length()?_motorNote:_motorDevice.message();
    if(_motorSavePending) second="Disarming before saving";
    else if(mode==Mode::Recording || mode==Mode::Playing) {
        const uint32_t t=_motorProfile.elapsed(now)/1000;
        second=String(mode==Mode::Recording?"REC ":"PLAY ")+String(t/60)+"m "+String(t%60)+"s";
        if(mode==Mode::Playing) second+=" / "+String(_motorProfile.duration()/1000)+"s";
    } else if(mode==Mode::Prepared && _motorDevice.state()==State::Ready && !_motorNote.length()) {
        second=String("Ready: ")+String(_motorProfile.duration()/1000)+"s, select Play";
    }
    if(first==_motorLastStatus && second==_motorLastDetail) return;
    _motorLastStatus=first; _motorLastDetail=second;
    _display.drawDeviceStatus(first,second);
}

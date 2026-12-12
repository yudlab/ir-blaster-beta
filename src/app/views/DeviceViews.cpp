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
bool Application::isDeviceScreen() const { return _screen>=Screen::DEVICES_MENU && _screen<=Screen::DEVICE_DEV5_SUB; }
bool Application::isMotorScreen() const { return _screen>=Screen::DEVICE_BTS7960 && _screen<=Screen::DEVICE_MAX; }
void Application::ensureMotorConnection() {
    if(_motorDevice.state()!=State::Off) return;
    _wifi.stop(); loadMotorSettings(); _motorDevice.begin();
}
bool Application::motorInputsValid() const { return _pot.valid(); }
void Application::stopDevices() {
    _motorDevice.stop(); _motorProfile.cancel(); _motorSavePending=false; _motorCompEnabled=false; _motorRunning=false; _motorNote="";
}
int Application::deviceItemCount() const {
    if(_screen==Screen::DEVICES_MENU || _screen==Screen::DEVICE_DEV5) return 2;
    if(_screen==Screen::DEVICE_DEV5_SUB) return 3;
    if(_screen==Screen::DEVICE_BTS7960) return _motorDevice.state()==State::Fault || _motorDevice.state()==State::Off?8:7;
    if(_screen==Screen::DEVICE_SETTINGS) return _motorMaximum/BtsConfig::MinimumStep+1;
    if(_screen==Screen::DEVICE_MAX) return (100-_motorMinimum)/BtsConfig::MinimumStep+1;
    if(_screen==Screen::DEVICE_COMP) return 3;
    if(_screen==Screen::DEVICE_ONSET) return 15;
    if(_screen==Screen::DEVICE_BOOST) return 21;
    if(_screen==Screen::DEVICE_PLAY) return 2;
    if(_screen==Screen::DEVICE_PROFILES) return int(_motorFiles.size())+(_motorFileOffset?1:0)+(_motorFilesMore?1:0)+1;
    return 1;
}
void Application::loadMotorSettings() {
    Preferences prefs;
    _motorMinimum=BtsConfig::DefaultMinimum; _motorMaximum=100; _motorOnset=50; _motorBoost=0; _motorCompEnabled=false;
    if(prefs.begin("bts7960",true)) {
        const uint8_t value=prefs.getUChar("minimum",BtsConfig::DefaultMinimum);
        if(value<=100 && value%BtsConfig::MinimumStep==0) _motorMinimum=value;
        const uint8_t maximum=prefs.getUChar("maximum",100);
        if(maximum<=100 && maximum>=_motorMinimum && maximum%BtsConfig::MinimumStep==0) _motorMaximum=maximum;
        const uint16_t packed=prefs.getUShort("comp",5000);
        if(packed/100>=10 && packed/100<=80 && (packed/100)%5==0 && packed%100<=20) {
            _motorOnset=packed/100; _motorBoost=packed%100;
        }
        prefs.end();
    }
}
bool Application::saveMotorMinimum(uint8_t value) {
    Preferences prefs;
    if(value>_motorMaximum || value%BtsConfig::MinimumStep || !prefs.begin("bts7960",false)) return false;
    const bool ok=prefs.getUChar("minimum",255)==value || prefs.putUChar("minimum",value)==1;
    prefs.end(); if(ok) _motorMinimum=value; return ok;
}
bool Application::saveMotorMaximum(uint8_t value) {
    Preferences prefs;
    if(value<_motorMinimum || value>100 || value%BtsConfig::MinimumStep || !prefs.begin("bts7960",false)) return false;
    const bool ok=prefs.getUChar("maximum",255)==value || prefs.putUChar("maximum",value)==1;
    prefs.end(); if(ok) _motorMaximum=value; return ok;
}
bool Application::saveMotorComp(uint8_t onset,uint8_t boost) {
    if(onset<10 || onset>80 || onset%5 || boost>20) return false;
    Preferences prefs; if(!prefs.begin("bts7960",false)) return false;
    const uint16_t packed=uint16_t(onset)*100+boost;
    const bool ok=prefs.getUShort("comp",65535)==packed || prefs.putUShort("comp",packed)==2;
    prefs.end(); if(ok) { _motorOnset=onset; _motorBoost=boost; } return ok;
}
unsigned Application::motorComp() const {
    return MotorScale::compensationCommand(_motorCompEnabled,_motorOnset,_motorBoost,_motorDevice.status().boostLimit);
}
void Application::serviceMotorIdle() {
    _pot.update(millis());
    _motorDevice.update(motorInputsValid(),true,0,0,false,motorComp(),_motorMaximum);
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
    serviceMotorIdle();
}
void Application::returnMotorPage(const String& note) {
    _motorRunning=false; serviceMotorIdle(); _motorProfile.cancel(); _motorSavePending=false; _motorNote=note;
    if(isMotorScreen()) { _screen=Screen::DEVICE_BTS7960; _selectedItem=0; render(); }
    else if(_screen==Screen::DEVICES_MENU) render();
}
void Application::finishMotorRecording(uint32_t now) {
    if(_motorSavePending) return;
    _motorSavePending=true; _motorSaveAt=now; _motorRunning=false;
    serviceMotorIdle(); _motorNote="Stopping before saving";
    if(_screen==Screen::DEVICES_MENU) render();
}
void Application::completeMotorRecording() {
    _motorSavePending=false;
    const bool ok=_motorProfile.save(_motorSaveAt);
    _motorNote=ok?String("Saved: ")+_motorProfile.path():_motorProfile.error();
    if(!ok) signalTrackballError();
    if(isMotorScreen() || _screen==Screen::DEVICES_MENU) render();
}
void Application::selectDevice() {
    if(_screen==Screen::DEVICES_MENU) {
        ensureMotorConnection();
        if(_selectedItem==1) _screen=Screen::DEVICE_DEV5;
        else _screen=_motorProfile.mode()==Mode::Playing?Screen::DEVICE_PLAY:Screen::DEVICE_BTS7960;
        _selectedItem=0; render(); return;
    }
    if(_screen==Screen::DEVICE_DEV5) {
        _dev5Unit=uint8_t(_selectedItem); _screen=Screen::DEVICE_DEV5_SUB; _selectedItem=0; render(); return;
    }
    if(_screen==Screen::DEVICE_DEV5_SUB) {
        const auto& st=_motorDevice.status();
        const unsigned level=_dev5Unit?st.level2:st.level1;
        if((_selectedItem==1 && level>=19) || (_selectedItem==2 && !level)) return;
        if(!_motorDevice.queueButton(unsigned(_dev5Unit)*3+unsigned(_selectedItem))) signalTrackballError();
        render(); return;
    }
    if(_screen==Screen::DEVICE_SETTINGS) {
        if(!saveMotorMinimum(uint8_t(_selectedItem*BtsConfig::MinimumStep))) {
            _motorNote="Flash save failed"; signalTrackballError(); render(); return;
        }
        returnMotorPage("Minimum saved"); return;
    }
    if(_screen==Screen::DEVICE_MAX) {
        if(!saveMotorMaximum(uint8_t(_motorMinimum+_selectedItem*BtsConfig::MinimumStep))) {
            _motorNote="Flash save failed"; signalTrackballError(); render(); return;
        }
        returnMotorPage("Maximum saved"); return;
    }
    if(_screen==Screen::DEVICE_COMP) {
        if(_selectedItem==0) {
            if(_motorCompEnabled) {
                _motorCompEnabled=false;
                _motorNote="Compensation OFF";
            } else {
                const auto& st=_motorDevice.status();
                if(!_motorDevice.zeroConfirmed() || !st.extended || !_motorBoost || _motorBoost>st.boostLimit)
                    _motorNote="OFF - calibration/valid boost required";
                else {
                    _motorCompEnabled=true;
                    _motorNote="Applying compensation";
                }
            }
            serviceMotorIdle(); render(); return;
        }
        // Changes are stored locally, not sent to the motor until explicitly enabled.
        _motorCompEnabled=false;
        _screen=_selectedItem==1?Screen::DEVICE_ONSET:Screen::DEVICE_BOOST;
        _selectedItem=_screen==Screen::DEVICE_ONSET?(_motorOnset-10)/5:_motorBoost;
        render(); return;
    }
    if(_screen==Screen::DEVICE_ONSET || _screen==Screen::DEVICE_BOOST) {
        const bool onset=_screen==Screen::DEVICE_ONSET;
        const unsigned requestedOnset=onset?10+5*_selectedItem:_motorOnset;
        const unsigned requestedBoost=onset?_motorBoost:_selectedItem;
        _screen=Screen::DEVICE_COMP; _selectedItem=onset?1:2;
        _motorCompEnabled=false;
        const bool ok=saveMotorComp(requestedOnset,requestedBoost);
        _motorNote=ok?"Saved locally; compensation OFF":"Flash save failed; compensation OFF";
        if(!ok) signalTrackballError();
        render(); return;
    }
    if(_screen==Screen::DEVICE_PROFILES) {
        const int count=int(_motorFiles.size());
        if(_selectedItem<count) {
            const String path=_motorFiles[_selectedItem].path;
            if(!_motorProfile.prepare(path,[this](){serviceMotorIdle();})) {
                _motorNote=_motorProfile.error(); signalTrackballError(); render(); return;
            }
            _motorNote=""; _screen=Screen::DEVICE_PLAY; _selectedItem=0; render(); return;
        }
        int choice=_selectedItem-count;
        if(_motorFileOffset) {
            if(choice==0) { _motorFileOffset-=PROFILE_PAGE; loadMotorFiles(); _selectedItem=0; render(); return; }
            --choice;
        }
        if(_motorFilesMore && choice==0) {
            _motorFileOffset+=PROFILE_PAGE; loadMotorFiles(); _selectedItem=0; render(); return;
        }
        returnMotorPage("Manual control"); return;
    }
    if(_screen==Screen::DEVICE_PLAY) {
        _motorNote="";
        if(_selectedItem==0 && _motorProfile.mode()==Mode::Prepared) {
            if(!_motorDevice.zeroConfirmed() || !_motorDevice.compensationConfirmed(motorComp())) _motorNote="Wait for connected zero PWM";
            else if(_motorDevice.status().cap!=_motorProfile.cap()) _motorNote="Profile cap differs";
            else if(!motorInputsValid() || _pot.percentage()!=0) _motorNote="Set knob to 0, then Play";
            else _motorProfile.startPlayback(millis());
        } else { returnMotorPage("Replay stopped"); return; }
        render(); return;
    }
    if(_screen!=Screen::DEVICE_BTS7960 || _motorSavePending) return;
    _motorNote="";
    if(_selectedItem==0) {
        if(_motorRunning) _motorNote="Already running";
        else if(!_motorDevice.zeroConfirmed() || !_motorDevice.compensationConfirmed(motorComp()) || !motorInputsValid() || _pot.percentage()!=0)
            _motorNote="Wait for ready; set knob to 0";
        else {
            _motorRunning=true; _selectedItem=1; _motorNote="Motor started";
        }
    } else if(_selectedItem==1) {
        _motorRunning=false;
        if(_motorProfile.mode()==Mode::Recording) { finishMotorRecording(millis()); return; }
        serviceMotorIdle(); _motorNote="Stop requested";
    } else if(_selectedItem==2) {
        if(_motorProfile.mode()==Mode::Recording) { finishMotorRecording(millis()); return; }
        if(!_motorRunning || _motorDevice.state()!=State::Active || _motorDevice.lastSentPot()<0) {
            _motorNote="Start motor first"; signalTrackballError();
        } else if(!_motorProfile.beginRecord(millis(),uint8_t(_motorDevice.lastSentPot()),uint8_t(_motorDevice.status().cap),0)) {
            _motorNote=_motorProfile.error(); signalTrackballError();
        } else _motorNote="Recording started";
    } else if(_selectedItem>=3 && _selectedItem<=6) {
        if(_motorRunning || _motorProfile.mode()==Mode::Recording || !_motorDevice.idle() || _pot.percentage()!=0) {
            _motorNote="Stop motor; set knob to 0"; signalTrackballError();
        } else {
            if(_selectedItem==3) { _motorFileOffset=0; loadMotorFiles(); _screen=Screen::DEVICE_PROFILES; _selectedItem=0; }
            else if(_selectedItem==4) { _screen=Screen::DEVICE_SETTINGS; _selectedItem=_motorMinimum/BtsConfig::MinimumStep; }
            else if(_selectedItem==5) { _screen=Screen::DEVICE_MAX; _selectedItem=(_motorMaximum-_motorMinimum)/BtsConfig::MinimumStep; }
            else { _screen=Screen::DEVICE_COMP; _selectedItem=0; }
            render(); return;
        }
    } else if(_selectedItem==7 && (_motorDevice.state()==State::Fault || _motorDevice.state()==State::Off)) {
        _motorRunning=false; _motorCompEnabled=false; _motorDevice.begin(); _selectedItem=0;
    }
    render();
}
void Application::backDevice() {
    if(_screen==Screen::DEVICES_MENU) { returnHome(); return; }
    if(_screen==Screen::DEVICE_DEV5_SUB) { _screen=Screen::DEVICE_DEV5; _selectedItem=_dev5Unit; render(); return; }
    if(_screen==Screen::DEVICE_DEV5) { _screen=Screen::DEVICES_MENU; _selectedItem=1; render(); return; }
    if(_screen==Screen::DEVICE_PLAY && _motorProfile.mode()==Mode::Playing) {
        _screen=Screen::DEVICES_MENU; _selectedItem=0; render(); return;
    }
    if(_screen==Screen::DEVICE_ONSET || _screen==Screen::DEVICE_BOOST) {
        _selectedItem=_screen==Screen::DEVICE_ONSET?1:2; _screen=Screen::DEVICE_COMP; render(); return;
    }
    if(_screen!=Screen::DEVICE_BTS7960) { returnMotorPage("Stopped - Start motor to run"); return; }
    // Navigation must not own device lifetime. Keep PWM, lease and recording alive.
    _screen=Screen::DEVICES_MENU; _selectedItem=0; render();
}
void Application::updateDevices() {
    // The service runs independently of the visible page; a device may be active
    // while the user controls another device. Only paint the currently visible view.
    if(_motorDevice.state()==State::Off && !_motorSavePending) return;
    uint32_t now=millis(); _pot.update(now);
    const bool valid=motorInputsValid();
    const int knob=_pot.percentage();
    const auto old=_motorDevice.state();
    const auto mode=_motorProfile.mode();
    const bool manual=_screen==Screen::DEVICE_BTS7960;
    const bool motorView=isMotorScreen();
    const bool playing=mode==Mode::Playing;
    if(playing) {
        if(!valid || old!=State::Active) { returnMotorPage("Replay stopped"); return; }
        const auto step=_motorProfile.advance(now,_motorDevice.lastSentPot());
        if(step!=MotorProfile::Step::Continue) {
            const String note=step==MotorProfile::Step::Finished?"Replay finished; stopped":_motorProfile.error();
            if(step==MotorProfile::Step::Error) signalTrackballError();
            returnMotorPage(note); return;
        }
    }
    const int desired=_motorSavePending?0:playing?_motorProfile.value():valid?
        int(MotorScale::manualLevel(_motorRunning,unsigned(knob),_motorMinimum,_motorMaximum)):0;
    _motorDevice.update(valid,true,desired,
        playing?_motorProfile.minimum():0,playing && _motorProfile.legacy(),motorComp(),_motorMaximum);
    now=millis(); const auto state=_motorDevice.state();
    const auto& status=_motorDevice.status();
    if(_motorCompEnabled && (state==State::Fault || state==State::Off ||
       (status.nonce && motorComp()==5000))) {
        _motorCompEnabled=false;
        _motorRunning=false;
        _motorNote="Compensation disabled";
    }
    if(_motorNote=="Stop requested" && _motorDevice.zeroConfirmed()) _motorNote="Motor stopped";
    if(_screen==Screen::DEVICE_COMP && _motorNote=="Applying compensation" &&
       _motorDevice.compensationConfirmed(motorComp())) {
        _motorNote="Compensation ON"; render(); return;
    }
    if(_motorSavePending) {
        if(_motorDevice.zeroConfirmed() || state==State::Off || state==State::Fault) completeMotorRecording();
        else if(manual || _screen==Screen::DEVICE_PLAY) drawMotorStatus();
        return;
    }
    if(state==State::Fault && old!=state) {
        _motorRunning=false; _motorCompEnabled=false; signalTrackballError(); _motorNote=_motorDevice.message();
        if(playing || mode==Mode::Recording) _motorProfile.cancel();
        if(motorView && !manual) { _motorProfile.cancel(); _screen=Screen::DEVICE_BTS7960; _selectedItem=0; }
        if(isDeviceScreen()) render(); return;
    }
    if(playing && state!=State::Active) { returnMotorPage("Replay stopped: control lost"); return; }
    if(mode==Mode::Recording) {
        if(state!=State::Active || _motorDevice.lastSentPot()<0) {
            _motorProfile.cancel(); _motorNote="Recording aborted: control lost"; signalTrackballError(); if(isDeviceScreen()) render();
        } else if(!_motorProfile.sample(now,uint8_t(_motorDevice.lastSentPot()))) {
            const String note=_motorProfile.error(); _motorDevice.stop("SD write failed"); _motorRunning=false;
            _motorNote=note; signalTrackballError(); if(isDeviceScreen()) render();
        } else if(_motorProfile.elapsed(now)>=BtsConfig::MaxProfileMs) { finishMotorRecording(now); return; }
    }
    if(old!=state && (state==State::Connecting || state==State::Active)) _motorNote="";
    if(manual || _screen==Screen::DEVICE_PLAY) drawMotorStatus();
    if(_screen==Screen::DEVICE_DEV5 || _screen==Screen::DEVICE_DEV5_SUB) updateDev5View();
}
void Application::renderDevice() {
    if(_screen==Screen::DEVICES_MENU) {
        String motor="BTS7960[WiFi]";
        if(_motorSavePending) motor+=" [Saving]";
        else if(_motorProfile.mode()==Mode::Recording) motor+=" [REC]";
        else if(_motorProfile.mode()==Mode::Playing) motor+=" [PLAY]";
        else if(_motorRunning) motor+=" [RUN]";
        else if(_motorDevice.state()==State::Fault) motor+=" [Fault]";
        _display.drawList("DEVICES",{motor,"Dev5+4444"},_selectedItem,"Back to Home stops devices"); return;
    }
    if(_screen==Screen::DEVICE_DEV5 || _screen==Screen::DEVICE_DEV5_SUB) { renderDev5(); return; }
    if(_screen==Screen::DEVICE_SETTINGS) {
        std::vector<String> items;
        for(unsigned minimum=0;minimum<=_motorMaximum;minimum+=BtsConfig::MinimumStep)
            items.push_back(String("Min ")+String(minimum)+"%");
        _display.drawList("MINIMUM SPEED",items,_selectedItem,"Select to save; PWM zero"); return;
    }
    if(_screen==Screen::DEVICE_MAX) {
        std::vector<String> items;
        for(unsigned maximum=_motorMinimum;maximum<=100;maximum+=BtsConfig::MinimumStep)
            items.push_back(maximum==100?String("100% (unset)"):String(maximum)+"%");
        _display.drawList("MAXIMUM SPEED",items,_selectedItem,"Select to save; PWM zero"); return;
    }
    if(_screen==Screen::DEVICE_COMP) {
        const auto& st=_motorDevice.status();
        String hint=!st.boostLimit?"A0 uncalibrated; manual control available":"Settings apply only when enabled";
        _display.drawList("LOAD COMPENSATION",{_motorCompEnabled?"Enabled: ON - select to OFF":"Enabled: OFF - select to ON",
            String("Onset: ")+String(_motorOnset)+"% of trip",
            String("Max boost: ")+String(_motorBoost)+" PWM points"},_selectedItem,
            _motorNote.length()?_motorNote:hint); return;
    }
    if(_screen==Screen::DEVICE_ONSET || _screen==Screen::DEVICE_BOOST) {
        const bool onset=_screen==Screen::DEVICE_ONSET; std::vector<String> items;
        for(int i=0;i<(onset?15:21);++i) items.push_back(onset?String(10+i*5)+"% of trip":
            i==0?String("0 - OFF"):String(i)+" PWM points");
        _display.drawList(onset?"COMPENSATION ONSET":"MAX PWM BOOST",items,_selectedItem,
            "Save locally; compensation stays OFF"); return;
    }
    if(_screen==Screen::DEVICE_PROFILES) {
        std::vector<String> items;
        for(const auto& e:_motorFiles) items.push_back(e.name);
        if(_motorFileOffset) items.emplace_back("< Previous page");
        if(_motorFilesMore) items.emplace_back("Next page >");
        items.emplace_back("Back");
        _display.drawList("SAVED RECORDINGS",items,_selectedItem,_motorNote.length()?_motorNote:"Select recording"); return;
    }
    if(_screen==Screen::DEVICE_PLAY) {
        _display.drawList("REPLAY RECORDING",{_motorProfile.mode()==Mode::Playing?"Stop replay":"Play once","Cancel"},_selectedItem,"");
    } else {
        std::vector<String> items={"Start motor","Stop motor",_motorProfile.mode()==Mode::Recording?"Stop & save recording":"Start recording",
            "Replay recordings",String("Minimum speed: ")+String(_motorMinimum)+"%",String("Maximum speed: ")+String(_motorMaximum)+"%",_motorCompEnabled?"Load compensation: ON":"Load compensation: OFF"};
        if(_motorDevice.state()==State::Fault || _motorDevice.state()==State::Off) items.emplace_back("Reconnect");
        _display.drawList("BTS7960[WiFi]",items,_selectedItem,"");
    }
    _motorLastStatus=""; _motorLastDetail=""; _motorStatusAt=0; drawMotorStatus();
}
void Application::drawMotorStatus() {
    const uint32_t now=millis();
    if(_motorStatusAt && now-_motorStatusAt<100) return;
    _motorStatusAt=now;
    const auto& st=_motorDevice.status(); const auto mode=_motorProfile.mode();
    const bool playing=mode==Mode::Playing;
    const bool live=_motorDevice.state()==State::Active && motorInputsValid() && !_motorSavePending &&
        (playing || _motorRunning);
    const unsigned level=live?(playing?MotorScale::duty(_motorProfile.value(),_motorProfile.minimum(),st.cap,_motorProfile.legacy()):
        MotorScale::manualLevel(true,unsigned(_pot.percentage()),_motorMinimum,_motorMaximum)):0;
    const String pot=motorInputsValid()?String(_pot.percentage())+"%":"--";
    String first=String("Pot ")+pot+" Level "+String(level)+"% PWM "+String(st.actual)+"%";
    String second=_motorNote.length()?_motorNote:_motorDevice.message();
    if(_motorSavePending) second="Stopping before saving";
    else if(mode==Mode::Recording || playing) {
        const uint32_t t=_motorProfile.elapsed(now)/1000;
        second=String(playing?"PLAY ":"REC ")+String(t/60)+"m "+String(t%60)+"s";
        if(playing) second+=" / "+String(_motorProfile.duration()/1000)+"s";
    } else if(mode==Mode::Prepared && _motorDevice.state()==State::Active && !_motorNote.length()) {
        second=String("Ready: ")+String(_motorProfile.duration()/1000)+"s; knob 0, Play";
    } else if(_screen==Screen::DEVICE_BTS7960 && _motorDevice.state()==State::Active && !_motorNote.length())
        second=_motorRunning?"Running - Stop motor to stop":"Stopped - knob 0, Start motor";
    if(first==_motorLastStatus && second==_motorLastDetail) return;
    _motorLastStatus=first; _motorLastDetail=second; _display.drawDeviceStatus(first,second);
}

#include "app/Application.h"
#include "devices/Bts7960WifiConfig.h"
#include "devices/MotorScale.h"
#include <Preferences.h>

namespace {
constexpr char PROFILE_DIR[]="/BTS7960";
constexpr size_t PROFILE_PAGE=16;
constexpr unsigned PWM_FREQUENCIES[]={1000,8000,16000,20000,22000,25000};
constexpr int PWM_COUNT=sizeof(PWM_FREQUENCIES)/sizeof(PWM_FREQUENCIES[0]);
int pwmIndex(unsigned hz) {
    for(int i=0;i<PWM_COUNT;++i) if(PWM_FREQUENCIES[i]==hz) return i;
    return -1;
}
using State=Bts7960Device::State;
using Mode=MotorProfile::Mode;
}
bool Application::isDeviceScreen() const { return _screen>=Screen::DEVICES_MENU && _screen<=Screen::DEVICE_DEV5_SUB; }
bool Application::isControllerMenu() const { return _screen==Screen::DEVICES_MENU || _screen==Screen::DEVICE_BTS7690; }
bool Application::isMotorScreen() const { return _screen>=Screen::DEVICE_BTS7960 && _screen<=Screen::DEVICE_PWM_FREQ; }
void Application::ensureMotorConnection() {
    if(_motorDevice.state()!=State::Off) return;
    _wifi.stop(); loadMotorSettings(); _motorDevice.begin();
}
bool Application::motorInputsValid() const { return _pot.valid(); }
void Application::stopDevices() {
    _motorDevice.stop(); _motorProfile.cancel(); _motorSavePending=false; _motorCompEnabled=false; _motorRunning=false; _motorNote="";
}
int Application::deviceItemCount() const {
    if(_screen==Screen::DEVICES_MENU) return 2;
    if(_screen==Screen::DEVICE_BTS7690) return _motorDevice.status().dev5Power?3:2;
    if(_screen==Screen::DEVICE_DEV5) return 2;
    if(_screen==Screen::DEVICE_DEV5_SUB) return 2;
    if(_screen==Screen::DEVICE_BTS7960) return 9;
    if(_screen==Screen::DEVICE_SETTINGS) return _motorMaximum/BtsConfig::MinimumStep+1;
    if(_screen==Screen::DEVICE_MAX) return (100-_motorMinimum)/BtsConfig::MinimumStep+1;
    if(_screen==Screen::DEVICE_PWM_FREQ) return PWM_COUNT;
    if(_screen==Screen::DEVICE_COMP) return 3;
    if(_screen==Screen::DEVICE_ONSET) return 15;
    if(_screen==Screen::DEVICE_BOOST) return 21;
    if(_screen==Screen::DEVICE_PLAY) return 2;
    if(_screen==Screen::DEVICE_PROFILES) return int(_motorFiles.size())+(_motorFileOffset?1:0)+(_motorFilesMore?1:0)+1;
    return 1;
}
void Application::loadMotorSettings() {
    Preferences prefs;
    _motorMinimum=BtsConfig::DefaultMinimum; _motorMaximum=100; _motorOnset=50; _motorBoost=0; _motorCompEnabled=false; _motorPwmHz=BtsWire::DefaultPwmHz;
    if(prefs.begin("bts7960",true)) {
        const unsigned hz=prefs.getUInt("pwmHz",BtsWire::DefaultPwmHz);
        if(pwmIndex(hz)>=0) _motorPwmHz=hz;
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
bool Application::saveMotorPwmFrequency(unsigned hz) {
    if(pwmIndex(hz)<0) return false;
    Preferences prefs; if(!prefs.begin("bts7960",false)) return false;
    const bool ok=prefs.getUInt("pwmHz",0)==hz || prefs.putUInt("pwmHz",hz)==sizeof(uint32_t);
    prefs.end(); if(ok) _motorPwmHz=hz; return ok;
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
    _motorDevice.update(motorInputsValid(),true,0,0,false,motorComp(),_motorMaximum,false,_motorPwmHz);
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
void Application::finishCombinedReplay(const String& note) {
    _motorProfile.cancel(); _motorRunning=false;
    _screen=Screen::DEVICES_MENU; _selectedItem=0;
    startStopAllTasks();
    _motorNote=note; _replayShutdownNote=note; Serial0.println(note);
}
void Application::returnMotorPage(const String& note) {
    if(_motorProfile.combined() && _motorProfile.mode()==Mode::Playing) { finishCombinedReplay(note); return; }
    _motorRunning=false; serviceMotorIdle(); _motorProfile.cancel(); _motorSavePending=false; _motorNote=note;
    if(isMotorScreen()) { _screen=Screen::DEVICE_BTS7960; _selectedItem=0; render(); }
    else if(isControllerMenu()) render();
}
void Application::finishMotorRecording(uint32_t now) {
    if(_motorSavePending) return;
    _motorDevice.cancelQueuedButton();
    _motorSavePending=true; _motorSaveAt=now; _motorRunning=false;
    serviceMotorIdle(); _motorNote="Stopping before saving";
    if(isControllerMenu()) render();
}
void Application::completeMotorRecording() {
    _motorSavePending=false;
    const bool ok=_motorProfile.save(_motorSaveAt);
    _motorNote=ok?String("Saved: ")+_motorProfile.path():_motorProfile.error();
    if(!ok) signalTrackballError();
    if(isMotorScreen() || isControllerMenu()) render();
}
void Application::selectDevice() {
    if(_stopAllPending) return;
    if(_screen==Screen::DEVICES_MENU) {
        if(_selectedItem==0) { startStopAllTasks(); return; }
        _stopAllNote="";
        ensureMotorConnection();
        _screen=Screen::DEVICE_BTS7690; _selectedItem=0; render(); return;
    }
    if(_screen==Screen::DEVICE_BTS7690) {
        constexpr int linkItem=1;
        if(_selectedItem==linkItem) {
            if(_motorDevice.state()==State::Off) ensureMotorConnection();
            else stopDevices();
            _selectedItem=0; render(); return;
        }
        if(_selectedItem==2 && _motorDevice.status().dev5Power) _screen=Screen::DEVICE_DEV5;
        else _screen=_motorProfile.mode()==Mode::Playing?Screen::DEVICE_PLAY:Screen::DEVICE_BTS7960;
        _selectedItem=0; render(); return;
    }
    if(_screen==Screen::DEVICE_DEV5) {
        _dev5Unit=uint8_t(_selectedItem); _screen=Screen::DEVICE_DEV5_SUB;
        const auto& st=_motorDevice.status();
        const bool powered=_dev5Unit?st.power2:st.power1;
        // Highlight explicit wake action for an OFF unit; browsing alone never actuates hardware.
        _selectedItem=(!st.dev5Power || !st.buttonsReady || !powered)?1:0;
        render(); return;
    }
    if(_screen==Screen::DEVICE_DEV5_SUB) {
        if(_motorSavePending || _motorProfile.mode()==Mode::Playing) { signalTrackballError(); return; }
        const auto& st=_motorDevice.status();
        const unsigned level=_dev5Unit?st.level2:st.level1;
        const bool powered=_dev5Unit?st.power2:st.power1;
        // Plus wakes before increasing; Mode resets level to zero.
        if(_selectedItem<0 || _selectedItem>1 || (powered && _selectedItem==1 && level>=19) || (!powered && _selectedItem!=1)) return;
        if(!_motorDevice.queueButton(unsigned(_dev5Unit)*3+unsigned(_selectedItem))) signalTrackballError();
        render(); return;
    }
    if(_screen==Screen::DEVICE_PWM_FREQ) {
        if(!_motorDevice.frequencySupported()) {
            _motorNote="Update receiver for PWM settings"; signalTrackballError(); render(); return;
        }
        if(_motorRunning || _motorSavePending || _motorProfile.mode()!=Mode::Idle || !_motorDevice.idle() || !motorInputsValid() || _pot.percentage()!=0) {
            _motorNote="Stop motor; set knob to 0"; signalTrackballError(); render(); return;
        }
        if(_selectedItem<0 || _selectedItem>=PWM_COUNT || !saveMotorPwmFrequency(PWM_FREQUENCIES[_selectedItem])) {
            _motorNote="PWM setting save failed"; signalTrackballError(); render(); return;
        }
        returnMotorPage(_motorDevice.frequencyConfirmed(_motorPwmHz)?String("PWM already applied"):String("Applying PWM frequency")); return;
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
            if(!_motorDevice.zeroConfirmed() || !_motorDevice.frequencyReady(_motorPwmHz) || !_motorDevice.compensationConfirmed(motorComp())) _motorNote="Wait for connected zero PWM";
            else if(_motorDevice.status().cap!=_motorProfile.cap()) _motorNote="Profile cap differs";
            else if(!motorInputsValid() || _pot.percentage()!=0) _motorNote="Set knob to 0, then Play";
            else if(_motorProfile.combined() && (_motorCompEnabled || _motorProfile.peakDuty()>_motorMaximum)) _motorNote="Disable boost / check max PWM";
            else if(!_motorProfile.initialMatches(_motorDevice)) _motorNote=(!_motorDevice.status().dev5Power?String("Dev5 disabled; motor-only files only"):String("Match Dev5: ")+_motorProfile.initialDescription());
            else _motorProfile.startPlayback(millis());
        } else { returnMotorPage("Replay stopped"); return; }
        render(); return;
    }
    if(_screen!=Screen::DEVICE_BTS7960) return;
    if(_selectedItem==8) {
        if(_motorDevice.state()==State::Off) ensureMotorConnection();
        else stopDevices();
        _selectedItem=0; render(); return;
    }
    if(_motorSavePending) return;
    _motorNote="";
    if(_selectedItem==0) {
        if(_motorRunning) _motorNote="Already running";
        else if(!_motorDevice.zeroConfirmed() || !_motorDevice.frequencyReady(_motorPwmHz) || !_motorDevice.compensationConfirmed(motorComp()) || !motorInputsValid() || _pot.percentage()!=0)
            _motorNote="Wait for ready; set knob to 0";
        else {
            _motorRunning=true; _selectedItem=1; _motorNote="Motor started";
        }
    } else if(_selectedItem==1) {
        _motorRunning=false;
        // Stop the motor without ending the shared session; Dev5 can continue.
        serviceMotorIdle(); _motorNote="Stop requested";
    } else if(_selectedItem==2) {
        if(_motorProfile.mode()==Mode::Recording) { finishMotorRecording(millis()); return; }
        const auto& st=_motorDevice.status();
        if(_motorDevice.state()!=State::Active || !_motorDevice.frequencyReady(_motorPwmHz) || _motorDevice.lastSentPot()<0) {
            _motorNote="Wait for control ready"; signalTrackballError();
        } else if(_motorCompEnabled || !_motorDevice.compensationConfirmed(5000)) {
            _motorNote="Disable load compensation first"; signalTrackballError();
        } else if(st.dev5Power && st.buttonsReady && (st.buttonsBusy || _motorDevice.buttonPending())) {
            _motorNote="Wait for Dev5 ready and idle"; signalTrackballError();
        } else {
            const bool ok=(st.dev5Power && st.buttonsReady)?_motorProfile.beginSession(millis(),_motorDevice):
                _motorProfile.beginRecord(millis(),uint8_t(_motorDevice.lastSentPot()),uint8_t(st.cap),0);
            _motorNote=ok?(_motorProfile.combined()?"Recording PWM + Dev5":"Recording motor PWM"):_motorProfile.error();
            if(!ok) signalTrackballError();
        }
    } else if(_selectedItem>=3 && _selectedItem<=7) {
        if(_motorRunning || _motorProfile.mode()==Mode::Recording || !_motorDevice.idle() || _pot.percentage()!=0) {
            _motorNote="Stop motor; set knob to 0"; signalTrackballError();
        } else {
            if(_selectedItem==3) { _motorFileOffset=0; loadMotorFiles(); _screen=Screen::DEVICE_PROFILES; _selectedItem=0; }
            else if(_selectedItem==4) { _screen=Screen::DEVICE_SETTINGS; _selectedItem=_motorMinimum/BtsConfig::MinimumStep; }
            else if(_selectedItem==5) { _screen=Screen::DEVICE_MAX; _selectedItem=(_motorMaximum-_motorMinimum)/BtsConfig::MinimumStep; }
            else if(_selectedItem==6) { _screen=Screen::DEVICE_COMP; _selectedItem=0; }
            else if(!_motorDevice.frequencySupported()) { _motorNote="Update receiver for PWM settings"; signalTrackballError(); render(); return; }
            else { _screen=Screen::DEVICE_PWM_FREQ; _selectedItem=pwmIndex(_motorPwmHz); if(_selectedItem<0) _selectedItem=0; }
            render(); return;
        }
    }
    render();
}
void Application::backDevice() {
    if(_stopAllPending) return;
    if(_screen==Screen::DEVICES_MENU) { returnHome(); return; }
    if(_screen==Screen::DEVICE_BTS7690) { _screen=Screen::DEVICES_MENU; _selectedItem=1; render(); return; }
    if(_screen==Screen::DEVICE_DEV5_SUB) { _screen=Screen::DEVICE_DEV5; _selectedItem=_dev5Unit; render(); return; }
    if(_screen==Screen::DEVICE_DEV5) { _screen=Screen::DEVICE_BTS7690; _selectedItem=_motorDevice.status().dev5Power?2:0; render(); return; }
    if(_screen==Screen::DEVICE_PLAY && _motorProfile.mode()==Mode::Playing) {
        _screen=Screen::DEVICE_BTS7690; _selectedItem=0; render(); return;
    }
    if(_screen==Screen::DEVICE_ONSET || _screen==Screen::DEVICE_BOOST) {
        _selectedItem=_screen==Screen::DEVICE_ONSET?1:2; _screen=Screen::DEVICE_COMP; render(); return;
    }
    if(_screen!=Screen::DEVICE_BTS7960) { returnMotorPage("Stopped - Start motor to run"); return; }
    // Navigation must not own device lifetime. Keep PWM, lease and recording alive.
    _screen=Screen::DEVICE_BTS7690; _selectedItem=0; render();
}
String Application::controllerStatus() const {
    if(_stopAllPending) return " [Stopping]";
    if(_motorSavePending) return " [Saving]";
    if(_motorProfile.mode()==Mode::Recording) return " [REC]";
    if(_motorProfile.mode()==Mode::Playing) return " [PLAY]";
    if(_motorRunning) return " [RUN]";
    if(_motorDevice.state()==State::Fault) return " [Retrying]";
    if(_motorDevice.state()==State::Connecting) return " [Connecting]";
    if(_motorDevice.state()==State::Off) return " [Offline]";
    return " [Connected]";
}
String Application::controllerMotorLabel() const { return String("BTS7690")+controllerStatus(); }
void Application::updateControllerMenu() {
    // Redraw only when status changes, never poll or reconnect from a view.
    if(isControllerMenu() && _controllerLastView!=controllerStatus()+String(_motorDevice.status().dev5Power?"|1":"|0")) renderDevice();
}
void Application::renderDevice() {
    if(isControllerMenu()) {
        _controllerLastView=controllerStatus()+String(_motorDevice.status().dev5Power?"|1":"|0");
        if(_screen==Screen::DEVICES_MENU) {
            _display.drawList("DEVICES",{_stopAllPending?"Stopping all tasks...":"Stop all tasks",String("ESP-CLIENT-SFFHY")+controllerStatus()},_selectedItem,
                _stopAllNote.length()?_stopAllNote:String("Back keeps connection active"));
        } else {
            std::vector<String> items={controllerMotorLabel()};
            items.emplace_back(_motorDevice.state()==State::Off?"Connect":"Disconnect");
            if(_motorDevice.status().dev5Power) items.emplace_back("Dev5+4444");
            if(_selectedItem>=int(items.size())) _selectedItem=0;
            _display.drawList("ESP-CLIENT-SFFHY",items,_selectedItem,_motorDevice.message());
        }
        return;
    }
    if(_screen==Screen::DEVICE_DEV5 || _screen==Screen::DEVICE_DEV5_SUB) { renderDev5(); return; }
    if(_screen==Screen::DEVICE_PWM_FREQ) {
        std::vector<String> items;
        for(unsigned hz:PWM_FREQUENCIES) {
            String label=String(hz/1000)+" kHz";
            if(hz==BtsWire::DefaultPwmHz) label+=" (default)";
            if(hz==_motorPwmHz) label+=" [saved]";
            items.push_back(label);
        }
        _display.drawList("PWM FREQUENCY",items,_selectedItem,_motorNote.length()?_motorNote:String("Motor stopped; select to save")); return;
    }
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
        _display.drawList(_motorProfile.combined()?"REPLAY PWM + DEV5":"REPLAY RECORDING",{_motorProfile.mode()==Mode::Playing?"Stop replay":"Play once","Cancel"},_selectedItem,"");
    } else {
        std::vector<String> items={"Start motor","Stop motor",_motorProfile.mode()==Mode::Recording?"Stop & save recording":((_motorDevice.status().dev5Power && _motorDevice.status().buttonsReady)?"Record PWM + Dev5":"Record motor PWM"),
            "Replay recordings",String("Minimum speed: ")+String(_motorMinimum)+"%",String("Maximum speed: ")+String(_motorMaximum)+"%",_motorCompEnabled?"Load compensation: ON":"Load compensation: OFF",_motorDevice.status().nonce && !_motorDevice.frequencySupported()?String("PWM frequency: legacy fixed"):String("PWM frequency: ")+String(_motorPwmHz/1000)+" kHz"};
        items.emplace_back(_motorDevice.state()==State::Off?"Connect":"Disconnect");
        _display.drawList("BTS7690",items,_selectedItem,"");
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
    const unsigned level=live?(playing?(_motorProfile.combined()?_motorProfile.value():MotorScale::duty(_motorProfile.value(),_motorProfile.minimum(),st.cap,_motorProfile.legacy())):
        MotorScale::manualLevel(true,unsigned(_pot.percentage()),_motorMinimum,_motorMaximum)):0;
    const String pot=motorInputsValid()?String(_pot.percentage())+"%":"--";
    String first=String("Pot ")+pot+" Level "+String(level)+"% PWM "+String(st.actual)+"%";
    String second=_motorNote.length()?_motorNote:_motorDevice.message();
    if(_motorSavePending) second="Stopping before saving";
    else if(mode==Mode::Recording || playing) {
        const uint32_t t=_motorProfile.elapsed(now)/1000;
        second=String(playing?"PLAY ":"REC ")+String(t/60)+"m "+String(t%60)+"s";
        if(playing) second+=" / "+String(_motorProfile.duration()/1000)+"s";
        if(_motorProfile.combined()) second+=" + DEV5";
    } else if(mode==Mode::Prepared && _motorDevice.state()==State::Active && !_motorNote.length()) {
        second=_motorProfile.combined()?String("Start: ")+_motorProfile.initialDescription():String("Ready: ")+String(_motorProfile.duration()/1000)+"s; knob 0, Play";
    } else if(_screen==Screen::DEVICE_BTS7960 && _motorDevice.state()==State::Active && !_motorNote.length())
        second=_motorRunning?"Running - Stop motor to stop":"Stopped - knob 0, Start motor";
    if(_screen==Screen::DEVICE_BTS7960 && _motorDevice.frequencySupported() && !_motorDevice.frequencyConfirmed(_motorPwmHz) && !_motorRunning && mode==Mode::Idle)
        second=String("PWM pending: ")+String(st.pwmHz)+" -> "+String(_motorPwmHz)+" Hz";
    if(first==_motorLastStatus && second==_motorLastDetail) return;
    _motorLastStatus=first; _motorLastDetail=second; _display.drawDeviceStatus(first,second);
}

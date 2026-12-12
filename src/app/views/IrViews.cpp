#include "app/Application.h"
#include <SD_MMC.h>

namespace {
String joinPath(const String& folder,const String& name) {
    return (folder=="/" ? String("/") : folder+"/")+name;
}
String parentPath(const String& path) {
    const int p=path.lastIndexOf('/');
    return p<=0 ? String("/") : path.substring(0,p);
}
String basename(const String& path) { return path.substring(path.lastIndexOf('/')+1); }
}

void Application::showIrResult(const String& title, const String& body) {
    if (title.indexOf("FAILED")>=0 || title.indexOf("NOT READY")>=0 ||
        title.indexOf("NOT FOUND")>=0 || title.startsWith("INVALID")) signalTrackballError();
    _messageTitle=title; _messageBody=body; _screen=Screen::IR_RESULT; render();
}
void Application::finishIrRecording() {
    const unsigned count=_ir.capturedCount();
    const String name=_ir.recordingName();
    _ir.finishRecording();
    showIrResult(count?"IR COPIED":"NOTHING SAVED", count ?
        String("/IR/commands/")+name+"\nSelect or back to continue." : "No command captured.");
}
void Application::updateIr() {
    _ir.poll();
    if (_screen==Screen::IR_CAPTURE && _ir.captureFinished()) {
        if (_ir.captureSucceeded()) finishIrRecording();
        else { _ir.finishRecording(); showIrResult("COPY FAILED","Check SD and receiver; try again."); }
    }
    if (_screen==Screen::IR_REPLAY_WAIT && _ir.replayFinished()) {
        if (_ir.replaySucceeded()) {
            Serial0.println("[IR] Command transmitted");
            // Immediately return to the same button so another select repeats it.
            if (_irFromStorage && !_irCsv.length()) returnIrList();
            else {
                _ir.cancel();
                _screen=Screen::IR_REPLAY_LIST;
                _selectedItem=constrain(_irReturnSelection,0,irItemCount()-1);
                render(); // Keep cached page: avoid rescanning SD after each button.
            }
        } else showIrResult("RUN FAILED",_ir.replayError());
    }
}
void Application::openIrBrowser(const String& root,bool database) {
    _irFromStorage=false; _irDatabase=database; _irRoot=root; _irFolder=root; _irBrandLetter=0;
    _irCsv=""; _irOffset=0; _irReturnSelection=0;
    loadIrRecordings();
}
void Application::loadIrRecordings(char restoreLetter) {
    LoadingLedScope loading(*this);
    const auto progress=[this](){ updateTrackballLed(); };
    _irItems.clear(); _irDbItems.clear(); _irHasMore=false;
    if (_irCsv.length()) {
        if (!IRDatabase::list(_irCsv,_irOffset,IR_PAGE_SIZE,_irDbItems,_irHasMore,progress)) {
            _irCsv=""; _irOffset=_irFolderOffset; _irReturnSelection=_irFolderSelection;
            showIrResult("INVALID IRDB CSV","Expected functionname,protocol,device,subdevice,function");
            return;
        }
    } else if (_irDatabase && !_irFromStorage && _irFolder==_irRoot) {
        if (!_irBrandLetter) _ir.listBrandLetters(_irRoot,_irItems,progress);
        else _ir.listBrands(_irRoot,_irBrandLetter,_irItems,_irOffset,IR_PAGE_SIZE,_irHasMore,progress);
    } else _ir.listFiles(_irFolder,_irDatabase,_irItems,_irOffset,IR_PAGE_SIZE,_irHasMore,progress);
    if(restoreLetter) {
        for(size_t j=0;j<_irItems.size();++j)
            if(_irItems[j].length() && _irItems[j][0]==restoreLetter) { _irReturnSelection=j; break; }
    }
    _screen=Screen::IR_REPLAY_LIST;
    _selectedItem=constrain(_irReturnSelection,0,irItemCount()-1);
    render();
}
int Application::irItemCount() const {
    const int count=(_irCsv.length() ? _irDbItems.size() : _irItems.size())+
        (_irOffset>0?1:0)+(_irHasMore?1:0);
    return count?count:1;
}
void Application::startIrReplay(const String& path) {
    if (!_ir.beginReplayPath(path)) { showIrResult("RUN FAILED",_ir.replayError()); return; }
    _screen=Screen::IR_REPLAY_WAIT; render();
}
void Application::openIrFileFromStorage(const String& path,bool csv) {
    _irFromStorage=true; _irStorageSelection=_selectedItem;
    _irDatabase=csv; _irRoot=parentPath(path); _irFolder=_irRoot;
    _irCsv=csv?path:String(); _irOffset=0; _irFolderOffset=0;
    _irReturnSelection=0; _irFolderSelection=0;
    if (csv) loadIrRecordings();
    else startIrReplay(path);
}
void Application::returnIrList() {
    _ir.cancel();
    if (_irFromStorage && !_irCsv.length()) {
        _irFromStorage=false; _screen=Screen::SD_BROWSER;
        _selectedItem=_irStorageSelection; refreshDirectory(); render(); return;
    }
    if (_irMenuSelection==0 && !_irFromStorage && !_irCsv.length() && !_irFolder.length()) {
        _screen=Screen::IR_MENU; _selectedItem=0; render(); return;
    }
    loadIrRecordings();
}
void Application::selectIr() {
    switch (_screen) {
    case Screen::IR_MENU: {
        LoadingLedScope loading(*this);
        _irMenuSelection=_selectedItem; _irFromStorage=false;
        _irFolder=""; _irCsv=""; _irBrandLetter=0;
        if (!_storage.isMounted() && !_storage.begin()) {
            showIrResult("SD NOT READY","Insert a working SD card."); return;
        }
        if (_selectedItem==0) {
            _irMultiple=false;
            if (!_ir.beginRecording(false)) { showIrResult("IR NOT READY","Check receiver and SD."); return; }
            _screen=Screen::IR_CAPTURE; render();
        } else if (_selectedItem==1) {
            _storage.createDirectory("/IR"); _storage.createDirectory("/IR/commands");
            openIrBrowser("/IR/commands",false);
        } else if (_selectedItem==2) {
            if (!_storage.exists("/codes")) {
                _ir.invalidateBrandIndex();
                showIrResult("DATABASE NOT FOUND","Copy irdb codes folder to /codes on SD."); return;
            }
            openIrBrowser("/codes",true);
        } else if(_selectedItem==3) openIrBrowser("/",false);
        else {
            _ir.invalidateBrandIndex();
            if(!_storage.exists("/codes")) { showIrResult("DATABASE NOT FOUND","Copy irdb codes folder to /codes on SD."); return; }
            _irMenuSelection=2;
            openIrBrowser("/codes",true);
        }
        return;
    }
    case Screen::IR_REPLAY_LIST: {
        const int count=_irCsv.length()?_irDbItems.size():_irItems.size();
        if (_irOffset>0 && _selectedItem==count) {
            _irOffset=_irOffset>=IR_PAGE_SIZE?_irOffset-IR_PAGE_SIZE:0;
            _irReturnSelection=0; loadIrRecordings(); return;
        }
        if (_irHasMore && _selectedItem==count+(_irOffset>0?1:0)) {
            _irOffset+=IR_PAGE_SIZE; _irReturnSelection=0; loadIrRecordings(); return;
        }
        if (_selectedItem<0 || _selectedItem>=count) return;
        _irReturnSelection=_selectedItem;
        if (_irCsv.length()) {
            const auto& cmd=_irDbItems[_selectedItem];
            if (!_ir.beginDatabaseReplay(cmd)) { showIrResult("RUN FAILED",_ir.replayError()); return; }
            _screen=Screen::IR_REPLAY_WAIT; render(); return;
        }
        String name=_irItems[_selectedItem];
        if (_irDatabase && !_irFromStorage && _irFolder==_irRoot && !_irBrandLetter) {
            _irBrandLetter=name[0]; _irOffset=0; _irReturnSelection=0; loadIrRecordings(); return;
        }
        if (name.endsWith("/")) {
            name.remove(name.length()-1);
            _irFolder=joinPath(_irFolder,name); _irOffset=0; _irReturnSelection=0;
            loadIrRecordings();
        } else if (_irDatabase) {
            _irFolderOffset=_irOffset; _irFolderSelection=_selectedItem;
            _irCsv=joinPath(_irFolder,name); _irOffset=0; _irReturnSelection=0;
            loadIrRecordings();
        } else startIrReplay(joinPath(_irFolder,name));
        return;
    }
    case Screen::IR_RESULT:
        backIr(); return;
    default: return;
    }
}
void Application::backIr() {
    switch (_screen) {
    case Screen::IR_MENU: returnHome(); return;
    case Screen::IR_CAPTURE: finishIrRecording(); return;
    case Screen::IR_REPLAY_WAIT:
        _ir.cancel(); returnIrList(); return;
    case Screen::IR_RESULT:
        if (_irFromStorage || _irFolder.length()) { returnIrList(); return; }
        break;
    case Screen::IR_REPLAY_LIST:
        if (_irCsv.length()) {
            _irCsv="";
            if (_irFromStorage) { returnIrList(); return; }
            _irOffset=_irFolderOffset; _irReturnSelection=_irFolderSelection;
            loadIrRecordings(); return;
        }
        if (_irDatabase && !_irFromStorage && _irFolder==_irRoot && _irBrandLetter) {
            const char previous=_irBrandLetter;
            _irBrandLetter=0; _irOffset=0; _irReturnSelection=0;
            loadIrRecordings(previous); return;
        }
        if (_irFolder!=_irRoot) {
            _irFolder=parentPath(_irFolder); _irOffset=0; _irReturnSelection=0;
            loadIrRecordings(); return;
        }
        break;
    default: break;
    }
    _ir.cancel(); _screen=Screen::IR_MENU; _selectedItem=_irMenuSelection; render();
}
void Application::renderIr() {
    switch (_screen) {
    case Screen::IR_MENU:
        _display.drawList("IR",{"Copy IR","Run saved IR","Universal Remote","Run IR from SD folder","Refresh remote index"},
            _selectedItem,_ir.ready()?"IR RX/TX READY":"IR NOT READY"); break;
    case Screen::IR_CAPTURE:
        _display.drawMessage("COPY IR","Point remote at receiver.\nPress one button.\nAutomatically saves to SD.\nBack: cancel."); break;
    case Screen::IR_REPLAY_LIST: {
        std::vector<String> labels;
        if (_irCsv.length()) {
            for (const auto& cmd:_irDbItems)
                labels.push_back(cmd.name+(IRDatabase::supported(cmd)?"":" [unsupported]"));
        } else {
            for (const String& name:_irItems)
                labels.push_back(name.endsWith("/")?String("[DIR] ")+name:name);
        }
        if (_irOffset>0) labels.push_back("[<] Previous page");
        if (_irHasMore) labels.push_back("[>] Next page");
        const bool atIndex=_irDatabase && !_irFromStorage && _irFolder==_irRoot && !_irCsv.length();
        const String title=atIndex?(_irBrandLetter?String("BRANDS - ")+_irBrandLetter:String("SELECT LETTER")):
            (_irCsv.length()?"REMOTE BUTTONS":(_irDatabase?"UNIVERSAL IR":"RUN IR"));
        _display.drawList(title,labels,_selectedItem,labels.empty()?String("No matching files / buttons"):
            (atIndex?String("Select ")+(_irBrandLetter?"manufacturer":"initial letter"):
                (_irCsv.length()?basename(_irCsv):_irFolder)));
        break;
    }
    case Screen::IR_REPLAY_WAIT: _display.drawMessage("RUN IR","Transmitting..."); break;
    case Screen::IR_RESULT: _display.drawMessage(_messageTitle,_messageBody); break;
    default: break;
    }
}

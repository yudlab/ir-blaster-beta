#include "app/Application.h"

void Application::showIrResult(const String& title, const String& body) {
    _messageTitle = title;
    _messageBody = body;
    _screen = Screen::IR_RESULT;
    _selectedItem = 0;
    render();
}

void Application::finishIrRecording() {
    const unsigned count = _ir.capturedCount();
    const String name = _ir.recordingName();
    _ir.finishRecording();
    showIrResult(count ? "IR SAVED" : "NOTHING SAVED",
                 count ? name + "\nCommands: " + String(count) : String("No command captured."));
}

void Application::updateIr() {
    _ir.poll();
    if (_screen == Screen::IR_CAPTURE && _ir.captureFinished()) {
        if (_irMultiple) {
            _screen = Screen::IR_MULTI_NEXT;
            _selectedItem = 0;
            render();
        } else if (_ir.captureSucceeded()) {
            finishIrRecording();
        } else {
            _ir.finishRecording();
            showIrResult("SAVE FAILED", "Check receiver and SD card. Try again.");
        }
    }
    if (_screen == Screen::IR_REPLAY_WAIT && _ir.replayFinished()) {
        showIrResult(_ir.replaySucceeded() ? "REPLAY COMPLETE" : "REPLAY FAILED",
                     String("Commands transmitted: ") + String(_ir.replayedCount()));
    }
}

void Application::loadIrRecordings() {
    _ir.listRecordings(_irItems, _irOffset, IR_PAGE_SIZE, &_irHasMore);
    _screen = Screen::IR_REPLAY_LIST;
    _selectedItem = 0;
    render();
}

int Application::irItemCount() const {
    const int count = static_cast<int>(_irItems.size()) +
        (_irOffset > 0 ? 1 : 0) + (_irHasMore ? 1 : 0);
    return count ? count : 1;
}

void Application::selectIr() {
    switch (_screen) {
        case Screen::IR_MENU:
            _irMenuSelection = _selectedItem;
            if (!_storage.isMounted() && !_storage.begin()) {
                showIrResult("SD NOT READY", "Insert a working SD card.");
                return;
            }
            if (_selectedItem == 2) {
                _irOffset = 0;
                loadIrRecordings();
                return;
            }
            _irMultiple = _selectedItem == 1;
            if (!_ir.beginRecording(_irMultiple)) {
                showIrResult("IR NOT READY", "Check receiver and SD card.");
                return;
            }
            _screen = Screen::IR_CAPTURE;
            _selectedItem = 0;
            render();
            return;
        case Screen::IR_MULTI_NEXT:
            if (_selectedItem == 1) {
                finishIrRecording();
            } else if (_ir.captureNext()) {
                _screen = Screen::IR_CAPTURE;
                _selectedItem = 0;
                render();
            } else {
                _ir.finishRecording();
                showIrResult("CAPTURE UNAVAILABLE", "Previous captures remain saved.");
            }
            return;
        case Screen::IR_REPLAY_LIST: {
            const int count = static_cast<int>(_irItems.size());
            if (_irOffset > 0 && _selectedItem == count) {
                _irOffset = _irOffset >= IR_PAGE_SIZE ? _irOffset - IR_PAGE_SIZE : 0;
                loadIrRecordings();
            } else if (_irHasMore && _selectedItem == count + (_irOffset > 0 ? 1 : 0)) {
                _irOffset += IR_PAGE_SIZE;
                loadIrRecordings();
            } else if (_selectedItem >= 0 && _selectedItem < count) {
                if (!_ir.beginReplay(_irItems[_selectedItem])) {
                    showIrResult("REPLAY FAILED", "Could not open recording or IR not ready.");
                    return;
                }
                _screen = Screen::IR_REPLAY_WAIT;
                render();
            }
            return;
        }
        case Screen::IR_RESULT:
            backIr();
            return;
        default: return;
    }
}

void Application::backIr() {
    switch (_screen) {
        case Screen::IR_MENU:
            returnHome();
            return;
        case Screen::IR_CAPTURE:
        case Screen::IR_MULTI_NEXT:
            finishIrRecording(); // Retain all successfully saved commands.
            return;
        case Screen::IR_REPLAY_WAIT:
            _ir.cancel();
            showIrResult("REPLAY STOPPED", String("Commands transmitted: ") + String(_ir.replayedCount()));
            return;
        case Screen::IR_RESULT:
            if (_irMenuSelection == 2 && _storage.isMounted()) {
                loadIrRecordings();
                return;
            }
            break;
        default: break;
    }
    _ir.cancel();
    _screen = Screen::IR_MENU;
    _selectedItem = _irMenuSelection;
    render();
}

void Application::renderIr() {
    switch (_screen) {
        case Screen::IR_MENU:
            _display.drawList("IR", {"Save IR Command", "Save Multiple Commands", "Replay IR Commands"},
                              _selectedItem, _ir.ready() ? "IR RX/TX READY" : "IR NOT READY");
            break;
        case Screen::IR_CAPTURE:
            _display.drawMessage(_irMultiple ? "SAVE MULTIPLE" : "SAVE IR COMMAND",
                String("Command ") + String(_ir.capturedCount() + 1) +
                "\nPoint remote at receiver.\nPress remote button once.\nBack: finish / cancel.");
            break;
        case Screen::IR_MULTI_NEXT:
            _display.drawList(_ir.captureSucceeded() ? "COMMAND SAVED" : "CAPTURE FAILED",
                              {_ir.captureSucceeded() ? "Capture next command" : "Retry capture", "Finish"},
                              _selectedItem, String("Saved: ") + String(_ir.capturedCount()));
            break;
        case Screen::IR_REPLAY_LIST: {
            std::vector<String> labels = _irItems;
            for (String& name : labels) if (name.endsWith(".ir")) name.remove(name.length() - 3);
            if (_irOffset > 0) labels.emplace_back("[<] Previous page");
            if (_irHasMore) labels.emplace_back("[>] Next page");
            _display.drawList("REPLAY IR COMMANDS", labels, _selectedItem,
                              labels.empty() ? "No recordings yet" : "Select to transmit");
            break;
        }
        case Screen::IR_REPLAY_WAIT:
            _display.drawMessage("REPLAYING IR", "Sending saved commands...\nBack: stop replay.");
            break;
        case Screen::IR_RESULT:
            _display.drawMessage(_messageTitle, _messageBody);
            break;
        default: break;
    }
}

#include "app/Application.h"

void Application::updateIr() {
    _ir.poll();
    if (_screen == Screen::IR_COPY_WAIT && _ir.captureFinished()) {
        static const char* buttons[] = {"Power", "Volume_Up", "Volume_Down", "Mute"};
        if (!_ir.lastCaptureSucceeded()) {
            _messageTitle = "COPY CAPTURE FAILED";
            _messageBody = _ir.lastCaptureLabel() + "\nCheck receiver and try again.";
            _ir.cancelScreenLearn();
            _screen = Screen::IR_STATUS;
        } else if (++_copyButtonIndex < 4) {
            _ir.beginCopyCapture(buttons[_copyButtonIndex]);
            render();
        } else {
            const bool found = _ir.identifyCopiedRemote(_copyModelPath, _copyMatchedButtons);
            if (found) {
                _messageTitle = "REMOTE MATCH";
                _messageBody = _copyModelPath.substring(_copyModelPath.lastIndexOf('/') + 1) +
                    "\nMatched " + String(_copyMatchedButtons) + "/4 buttons.\nSelect to confirm.";
                _screen = Screen::IR_COPY_MATCH;
            } else {
                _messageTitle = "NO MODEL MATCH";
                _messageBody = "Captures saved as " + _ir.copiedRemoteName() +
                    "\nNo reliable database match was found.";
                _screen = Screen::IR_STATUS;
            }
        }
        _selectedItem = 0;
        render();
    }
    if (_screen == Screen::IR_SAVE_WAIT && _ir.captureFinished()) {
        _messageTitle = _ir.lastCaptureSucceeded() ? "IR SAVED" : "IR SAVE FAILED";
        _messageBody = _ir.lastCaptureSucceeded()
            ? _ir.lastCaptureLabel() + "\nSaved to SD card."
            : _ir.lastCaptureLabel() + "\nCheck receiver and SD card.";
        _screen = Screen::IR_STATUS;
        _selectedItem = 0;
        render();
    }
}

void Application::selectIr() {
    if (_screen == Screen::IR_MENU) {
        if (!_storage.isMounted() && !_storage.begin()) {
            _messageTitle = "SD NOT READY";
            _messageBody = "Insert a working SD card.";
            _screen = Screen::IR_STATUS;
            render();
            return;
        }
        if (_selectedItem == 0) {
            _ir.listSavedRemotes(_irItems);
            _irItems.push_back(" [ New remote ]");
            _screen = Screen::IR_SAVE_TARGET;
        } else if (_selectedItem == 1) {
            _ir.listCopyBrands(_irItems);
            _screen = Screen::IR_COPY_BRANDS;
        } else if (_selectedItem == 2) {
            _universalLevel = 0;
            _universalOffset = 0;
            _ir.listUniversalBrands(_irItems, _universalOffset,
                                    UNIVERSAL_PAGE_SIZE, &_universalHasMore);
            _screen = Screen::IR_UNIVERSAL;
        } else if (_selectedItem == 3) {
            _ir.listShortcuts(_irItems);
            _screen = Screen::IR_SHORTCUTS;
        } else if (_selectedItem == 4) {
            _screen = Screen::IR_RUN_SOURCE;
        } else {
            _ir.listScripts(_irItems);
            _screen = Screen::IR_SCRIPTS;
        }
        _selectedItem = 0;
        render();
        return;
    }


    if (_screen == Screen::IR_COPY_BRANDS) {
        if (_irItems.empty() || !_ir.beginCopyBrand(_irItems[_selectedItem])) {
            _messageTitle = "COPY UNAVAILABLE";
            _messageBody = "Could not open the selected brand folder.";
            _screen = Screen::IR_STATUS;
        } else {
            static const char* buttons[] = {"Power", "Volume_Up", "Volume_Down", "Mute"};
            _copyButtonIndex = 0;
            if (_ir.beginCopyCapture(buttons[0])) _screen = Screen::IR_COPY_WAIT;
            else {
                _messageTitle = "RECEIVER NOT READY";
                _messageBody = "Could not start IR capture.";
                _screen = Screen::IR_STATUS;
            }
        }
        _selectedItem = 0;
        render();
        return;
    }
    if (_screen == Screen::IR_COPY_MATCH) {
        if (_selectedItem == 0) {
            const bool ok = _ir.addCopiedModelShortcuts(_copyModelPath);
            _messageTitle = ok ? "REMOTE SHORTCUTS ADDED" : "SHORTCUT SAVE FAILED";
            _messageBody = "Matched " + String(_copyMatchedButtons) + " captured buttons.";
        } else {
            _messageTitle = "MATCH REJECTED";
            _messageBody = "Original captures remain saved as " + _ir.copiedRemoteName();
        }
        _screen = Screen::IR_STATUS;
        _selectedItem = 0;
        render();
        return;
    }
    if (_screen == Screen::IR_COPY_WAIT) return;

    if (_screen == Screen::IR_RUN_SOURCE) {
        if (_selectedItem == 0) {
            _ir.listSavedRemotes(_irItems);
            _screen = Screen::IR_SAVED_REMOTES;
        } else {
            _ir.listDatabaseCodes(_irItems);
            _screen = Screen::IR_DATABASE;
        }
        _selectedItem = 0;
        render();
        return;
    }

    if (_screen == Screen::IR_SAVE_TARGET) {
        String remote;
        if (_selectedItem >= static_cast<int>(_irItems.size()) - 1) remote = _ir.nextRemoteName();
        else remote = _irItems[_selectedItem];
        _ir.beginScreenLearn(remote);
        _screen = _ir.captureFinished() ? Screen::IR_STATUS : Screen::IR_SAVE_WAIT;
        if (_screen == Screen::IR_STATUS) {
            _messageTitle = "IR SAVE FAILED";
            _messageBody = _ir.lastCaptureLabel();
        }
        _selectedItem = 0;
        render();
        return;
    }

    if (_screen == Screen::IR_SAVED_REMOTES) {
        if (_irItems.empty()) {
            _messageTitle = "NO SAVED REMOTES";
            _messageBody = "Record a remote first.";
            _screen = Screen::IR_STATUS;
            render();
            return;
        }
        _selectedRemote = _irItems[_selectedItem];
        _ir.listSavedButtons(_selectedRemote, _irItems);
        _selectedItem = 0;
        _screen = Screen::IR_SAVED_BUTTONS;
        render();
        return;
    }

    if (_screen == Screen::IR_SAVED_BUTTONS) {
        if (_irItems.empty()) {
            _messageTitle = "NO BUTTONS";
            _messageBody = "This remote has no saved buttons.";
            _screen = Screen::IR_STATUS;
            render();
            return;
        }
        _selectedButton = _irItems[_selectedItem];
        _buttonActionIsUniversal = false;
        _irItems = {"Send now", "Add to Remote Shortcuts"};
        _selectedItem = 0;
        _screen = Screen::IR_BUTTON_ACTION;
        render();
        return;
    }

    if (_screen == Screen::IR_UNIVERSAL) {
        const size_t itemCount = _irItems.size();
        const int previousPageIndex = static_cast<int>(itemCount);
        const int nextPageIndex = previousPageIndex + (_universalOffset > 0 ? 1 : 0);

        bool pageChanged = false;
        if (_universalOffset > 0 && _selectedItem == previousPageIndex) {
            _universalOffset = _universalOffset > UNIVERSAL_PAGE_SIZE
                ? _universalOffset - UNIVERSAL_PAGE_SIZE : 0;
            pageChanged = true;
        } else if (_universalHasMore && _selectedItem == nextPageIndex) {
            _universalOffset += UNIVERSAL_PAGE_SIZE;
            pageChanged = true;
        }

        if (pageChanged) {
            if (_universalLevel == 0) {
                _ir.listUniversalBrands(_irItems, _universalOffset,
                                        UNIVERSAL_PAGE_SIZE, &_universalHasMore);
            } else if (_universalLevel == 1) {
                _ir.listUniversalCategories(_universalBrand, _irItems, _universalOffset,
                                            UNIVERSAL_PAGE_SIZE, &_universalHasMore);
            } else if (_universalLevel == 2) {
                _ir.listUniversalFiles(_universalBrand, _universalCategory, _irItems,
                                       _universalOffset, UNIVERSAL_PAGE_SIZE,
                                       &_universalHasMore);
            } else {
                _ir.listUniversalButtons(_universalCsvPath, _irItems, _universalOffset,
                                         UNIVERSAL_PAGE_SIZE, &_universalHasMore);
            }
            _selectedItem = 0;
            render();
            return;
        }

        {
            if (_irItems.empty() || _selectedItem < 0 ||
                static_cast<size_t>(_selectedItem) >= itemCount) {
                _messageTitle = "NO IRDB DATA";
                _messageBody = "No entries here. Check the /codes folder on the SD card.";
                _screen = Screen::IR_STATUS;
                render();
                return;
            }

            if (_universalLevel == 0) {
                _universalBrand = _irItems[_selectedItem];
                _universalOffset = 0;
                _ir.listUniversalCategories(_universalBrand, _irItems,
                                            _universalOffset, UNIVERSAL_PAGE_SIZE,
                                            &_universalHasMore);
                _universalLevel = 1;
            } else if (_universalLevel == 1) {
                _universalCategory = _irItems[_selectedItem];
                _universalOffset = 0;
                _ir.listUniversalFiles(_universalBrand, _universalCategory, _irItems,
                                       _universalOffset, UNIVERSAL_PAGE_SIZE,
                                       &_universalHasMore);
                _universalLevel = 2;
            } else if (_universalLevel == 2) {
                _universalFile = _irItems[_selectedItem];
                _universalCsvPath = "/codes/" + _universalBrand + "/" +
                                    _universalCategory + "/" + _universalFile + ".csv";
                _universalOffset = 0;
                _ir.listUniversalButtons(_universalCsvPath, _irItems,
                                         _universalOffset, UNIVERSAL_PAGE_SIZE,
                                         &_universalHasMore);
                _universalLevel = 3;
            } else {
                _selectedUniversalRow = _universalOffset + static_cast<size_t>(_selectedItem);
                _selectedUniversalLabel = _irItems[_selectedItem];
                _buttonActionIsUniversal = true;
                _irItems = {"Send now", "Add to Remote Shortcuts"};
                _selectedItem = 0;
                _screen = Screen::IR_BUTTON_ACTION;
                render();
                return;
            }
        }
        _selectedItem = 0;
        render();
        return;
    }

    if (_screen == Screen::IR_BUTTON_ACTION) {
        const bool sendNow = (_selectedItem == 0);
        bool ok = false;
        if (_buttonActionIsUniversal) {
            if (sendNow) ok = _ir.sendUniversalButton(_universalCsvPath, _selectedUniversalRow);
            else ok = _ir.addUniversalShortcut(_universalCsvPath, _selectedUniversalRow,
                                               _selectedUniversalLabel);
        } else {
            if (sendNow) ok = _ir.sendSavedButton(_selectedRemote, _selectedButton);
            else ok = _ir.addCustomShortcut(_selectedRemote, _selectedButton);
        }
        _messageTitle = sendNow ? (ok ? "IR SENT" : "IR SEND FAILED")
                                : (ok ? "SHORTCUT SAVED" : "SHORTCUT SAVE FAILED");
        _messageBody = _buttonActionIsUniversal ? _selectedUniversalLabel
                                                : _selectedRemote + " " + _selectedButton;
        _screen = Screen::IR_STATUS;
        _selectedItem = 0;
        render();
        return;
    }

    if (_screen == Screen::IR_SHORTCUTS) {
        if (_irItems.empty()) {
            _messageTitle = "NO SHORTCUTS";
            _messageBody = "Add a button using Universal Remote or a saved remote.";
            _screen = Screen::IR_STATUS;
            render();
            return;
        }
        const String label = _irItems[_selectedItem];
        const bool ok = _ir.sendShortcut(static_cast<size_t>(_selectedItem));
        _messageTitle = ok ? "SHORTCUT SENT" : "SHORTCUT FAILED";
        _messageBody = label;
        _screen = Screen::IR_STATUS;
        render();
        return;
    }

    if (_screen == Screen::IR_DATABASE) {
        if (_irItems.empty()) {
            _messageTitle = "DATABASE EMPTY";
            _messageBody = "Put compatible .ir files in /IR/database on the SD card.";
            _screen = Screen::IR_STATUS;
            render();
            return;
        }
        const String code = _irItems[_selectedItem];
        const bool ok = _ir.sendDatabaseCode(String("/IR/database/") + code);
        _messageTitle = ok ? "DATABASE CODE SENT" : "SEND FAILED";
        _messageBody = code;
        _screen = Screen::IR_STATUS;
        render();
        return;
    }

    if (_screen == Screen::IR_SCRIPTS) {
        if (_irItems.empty()) {
            _messageTitle = "NO SCRIPTS";
            _messageBody = "No saved scripts found on SD.";
            _screen = Screen::IR_STATUS;
            render();
            return;
        }
        const String name = _irItems[_selectedItem];
        _ir.runSavedScript(name);
        _messageTitle = "SCRIPT FINISHED";
        _messageBody = name;
        _screen = Screen::IR_STATUS;
        render();
        return;
    }

    if (_screen == Screen::IR_STATUS) {
        _screen = Screen::IR_MENU;
        _selectedItem = 0;
        render();
        return;
    }
    if (_screen == Screen::IR_SAVE_WAIT) return;
}

void Application::backIr() {
    if (_screen == Screen::IR_STATUS || _screen == Screen::IR_SAVE_WAIT || _screen == Screen::IR_COPY_WAIT) {
        if (_screen == Screen::IR_SAVE_WAIT || _screen == Screen::IR_COPY_WAIT) _ir.cancelScreenLearn();
        _screen = Screen::IR_MENU;
        _selectedItem = 0;
        render();
        return;
    }
    if (_screen == Screen::IR_BUTTON_ACTION) {
        if (_buttonActionIsUniversal) {
            _ir.listUniversalButtons(_universalCsvPath, _irItems,
                                     _universalOffset, UNIVERSAL_PAGE_SIZE,
                                     &_universalHasMore);
            _screen = Screen::IR_UNIVERSAL;
        } else {
            _ir.listSavedButtons(_selectedRemote, _irItems);
            _screen = Screen::IR_SAVED_BUTTONS;
        }
        _selectedItem = 0;
        render();
        return;
    }
    if (_screen == Screen::IR_SAVED_BUTTONS) {
        _ir.listSavedRemotes(_irItems);
        _screen = Screen::IR_SAVED_REMOTES;
        _selectedItem = 0;
        render();
        return;
    }
    if (_screen == Screen::IR_UNIVERSAL) {
        _universalOffset = 0;
        if (_universalLevel == 3) {
            _ir.listUniversalFiles(_universalBrand, _universalCategory, _irItems,
                                   0, UNIVERSAL_PAGE_SIZE, &_universalHasMore);
            _universalLevel = 2;
        } else if (_universalLevel == 2) {
            _ir.listUniversalCategories(_universalBrand, _irItems,
                                        0, UNIVERSAL_PAGE_SIZE, &_universalHasMore);
            _universalLevel = 1;
        } else if (_universalLevel == 1) {
            _ir.listUniversalBrands(_irItems, 0, UNIVERSAL_PAGE_SIZE, &_universalHasMore);
            _universalLevel = 0;
        } else {
            _screen = Screen::IR_MENU;
            _selectedItem = 2;
        }
        _selectedItem = (_screen == Screen::IR_MENU) ? 2 : 0;
        render();
        return;
    }
    if (_screen == Screen::IR_SHORTCUTS) {
        _screen = Screen::IR_MENU;
        _selectedItem = 3;
        render();
        return;
    }
    if (_screen == Screen::IR_COPY_BRANDS || _screen == Screen::IR_COPY_MATCH) { _screen = Screen::IR_MENU; _selectedItem = 1; render(); return; }
    if (_screen == Screen::IR_RUN_SOURCE || _screen == Screen::IR_SAVE_TARGET || _screen == Screen::IR_SAVED_REMOTES || _screen == Screen::IR_DATABASE ||
        _screen == Screen::IR_SCRIPTS) {
        _screen = Screen::IR_MENU;
        _selectedItem = 0;
        render();
        return;
    }
    if (_screen == Screen::IR_MENU) { returnHome(); return; }
}

void Application::renderIr() {
    switch (_screen) {
        case Screen::IR_MENU: {
            const std::vector<String> items = {"Save IR", "Copy a Remote", "Universal Remote", "Remote Shortcuts", "Run IR Code", "Scripts"};
            _display.drawList("IR", items, _selectedItem, _ir.ready() ? "IR RX/TX READY" : "IR HARDWARE NOT READY");
            break;
        }
        case Screen::IR_COPY_BRANDS:
            _display.drawList("COPY REMOTE: BRAND", _irItems, _selectedItem, "Only this brand will be scanned");
            break;
        case Screen::IR_COPY_WAIT: {
            static const char* labels[] = {"Power", "Volume +", "Volume -", "Mute"};
            _display.drawMessage("COPY REMOTE", String("Capture ") + labels[_copyButtonIndex] +
                "\nPoint the original remote at the receiver.\nPress the requested button once.");
            break;
        }
        case Screen::IR_COPY_MATCH:
            _display.drawList("CONFIRM REMOTE", std::vector<String>{"Add model shortcuts", "Reject match"},
                              _selectedItem, "Verify model before saving");
            break;
        case Screen::IR_RUN_SOURCE: {
            const std::vector<String> sources = {"Saved on SD", "IR Database"};
            _display.drawList("RUN IR CODE", sources, _selectedItem, "Choose code source");
            break;
        }
        case Screen::IR_SAVE_TARGET:
            _display.drawList("SAVE IR TO", _irItems, _selectedItem, "Choose remote or New remote");
            break;
        case Screen::IR_SAVE_WAIT:
            _display.drawMessage("RECORD IR", "Point remote at receiver.\nPress the remote button once.\nSaving to selected remote on SD...");
            break;
        case Screen::IR_STATUS:
            _display.drawMessage(_messageTitle, _messageBody);
            break;
        case Screen::IR_SAVED_REMOTES:
            _display.drawList("SAVED REMOTES", _irItems, _selectedItem, _irItems.empty() ? "No saved remotes" : "Select a remote");
            break;
        case Screen::IR_SAVED_BUTTONS:
            _display.drawList(_selectedRemote, _irItems, _selectedItem, _irItems.empty() ? "No saved buttons" : "Select to transmit");
            break;
        case Screen::IR_UNIVERSAL: {
            const String title = _universalLevel == 0 ? "IRDB BRANDS" :
                                 _universalLevel == 1 ? _universalBrand :
                                 _universalLevel == 2 ? _universalCategory : _universalFile;
            const String footer = _universalLevel == 0 ? "Browse /codes by brand" :
                                  _universalLevel == 1 ? "Choose device category" :
                                  _universalLevel == 2 ? "Choose CSV code set" : "Select a button";
            std::vector<String> labels = _irItems;
            if (_universalOffset > 0) labels.emplace_back("[<] Previous page");
            if (_universalHasMore) labels.emplace_back("[>] Next page");
            _display.drawList(title, labels, _selectedItem, footer);
            break;
        }
        case Screen::IR_BUTTON_ACTION:
            _display.drawList("BUTTON ACTION", _irItems, _selectedItem, "Send or add shortcut");
            break;
        case Screen::IR_SHORTCUTS:
            _display.drawList("REMOTE SHORTCUTS", _irItems, _selectedItem,
                              _irItems.empty() ? "No saved shortcuts" : "Select to transmit");
            break;
        case Screen::IR_DATABASE:
            _display.drawList("IR DATABASE", _irItems, _selectedItem, _irItems.empty() ? "Add .ir files to /IR/database" : "Select code to transmit");
            break;
        case Screen::IR_SCRIPTS:
            _display.drawList("IR SCRIPTS", _irItems, _selectedItem, _irItems.empty() ? "No saved scripts" : "Select script to run");
            break;
        default: break;
    }
}

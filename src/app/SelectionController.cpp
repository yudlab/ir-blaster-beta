#include "Application.h"
#include "config.h"

namespace {
constexpr int MOUSE_SENSITIVITY_LEVELS = 4;
}

void Application::select() {
    _whiteBlinkRemaining = 3;
    _whiteLedOn = true;
    setTrackballLed(3, true);
    _whiteBlinkNextAt = millis() + 65;
    if (_screen == Screen::HOME) { openHomeItem(); return; }
    if (_screen == Screen::MOUSE_MENU) {
        if (_selectedItem == 0) {
            _mouseMode = true;
            _mouseButtonActive = false;
            _mouseFilteredVelocityX = _mouseFilteredVelocityY = 0.0f;
            _mouseRemainderX = _mouseRemainderY = 0.0f;
            _lastMouseFilterAt = millis();
            _screen = Screen::MOUSE_MODE;
            Serial0.println("[USB] Mouse Mode active; trackball controls pointer");
        } else {
            _screen = Screen::MOUSE_SENSITIVITY;
            _selectedItem = _mouseSensitivity;
        }
        render();
        return;
    }
    if (_screen == Screen::KEYBOARD_MENU) {
        if (_selectedItem == 0) {
            _messageTitle = "USB KEYBOARD";
            _messageBody = "USB HID keyboard ready.\nChoose a file to type or run.";
            _screen = Screen::MESSAGE;
        } else {
            loadKeyboardFiles();
            _screen = Screen::KEYBOARD_FILES;
            _selectedItem = 0;
        }
        render();
        return;
    }
    if (_screen == Screen::KEYBOARD_FILES) {
        if (_keyboardFiles.empty()) {
            _messageTitle = "NO KEYBOARD FILES";
            _messageBody = "Add .txt or .kbd files to /KEYBOARD on SD.";
            _screen = Screen::MESSAGE;
        } else runKeyboardFile(_keyboardFiles[_selectedItem].path);
        render();
        return;
    }
    if (_screen == Screen::MOUSE_SENSITIVITY) {
        _mouseSensitivity = constrain(_selectedItem, 0, MOUSE_SENSITIVITY_LEVELS - 1);
        saveMouseSettings();
        _screen = Screen::MOUSE_MENU;
        _selectedItem = 1;
        Serial0.printf("[MOUSE] Sensitivity set to level %d\n", _mouseSensitivity + 1);
        render();
        return;
    }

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

    if (_screen == Screen::SD_TOOLBOX) { runSDAction(_selectedItem); return; }
    if (_screen == Screen::SD_BROWSER) { _selectedFile = _selectedItem; openSelectedFile(); return; }
    if (_screen == Screen::SD_DELETE_CONFIRM) {
        if (_selectedItem == 1 && _storage.remove(_pendingDeletePath))
            showResult("FILE DELETED", _pendingDeletePath);
        else showResult("DELETE CANCELLED", "No file was deleted.");
        return;
    }
    if (_screen == Screen::SD_FORMAT_CONFIRM) {
        if (_selectedItem == 1) {
            String report;
            const bool ok = _storage.formatCard(report);
            showResult(ok ? "FORMAT COMPLETE" : "FORMAT FAILED", report);
        } else {
            _screen = Screen::SD_TOOLBOX;
            _selectedItem = 0;
            render();
        }
        return;
    }
    if (_screen == Screen::IMAGE_VIEWER) { back(); return; }
    if (_screen == Screen::SD_RESULT || _screen == Screen::SD_INFO ||
        _screen == Screen::SYSTEM_INFO || _screen == Screen::MESSAGE) {
        if (_screen == Screen::SD_RESULT) {
            _screen = _resultReturnScreen;
            _selectedItem = _resultReturnSelection;
            if (_screen == Screen::SD_BROWSER) refreshDirectory();
            render();
        } else if (_screen == Screen::SD_INFO) {
            _screen = Screen::SD_TOOLBOX;
            _selectedItem = 0;
            render();
        } else returnHome();
    }
}

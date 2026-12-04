#include "app/Application.h"
#include "app/components/ScreenComponents.h"
#include <SD_MMC.h>

void Application::render() {
    switch (_screen) {
        case Screen::HOME:
            _display.drawHome(_selectedItem, _storage.isMounted() ? "SD card mounted" : "SD card not mounted");
            break;
        case Screen::MOUSE_MENU: {
            const std::vector<String> items = {"USB Mouse", "Mouse Sensitivity"};
            ScreenComponents::list(_display, "MOUSE", items, _selectedItem, "Configure USB pointer");
            break;
        }
        case Screen::MOUSE_MODE:
            ScreenComponents::message(_display, "MOUSE MODE",
                "USB HID mouse active.\nMove trackball to move pointer.\nBOOT: left click / drag.\nHold BOOT 1.5s: exit.");
            break;
        case Screen::KEYBOARD_MENU: {
            const std::vector<String> items = {"USB Keyboard Ready", "Keyboard Scripts / Text Files"};
            ScreenComponents::list(_display, "KEYBOARD", items, _selectedItem, "USB OTG HID keyboard");
            break;
        }
        case Screen::KEYBOARD_FILES: {
            std::vector<String> labels;
            for (const StorageEntry& entry : _keyboardFiles) labels.push_back(entry.name);
            ScreenComponents::list(_display, "KEYBOARD FILES", labels, _selectedItem,
                              "TXT: type text  KBD: run commands");
            break;
        }
        case Screen::MOUSE_SENSITIVITY: {
            const std::vector<String> levels = {
                "Slow", "Normal", "Fast (default)", "Very Fast"
            };
            ScreenComponents::list(_display, "MOUSE SENSITIVITY", levels, _selectedItem,
                              "Select pointer speed");
            break;
        }
        case Screen::IR_MENU: {
            const std::vector<String> items = {"Save IR", "Copy a Remote", "Universal Remote", "Remote Shortcuts", "Run IR Code", "Scripts"};
            ScreenComponents::list(_display, "IR", items, _selectedItem, _ir.ready() ? "IR RX/TX READY" : "IR HARDWARE NOT READY");
            break;
        }
        case Screen::IR_COPY_BRANDS:
            ScreenComponents::list(_display, "COPY REMOTE: BRAND", _irItems, _selectedItem, "Only this brand will be scanned");
            break;
        case Screen::IR_COPY_WAIT: {
            static const char* labels[] = {"Power", "Volume +", "Volume -", "Mute"};
            ScreenComponents::message(_display, "COPY REMOTE", String("Capture ") + labels[_copyButtonIndex] +
                "\nPoint the original remote at the receiver.\nPress the requested button once.");
            break;
        }
        case Screen::IR_COPY_MATCH:
            ScreenComponents::list(_display, "CONFIRM REMOTE", std::vector<String>{"Add model shortcuts", "Reject match"},
                              _selectedItem, "Verify model before saving");
            break;
        case Screen::IR_RUN_SOURCE: {
            const std::vector<String> sources = {"Saved on SD", "IR Database"};
            ScreenComponents::list(_display, "RUN IR CODE", sources, _selectedItem, "Choose code source");
            break;
        }
        case Screen::IR_SAVE_TARGET:
            ScreenComponents::list(_display, "SAVE IR TO", _irItems, _selectedItem, "Choose remote or New remote");
            break;
        case Screen::IR_SAVE_WAIT:
            ScreenComponents::message(_display, "RECORD IR", "Point remote at receiver.\nPress the remote button once.\nSaving to selected remote on SD...");
            break;
        case Screen::IR_STATUS:
            ScreenComponents::message(_display, _messageTitle, _messageBody);
            break;
        case Screen::IR_SAVED_REMOTES:
            ScreenComponents::list(_display, "SAVED REMOTES", _irItems, _selectedItem, _irItems.empty() ? "No saved remotes" : "Select a remote");
            break;
        case Screen::IR_SAVED_BUTTONS:
            ScreenComponents::list(_display, _selectedRemote, _irItems, _selectedItem, _irItems.empty() ? "No saved buttons" : "Select to transmit");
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
            ScreenComponents::list(_display, title, labels, _selectedItem, footer);
            break;
        }
        case Screen::IR_BUTTON_ACTION:
            ScreenComponents::list(_display, "BUTTON ACTION", _irItems, _selectedItem, "Send or add shortcut");
            break;
        case Screen::IR_SHORTCUTS:
            ScreenComponents::list(_display, "REMOTE SHORTCUTS", _irItems, _selectedItem,
                              _irItems.empty() ? "No saved shortcuts" : "Select to transmit");
            break;
        case Screen::IR_DATABASE:
            ScreenComponents::list(_display, "IR DATABASE", _irItems, _selectedItem, _irItems.empty() ? "Add .ir files to /IR/database" : "Select code to transmit");
            break;
        case Screen::IR_SCRIPTS:
            ScreenComponents::list(_display, "IR SCRIPTS", _irItems, _selectedItem, _irItems.empty() ? "No saved scripts" : "Select script to run");
            break;
        case Screen::SD_TOOLBOX: {
            const std::vector<String> items = {
                "File Manager", "Card Information", "Speed Test",
                "Card Integrity Test", "Format SD Card", "Refresh / Remount"
            };
            ScreenComponents::list(_display, "SD TOOLBOX", items, _selectedItem,
                _storage.isMounted() ? "SD READY  " + String(_storage.freeBytes() / 1024 / 1024) + " MB free"
                                     : "SD NOT MOUNTED");
            break;
        }
        case Screen::SD_BROWSER: {
            std::vector<String> labels;
            labels.push_back(_currentPath == "/" ? "[ROOT] Open / status" : "[..] Parent directory");
            for (const StorageEntry& entry : _directoryEntries)
                labels.push_back(String(entry.isDirectory ? "[DIR] " : "[FILE] ") + entry.name);
            labels.push_back("[+] Create folder");
            labels.push_back("[-] Delete last listed item");
            labels.push_back("[R] Rename last listed item");
            if (_directoryOffset > 0) labels.push_back("[<] Previous page");
            if (_directoryHasMore) labels.push_back("[>] Next page");
            const String directoryStatus = _directoryEntries.empty()
                ? "EMPTY  " + _currentPath
                : String(_directoryOffset + 1) + "-" +
                  String(_directoryOffset + _directoryEntries.size()) +
                  (_directoryHasMore ? "+ items  " : " items  ") + _currentPath;
            ScreenComponents::list(_display, "FILE MANAGER", labels, _selectedItem, directoryStatus);
            break;
        }
        case Screen::SD_INFO: {
            const std::vector<String> info = {
                "Type: " + _storage.cardTypeName(),
                "Card: " + String(_storage.cardSize() / 1048576ULL) + " MB",
                "Volume: " + String(_storage.totalBytes() / 1048576ULL) + " MB",
                "Used: " + String(_storage.usedBytes() / 1048576ULL) + " MB",
                "Free: " + String(_storage.freeBytes() / 1048576ULL) + " MB",
                "Mode: SDMMC 1-bit"
            };
            ScreenComponents::list(_display, "CARD INFORMATION", info, 0, "Long: return");
            break;
        }
        case Screen::SD_RESULT:
            ScreenComponents::message(_display, _resultTitle, _resultBody);
            break;
        case Screen::SD_FORMAT_CONFIRM: {
            const std::vector<String> choices = {"Cancel", "YES - FORMAT CARD"};
            ScreenComponents::list(_display, "ERASE ALL DATA?", choices, _selectedItem,
                "Formatting deletes every file");
            break;
        }
        case Screen::SD_DELETE_CONFIRM: {
            const std::vector<String> choices = {"Cancel", "YES - DELETE"};
            ScreenComponents::list(_display, "DELETE SELECTED?", choices, _selectedItem, _pendingDeletePath);
            break;
        }
        case Screen::IMAGE_VIEWER:
            if (!_display.drawJpegFromFS(SD_MMC, _viewingImagePath)) {
                ScreenComponents::message(_display, "IMAGE ERROR", "Could not decode JPEG.\nLong press to return.");
            }
            break;
        case Screen::SYSTEM_INFO: _display.drawSystemInfo(); break;
        case Screen::MESSAGE: ScreenComponents::message(_display, _messageTitle, _messageBody); break;
    }
}


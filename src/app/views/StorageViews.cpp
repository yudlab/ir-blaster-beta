#include "app/Application.h"

void Application::selectStorage() {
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
    if (_screen == Screen::SD_RESULT || _screen == Screen::SD_INFO) {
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

void Application::backStorage() {
    if (_screen == Screen::SD_RESULT) {
        _screen = _resultReturnScreen;
        _selectedItem = _resultReturnSelection;
        if (_screen == Screen::SD_BROWSER) refreshDirectory();
        render();
        return;
    }
    if (_screen == Screen::IMAGE_VIEWER) {
        _currentPath = _viewerReturnPath;
        _screen = Screen::SD_BROWSER;
        refreshDirectory();
        _selectedItem = _viewerReturnSelection;
        const int maxSelection = static_cast<int>(_directoryEntries.size()) + 3 +
            (_directoryOffset > 0 ? 1 : 0) + (_directoryHasMore ? 1 : 0);
        if (_selectedItem > maxSelection) _selectedItem = maxSelection;
        if (_selectedItem < 0) _selectedItem = 0;
        _selectedFile = _selectedItem;
        render();
        return;
    }
    if (_screen == Screen::SD_BROWSER && _currentPath != "/") {
        const int slash = _currentPath.lastIndexOf('/');
        _currentPath = slash <= 0 ? "/" : _currentPath.substring(0, slash);
        _directoryOffset = 0;
        refreshDirectory();
        _selectedItem = 0;
        render();
        return;
    }
    if (_screen == Screen::SD_BROWSER || _screen == Screen::SD_INFO ||
        _screen == Screen::SD_FORMAT_CONFIRM || _screen == Screen::SD_DELETE_CONFIRM) {
        _screen = Screen::SD_TOOLBOX;
        _selectedItem = 0;
        render();
        return;
    }
    if (_screen == Screen::SD_TOOLBOX) { returnHome(); return; }
    returnHome();
}

void Application::renderStorage() {
    switch (_screen) {
        case Screen::SD_TOOLBOX: {
            const std::vector<String> items = {
                "File Manager", "Card Information", "Speed Test",
                "Card Integrity Test", "Format SD Card", "Refresh / Remount"
            };
            _display.drawList("SD TOOLBOX", items, _selectedItem,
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
            _display.drawList("FILE MANAGER", labels, _selectedItem, directoryStatus);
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
            _display.drawList("CARD INFORMATION", info, 0, "Long: return");
            break;
        }
        case Screen::SD_RESULT:
            _display.drawMessage(_resultTitle, _resultBody);
            break;
        case Screen::SD_FORMAT_CONFIRM: {
            const std::vector<String> choices = {"Cancel", "YES - FORMAT CARD"};
            _display.drawList("ERASE ALL DATA?", choices, _selectedItem,
                "Formatting deletes every file");
            break;
        }
        case Screen::SD_DELETE_CONFIRM: {
            const std::vector<String> choices = {"Cancel", "YES - DELETE"};
            _display.drawList("DELETE SELECTED?", choices, _selectedItem, _pendingDeletePath);
            break;
        }
        case Screen::IMAGE_VIEWER:
            if (!_display.drawJpegFromFS(SD_MMC, _viewingImagePath)) {
                signalTrackballError();
                _display.drawMessage("IMAGE ERROR", "Could not decode JPEG.\nLong press to return.");
            }
            break;
        default: break;
    }
}

void Application::runSDAction(int action) {
    if (!_storage.isMounted() && !_storage.begin()) {
        showResult("SD NOT READY", "Card could not be mounted. Check card and pins.");
        return;
    }

    if (action == 0) {
        _currentPath = "/";
        _directoryOffset = 0;
        _selectedItem = 0;
        refreshDirectory();
        _screen = Screen::SD_BROWSER;
        render();
    } else if (action == 1) {
        _screen = Screen::SD_INFO;
        render();
    } else if (action == 2) {
        const SDBenchmarkResult r = _storage.runBenchmark();
        const double writeRate = r.writeMs ? (double)r.bytesWritten * 1000.0 / r.writeMs / 1048576.0 : 0;
        const double readRate = r.readMs ? (double)r.bytesRead * 1000.0 / r.readMs / 1048576.0 : 0;
        showResult("SD SPEED TEST",
            String("Write: ") + String(writeRate, 2) + " MB/s\nRead: " +
            String(readRate, 2) + " MB/s\nVerify: " +
            (r.success ? "PASS" : "FAIL"));
    } else if (action == 3) {
        String report;
        const bool ok = _storage.runCardTest(report);
        showResult(ok ? "CARD TEST PASS" : "CARD TEST FAILED", report);
    } else if (action == 4) {
        _screen = Screen::SD_FORMAT_CONFIRM;
        _selectedItem = 0;
        render();
    } else if (action == 5) {
        const bool ok = _storage.refresh();
        showResult(ok ? "SD REFRESHED" : "SD REFRESH FAILED",
                   ok ? "Card remounted successfully." : "Card could not be remounted.");
    }
}

void Application::refreshDirectory() {
    LoadingLedScope loading(*this);
    _directoryEntries = _storage.listDirectory(
        _currentPath, _directoryOffset, DIRECTORY_PAGE_SIZE, &_directoryHasMore,
        [this](){ updateTrackballLed(); });
    const int maxSelection = static_cast<int>(_directoryEntries.size()) + 3 +
                             (_directoryOffset > 0 ? 1 : 0) +
                             (_directoryHasMore ? 1 : 0);
    if (_selectedItem > maxSelection) _selectedItem = maxSelection;
    if (_selectedItem < 0) _selectedItem = 0;
}

void Application::openSelectedFile() {
    const int fileCount = static_cast<int>(_directoryEntries.size());
    const int previousPageIndex = fileCount + 4;
    const int nextPageIndex = previousPageIndex + (_directoryOffset > 0 ? 1 : 0);
    if (_selectedFile == 0) {
        if (_currentPath != "/") back();
        else showResult("SD ROOT", _directoryEntries.empty()
            ? "Card is mounted. The root folder is empty."
            : String(fileCount) + " item(s) on this page.");
        return;
    }
    if (_directoryOffset > 0 && _selectedFile == previousPageIndex) {
        _directoryOffset = _directoryOffset > DIRECTORY_PAGE_SIZE
            ? _directoryOffset - DIRECTORY_PAGE_SIZE : 0;
        _selectedItem = 0;
        refreshDirectory();
        render();
        return;
    }
    if (_directoryHasMore && _selectedFile == nextPageIndex) {
        _directoryOffset += DIRECTORY_PAGE_SIZE;
        _selectedItem = 0;
        refreshDirectory();
        render();
        return;
    }
    if (_selectedFile == fileCount + 1) {
        String folder = _currentPath == "/" ? "/NewFolder" : _currentPath + "/NewFolder";
        int suffix = 2;
        while (_storage.exists(folder)) {
            folder = (_currentPath == "/" ? "/" : _currentPath + "/") + "NewFolder_" + String(suffix++);
        }
        const bool ok = _storage.createDirectory(folder);
        refreshDirectory();
        showResult(ok ? "FOLDER CREATED" : "CREATE FAILED", folder);
        return;
    }
    if (_selectedFile == fileCount + 2) {
        if (fileCount == 0) { showResult("NOTHING TO DELETE", "This directory has no files."); return; }
        _pendingDeletePath = _directoryEntries[fileCount - 1].path;
        _screen = Screen::SD_DELETE_CONFIRM;
        _selectedItem = 0;
        render();
        return;
    }
    if (_selectedFile == fileCount + 3) {
        if (fileCount == 0) { showResult("NOTHING TO RENAME", "This directory has no files."); return; }
        const StorageEntry& target = _directoryEntries[fileCount - 1];
        const int dot = target.name.lastIndexOf('.');
        const String base = dot > 0 ? target.name.substring(0, dot) : target.name;
        const String ext = dot > 0 ? target.name.substring(dot) : "";
        String renamed = base + "_renamed" + ext;
        String destination = _currentPath == "/" ? "/" + renamed : _currentPath + "/" + renamed;
        int suffix = 2;
        while (_storage.exists(destination)) {
            renamed = base + "_renamed_" + String(suffix++) + ext;
            destination = _currentPath == "/" ? "/" + renamed : _currentPath + "/" + renamed;
        }
        const bool ok = _storage.rename(target.path, destination);
        refreshDirectory();
        showResult(ok ? "FILE RENAMED" : "RENAME FAILED", destination);
        return;
    }
    const StorageEntry& entry = _directoryEntries[_selectedFile - 1];
    if (entry.isDirectory) {
        _currentPath = entry.path;
        _directoryOffset = 0;
        _selectedItem = 0;
        refreshDirectory();
        render();
        return;
    }
    if (IRService::isRecording(entry.path)) {
        openIrFileFromStorage(entry.path, false);
        return;
    }
    String lowerName = entry.name;
    lowerName.toLowerCase();
    if (lowerName.endsWith(".csv") && IRDatabase::isCsv(entry.path)) {
        openIrFileFromStorage(entry.path, true);
        return;
    }
    if (lowerName.endsWith(".jpg") || lowerName.endsWith(".jpeg")) {
        openImageViewer(entry.path);
        return;
    }
    showResult(entry.name, String("File size: ") + String(entry.size) + " bytes\nPath: " + entry.path);
}

void Application::openImageViewer(const String& path) {
    _viewingImagePath = path;
    _viewerReturnPath = _currentPath;
    _viewerReturnSelection = _selectedItem;
    _screen = Screen::IMAGE_VIEWER;
    render();
}

void Application::showResult(const String& title, const String& body) {
    if (title.indexOf("FAILED")>=0 || title.indexOf("NOT READY")>=0 ||
        body.indexOf("Verify: FAIL")>=0) signalTrackballError();
    _resultReturnScreen = _screen;
    _resultReturnSelection = _selectedItem;
    _resultTitle = title;
    _resultBody = body;
    _screen = Screen::SD_RESULT;
    render();
}


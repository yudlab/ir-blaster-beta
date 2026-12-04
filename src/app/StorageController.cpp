#include "Application.h"
#include "config.h"
#include <SD_MMC.h>

void Application::loadKeyboardFiles() {
    if (!_storage.isMounted() && !_storage.begin()) { _keyboardFiles.clear(); return; }
    _storage.createDirectory("/KEYBOARD");
    _keyboardFiles = _storage.listDirectory("/KEYBOARD", 0, 40);
    for (size_t i = 0; i < _keyboardFiles.size();) {
        String name = _keyboardFiles[i].name; name.toLowerCase();
        if (_keyboardFiles[i].isDirectory || (!name.endsWith(".txt") && !name.endsWith(".kbd")))
            _keyboardFiles.erase(_keyboardFiles.begin() + i);
        else ++i;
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
    _directoryEntries = _storage.listDirectory(
        _currentPath, _directoryOffset, DIRECTORY_PAGE_SIZE, &_directoryHasMore);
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
    String lowerName = entry.name;
    lowerName.toLowerCase();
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
    _resultReturnScreen = _screen;
    _resultReturnSelection = _selectedItem;
    _resultTitle = title;
    _resultBody = body;
    _screen = Screen::SD_RESULT;
    render();
}

void Application::returnHome() {
    _screen = Screen::HOME;
    _selectedItem = 0;
    render();
}


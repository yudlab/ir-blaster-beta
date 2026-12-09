#include "WifiExplorer.h"
#include "ExplorerPage.h"

namespace {
constexpr char UPLOAD_TEMP[] = "/_WUPLOAD.TMP";
constexpr size_t PAGE_SIZE = 40;

// FAT paths are canonical and confined to the mounted SD root. Reject ambiguous
// separators, parent traversal, control characters and reserved private files.
bool allowedPath(const String& path) {
    if (!path.length() || path.length() > 512 || path[0] != '/') return false;
    if (path == "/") return true;
    size_t start = 1;
    while (start < path.length()) {
        int slash = path.indexOf('/', start);
        size_t end = slash < 0 ? path.length() : static_cast<size_t>(slash);
        String part = path.substring(start, end);
        if (!part.length() || part.length() > 255 || part == "." || part == ".." ||
            part.endsWith(".") || part.endsWith(" ") || part.startsWith(" ")) return false;
        for (size_t i = 0; i < part.length(); ++i) {
            unsigned char c = part[i];
            if (c < 32 || c == 127 || c == '\\' || c == ':' || c == '"' ||
                c == '<' || c == '>' || c == '|' || c == '?' || c == '*') return false;
        }
        if (start == 1) {
            part.toUpperCase();
            if (part == "WIFI.CFG" || part == "WIFI.TMP" || part == "WIFI.BAK" ||
                part == "_WUPLOAD.TMP") return false;
        }
        if (slash < 0) return true;
        start = end + 1;
    }
    return false;
}

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

String decodeHeader(const String& encoded) {
    if (encoded.length() > 1536) return "";
    String result;
    for (size_t i = 0; i < encoded.length(); ++i) {
        char c = encoded[i];
        if (c == '%') {
            if (i + 2 >= encoded.length()) return "";
            const int hi = hexDigit(encoded[i + 1]), lo = hexDigit(encoded[i + 2]);
            if (hi < 0 || lo < 0 || !(hi || lo)) return "";
            c = static_cast<char>((hi << 4) | lo);
            i += 2;
        }
        result += c;
    }
    return result;
}

String json(const String& s) {
    String out = "\"";
    for (size_t i = 0; i < s.length(); ++i) {
        unsigned char c = s[i];
        if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
        else if (c < 32) { char b[7]; snprintf(b, sizeof(b), "\\u%04x", static_cast<unsigned>(c)); out += b; }
        else out += static_cast<char>(c);
    }
    out += '"';
    return out;
}

String parentOf(const String& path) {
    int slash = path.lastIndexOf('/');
    return slash <= 0 ? "/" : path.substring(0, slash);
}

bool isDirectory(StorageManager& storage, const String& path) {
    File file = storage.openFile(path, FILE_READ);
    bool ok = file && file.isDirectory();
    file.close();
    return ok;
}

bool validCredential(const String& value) {
    for (size_t i = 0; i < value.length(); ++i)
        if (static_cast<unsigned char>(value[i]) < 32 || value[i] == 127) return false;
    return true;
}
}

bool WifiExplorer::authenticate(bool mutation) {
    if (_sessionPassword.length() == 0 || !_server.authenticate("admin", _sessionPassword.c_str())) {
        _server.requestAuthentication();
        return false;
    }
    _server.sendHeader("Cache-Control", "no-store");
    _server.sendHeader("X-Content-Type-Options", "nosniff");
    _server.sendHeader("X-Frame-Options", "DENY");
    if (mutation && _server.header("X-Explorer") != "1") {
        _server.send(403, "text/plain", "Invalid request header");
        return false;
    }
    return true;
}

bool WifiExplorer::requireFiles(bool mutation) {
    if (!authenticate(mutation)) return false;
    if (_state != State::Hotspot && _state != State::Network) {
        _server.send(403, "text/plain", "File access is disabled during setup");
        return false;
    }
    if (!_storage.isMounted() || SD_MMC.cardType() == CARD_NONE) {
        _server.send(503, "text/plain", "SD card unavailable");
        return false;
    }
    return true;
}

void WifiExplorer::registerRoutes() {
    const char* headers[] = {"X-Explorer", "X-File-Path"};
    _server.collectHeaders(headers, 2);
    _server.on("/", HTTP_GET, [this]() {
        if (!authenticate()) return;
        _server.send_P(200, "text/html; charset=utf-8", _state == State::Setup ? SETUP_PAGE : EXPLORER_PAGE);
    });
    _server.on("/api/list", HTTP_GET, [this]() { listFiles(); });
    _server.on("/api/download", HTTP_GET, [this]() { downloadFile(); });
    _server.on("/api/mkdir", HTTP_POST, [this]() { mutateFile("mkdir"); });
    _server.on("/api/rename", HTTP_POST, [this]() { mutateFile("rename"); });
    _server.on("/api/delete", HTTP_POST, [this]() { mutateFile("delete"); });
    _server.on("/api/network", HTTP_POST, [this]() { configureNetwork(); });
    _server.on("/api/upload", HTTP_POST, [this]() { uploadComplete(); }, [this]() { uploadChunk(); });
    _server.onNotFound([this]() {
        if (authenticate()) _server.send(404, "text/plain", "Not found");
    });
}

void WifiExplorer::listFiles() {
    if (!requireFiles()) return;
    String path = _server.arg("path");
    if (!path.length()) path = "/";
    if (!allowedPath(path) || !isDirectory(_storage, path)) {
        _server.send(404, "text/plain", "Folder not found"); return;
    }
    const String rawOffset = _server.arg("offset");
    for (size_t i = 0; i < rawOffset.length(); ++i) {
        if (rawOffset[i] < '0' || rawOffset[i] > '9') { _server.send(400, "text/plain", "Invalid offset"); return; }
    }
    const long offset = rawOffset.toInt();
    if (rawOffset.length() > 7 || offset < 0 || offset > 1000000) {
        _server.send(400, "text/plain", "Invalid offset"); return;
    }
    bool more = false;
    const auto entries = _storage.listDirectory(path, offset, PAGE_SIZE, &more);
    String body = "{\"path\":" + json(path) + ",\"total\":" + String(_storage.totalBytes()) +
                  ",\"free\":" + String(_storage.freeBytes()) + ",\"more\":" +
                  (more ? "true" : "false") + ",\"next\":" + String(offset + entries.size()) + ",\"items\":[";
    bool first = true;
    for (const auto& entry : entries) {
        if (!allowedPath(entry.path)) continue;
        if (!first) body += ',';
        first = false;
        body += "{\"name\":" + json(entry.name) + ",\"directory\":" +
                (entry.isDirectory ? "true" : "false") + ",\"size\":" + String(entry.size) + "}";
    }
    body += "]}";
    _server.send(200, "application/json; charset=utf-8", body);
}

void WifiExplorer::downloadFile() {
    if (!requireFiles()) return;
    const String path = _server.arg("path");
    if (!allowedPath(path) || path == "/") { _server.send(400, "text/plain", "Invalid file"); return; }
    File file = _storage.openFile(path, FILE_READ);
    if (!file || file.isDirectory()) { file.close(); _server.send(404, "text/plain", "File not found"); return; }
    _server.sendHeader("Content-Disposition", "attachment; filename=\"" + path.substring(path.lastIndexOf('/') + 1) + "\"");
    _server.streamFile(file, "application/octet-stream");
    file.close();
}

void WifiExplorer::mutateFile(const char* action) {
    if (!requireFiles(true)) return;
    const String path = _server.arg("path");
    if (!allowedPath(path) || path == "/") { _server.send(400, "text/plain", "Invalid path"); return; }
    const String op = action;
    bool ok = false;
    if (op == "delete") {
        ok = _storage.remove(path); // empty directories only; never recursively erase
    } else if (op == "mkdir") {
        if (_storage.exists(path)) { _server.send(409, "text/plain", "Name already exists"); return; }
        ok = isDirectory(_storage, parentOf(path)) && _storage.createDirectory(path);
    } else if (op == "rename") {
        const String target = _server.arg("target");
        if (!allowedPath(target) || target == "/" || !isDirectory(_storage, parentOf(target))) {
            _server.send(400, "text/plain", "Invalid destination"); return;
        }
        if (_storage.exists(target)) { _server.send(409, "text/plain", "Name already exists"); return; }
        ok = _storage.rename(path, target);
    }
    _server.send(ok ? 200 : 409, "text/plain", ok ? "OK" : "Operation failed. Check SD card, path or whether folder is empty.");
}

void WifiExplorer::configureNetwork() {
    if (!authenticate(true)) return;
    if (_state != State::Setup || _pendingNetwork) { _server.send(403, "text/plain", "Choose network setup on the ESP first"); return; }
    const String ssid = _server.arg("ssid"), password = _server.arg("password");
    if (!ssid.length() || ssid.length() > 32 || !validCredential(ssid) ||
        (password.length() && (password.length() < 8 || password.length() > 63)) ||
        !validCredential(password)) {
        _server.send(400, "text/plain", "Enter a valid SSID and WPA password (8-63 characters) or leave password empty."); return;
    }
    if (!_settings.canStore(ssid)) {
        _server.send(409, "text/plain", "Saved networks are full (32). Existing SSIDs can still be updated."); return;
    }
    _pendingSsid = ssid;
    _pendingPassword = password;
    _pendingNetwork = true;
    _switchAt = millis() + 800;
    _server.send(200, "text/plain", "Connecting. Rejoin your chosen network and use the IP and login shown on the ESP.");
}

void WifiExplorer::clearUpload() {
    if (_uploadFile) _uploadFile.close();
    if (_uploadOwnsTemp) SD_MMC.remove(UPLOAD_TEMP);
    _uploadOwnsTemp = _uploadSeen = _uploadReady = false;
    _uploadTarget = "";
    _uploadMessage = "";
    _uploadStatus = 400;
}

void WifiExplorer::uploadChunk() {
    HTTPUpload& upload = _server.upload();
    if (upload.status == UPLOAD_FILE_START) {
        if (_uploadSeen) { _uploadReady = false; _uploadStatus = 400; _uploadMessage = "Upload one file per request"; return; }
        _uploadSeen = true;
        if (!_server.authenticate("admin", _sessionPassword.c_str()) || _server.header("X-Explorer") != "1" ||
            (_state != State::Hotspot && _state != State::Network) || !_storage.isMounted()) {
            _uploadStatus = 403; _uploadMessage = "Upload not authorised"; return;
        }
        _uploadTarget = decodeHeader(_server.header("X-File-Path"));
        if (!allowedPath(_uploadTarget) || _uploadTarget == "/" || !isDirectory(_storage, parentOf(_uploadTarget))) {
            _uploadMessage = "Invalid upload path"; return;
        }
        if (_storage.exists(_uploadTarget)) { _uploadStatus = 409; _uploadMessage = "File already exists"; return; }
        if (SD_MMC.exists(UPLOAD_TEMP) && !SD_MMC.remove(UPLOAD_TEMP)) {
            _uploadStatus = 500; _uploadMessage = "Could not clear temporary upload"; return;
        }
        _uploadOwnsTemp = true;
        _uploadFile = _storage.openFile(UPLOAD_TEMP, FILE_WRITE);
        _uploadStatus = _uploadFile ? 200 : 500;
        _uploadMessage = "Could not write upload";
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (_uploadStatus == 200 && _uploadFile && _uploadFile.write(upload.buf, upload.currentSize) != upload.currentSize) {
            _uploadStatus = 507; _uploadMessage = "SD write failed or disk full";
        }
    } else if (upload.status == UPLOAD_FILE_END) {
        if (_uploadFile) {
            _uploadFile.flush();
            _uploadReady = _uploadStatus == 200 && !_uploadFile.getWriteError() && _uploadFile.size() == upload.totalSize;
            _uploadFile.close();
            if (!_uploadReady && _uploadStatus == 200) _uploadStatus = 500;
        }
    } else if (upload.status == UPLOAD_FILE_ABORTED) {
        clearUpload();
    }
}

void WifiExplorer::uploadComplete() {
    if (!requireFiles(true)) { clearUpload(); return; }
    bool ok = _uploadReady && _uploadStatus == 200 && _uploadOwnsTemp &&
              _storage.rename(UPLOAD_TEMP, _uploadTarget);
    if (ok) _uploadOwnsTemp = false;
    const int status = ok ? 200 : (_uploadStatus == 200 ? 409 : _uploadStatus);
    const String message = ok ? "OK" : (_uploadMessage.length() ? _uploadMessage : "Upload failed");
    clearUpload();
    _server.send(status, "text/plain", message);
}

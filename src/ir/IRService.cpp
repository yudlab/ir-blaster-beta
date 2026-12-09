#include "IRService.h"
#include <SD_MMC.h>
#include <cstring>
#include "config.h"

namespace {
constexpr char ROOT[] = "/IR/commands";
constexpr size_t MAX_CAPTURE_TICKS = 4096;
constexpr unsigned MAX_RECORDINGS = 999999;
constexpr uint32_t REPLAY_GAP_MS = 300;

String numberedName(const char* prefix, unsigned number, const char* suffix = "") {
    char name[32];
    snprintf(name, sizeof(name), "%s_%06u%s", prefix, number, suffix);
    return String(name);
}

String commandPath(const String& folder, unsigned number) {
    return folder + "/" + numberedName("Command", number, ".ir");
}

bool validName(const String& name, bool sequence) {
    const char* prefix = sequence ? "Sequence_" : "Command_";
    const size_t prefixLength = sequence ? 9 : 8;
    if (!name.startsWith(prefix) ||
        name.length() != prefixLength + 6 + (sequence ? 0 : 3)) return false;
    if (!sequence && !name.endsWith(".ir")) return false;
    for (size_t i = prefixLength; i < prefixLength + 6; ++i)
        if (name[i] < '0' || name[i] > '9') return false;
    return true;
}

bool readLine(File& file, String& line) {
    line = "";
    while (file.available()) {
        const int ch = file.read();
        if (ch == '\n') break;
        if (ch < 0 || line.length() >= 96) return false;
        line += char(ch);
    }
    line.trim();
    return line.length() > 0;
}

bool parseKeyValue(const String& line, const char* key, uint32_t& value) {
    const String prefix = String(key) + "=";
    if (!line.startsWith(prefix)) return false;
    value = static_cast<uint32_t>(strtoul(line.substring(prefix.length()).c_str(), nullptr, 10));
    return true;
}
}

IRService::IRService()
    : _rx(IRConfig::PIN_RX, IRConfig::RX_INVERTED), _tx(IRConfig::PIN_TX) {}

bool IRService::begin() {
    if (!SD_MMC.cardType()) {
        Serial0.println("[IR] SD card not mounted; IR storage unavailable");
    }
    _rx.setMaxRxSymbols(MAX_CAPTURE_TICKS);
    const bool rxOk = _rx.begin();
    const bool txOk = _tx.begin();
    _ready = rxOk && txOk;
    Serial0.printf("[IR] RMT receiver GPIO%d: %s | transmitter GPIO%d: %s\n",
                   IRConfig::PIN_RX, rxOk ? "ready" : "failed",
                   IRConfig::PIN_TX, txOk ? "ready" : "failed");
    return _ready;
}


bool IRService::ensureStorage() {
    if (!SD_MMC.cardType()) return false;
    if (!SD_MMC.exists("/IR") && !SD_MMC.mkdir("/IR")) return false;
    if (!SD_MMC.exists(ROOT) && !SD_MMC.mkdir(ROOT)) return false;
    File root = SD_MMC.open(ROOT);
    const bool ok = root && root.isDirectory();
    root.close();
    return ok;
}

String IRService::nextRecordingName(bool multiple) {
    for (unsigned i = 1; i <= MAX_RECORDINGS; ++i) {
        const String name = multiple ? numberedName("Sequence", i)
                                     : numberedName("Command", i, ".ir");
        if (!SD_MMC.exists(String(ROOT) + "/" + name)) return name;
        if ((i & 0x0F) == 0) yield();
    }
    return "";
}

bool IRService::beginRecording(bool multiple) {
    cancel();
    _recordingName = "";
    _capturedCount = 0;
    if (!_ready || !ensureStorage()) return false;
    _recordingName = nextRecordingName(multiple);
    if (!_recordingName.length()) return false;
    _multiple = multiple;
    if (multiple && !SD_MMC.mkdir(String(ROOT) + "/" + _recordingName)) return false;
    _recording = true;
    return captureNext();
}

bool IRService::captureNext() {
    if (!_recording || _learning || (!_multiple && _capturedCount) ||
        _capturedCount >= MAX_RECORDINGS || !SD_MMC.cardType()) return false;
    const String path = String(ROOT) + "/" + _recordingName;
    _capturePath = _multiple ? commandPath(path, _capturedCount + 1) : path;
    if (SD_MMC.exists(_capturePath)) return false;
    _captureFinished = false;
    _captureSucceeded = false;
    _learning = true;
    return true;
}

void IRService::finishRecording() {
    _learning = false;
    _captureFinished = false;
    if (_recording && _multiple && !_capturedCount) {
        // Remove only an empty directory created by this recording session.
        SD_MMC.rmdir(String(ROOT) + "/" + _recordingName);
    }
    _recording = false;
}

bool IRService::saveCapture(const esp32irpk::IRReceiveResult<>& result,
                            const String& path) {
    if (!result.raw.ticks || result.raw.len == 0 || result.raw.len > MAX_CAPTURE_TICKS ||
        result.truncated() || SD_MMC.exists(path)) return false;

    File file = SD_MMC.open(path, FILE_WRITE);
    if (!file) return false;

    const esp32irpk::IRDecodedBits* bits = result.bits();
    file.println("IRBLASTER1");
    file.printf("protocol=%u\n", bits ? static_cast<unsigned>(bits->protocol_id) : 0U);
    file.printf("bit_length=%u\n", bits ? bits->bit_length : 0U);
    file.printf("value=%llu\n", static_cast<unsigned long long>(bits ? bits->bits : 0ULL));
    file.printf("carrier=%lu\n", static_cast<unsigned long>(IRConfig::DEFAULT_CARRIER_HZ));
    file.printf("ticks=%u\n", static_cast<unsigned>(result.raw.len));
    for (size_t i = 0; i < result.raw.len; ++i) {
        if (i) file.print(',');
        file.print(result.raw.ticks[i]);
    }
    file.println();
    file.flush();
    const bool ok = file.getWriteError() == 0;
    file.close();
    if (!ok) SD_MMC.remove(path);
    return ok;
}


void IRService::pollCapture() {
    esp32irpk::IRReceiveResult<> result;
    if (!_rx.read(result)) return;
    if (!_learning) return;
    const auto* bits = result.bits();
    if (bits && bits->isRepeat()) return;
    _captureSucceeded = saveCapture(result, _capturePath);
    _captureFinished = true;
    _learning = false;
    if (_captureSucceeded) ++_capturedCount;
    Serial0.printf("[IR] Capture %s: %s\n", _captureSucceeded ? "saved" : "failed",
                   _capturePath.c_str());
}

void IRService::listRecordings(std::vector<String>& items, size_t offset,
                               size_t limit, bool* hasMore) {
    items.clear();
    if (hasMore) *hasMore = false;
    if (!limit || !ensureStorage()) return;
    items.reserve(limit);
    File root = SD_MMC.open(ROOT);
    if (!root || !root.isDirectory()) { root.close(); return; }
    size_t seen = 0, scanned = 0;
    File entry = root.openNextFile();
    while (entry) {
        const bool sequence = entry.isDirectory();
        String name = entry.name();
        const int slash = name.lastIndexOf('/');
        if (slash >= 0) name.remove(0, slash + 1);
        entry.close();
        if (sequence || isRecording(String(ROOT) + "/" + name)) {
            if (seen++ >= offset) {
                if (items.size() >= limit) {
                    if (hasMore) *hasMore = true;
                    break;
                }
                items.emplace_back(name);
            }
        }
        if ((++scanned & 0x0F) == 0) yield();
        entry = root.openNextFile();
    }
    root.close();
}

bool IRService::sendFile(const String& path) {
    File file = SD_MMC.open(path, FILE_READ);
    if (!file) return false;
    String line;
    if (!readLine(file, line) || line != "IRBLASTER1") { file.close(); return false; }
    uint32_t carrier = IRConfig::DEFAULT_CARRIER_HZ, tickCount = 0;
    for (int i = 0; i < 5; ++i) {
        if (!readLine(file, line)) { file.close(); return false; }
        if (parseKeyValue(line, "carrier", carrier)) continue;
        parseKeyValue(line, "ticks", tickCount);
    }
    if (!carrier || !tickCount || tickCount > MAX_CAPTURE_TICKS) {
        file.close(); return false;
    }

    // Parse timing values directly from SD, rather than allocate a long CSV line.
    std::vector<uint16_t> ticks;
    ticks.reserve(tickCount);
    uint32_t value = 0;
    bool digit = false;
    while (file.available()) {
        const int c = file.read();
        if (c >= '0' && c <= '9') {
            value = value * 10 + static_cast<unsigned>(c - '0');
            if (value > 65535) { file.close(); return false; }
            digit = true;
        } else if (c == ',' || c == '\r' || c == '\n') {
            if (!digit || !value || ticks.size() >= tickCount) { file.close(); return false; }
            ticks.push_back(static_cast<uint16_t>(value));
            value = 0;
            digit = false;
            if (c != ',') break;
        } else { file.close(); return false; }
    }
    if (digit && value && ticks.size() < tickCount)
        ticks.push_back(static_cast<uint16_t>(value));
    file.close();
    if (ticks.size() != tickCount) return false;
    _tx.setCarrierHz(carrier);
    return _tx.send({ticks.data(), ticks.size()});
}

bool IRService::beginReplay(const String& name) {
    cancel();
    _replayedCount = 0;
    _replayFinished = false;
    _replaySucceeded = false;
    if (name.indexOf('/')>=0) return false;
    return beginReplayPath(String(ROOT) + "/" + name);
}

void IRService::finishReplay(bool succeeded) {
    _replaying = false;
    _replayFinished = true;
    _replaySucceeded = succeeded;
}

void IRService::pollReplay() {
    if (!_replaying || static_cast<int32_t>(millis() - _nextReplayAt) < 0) return;
    if (!SD_MMC.cardType()) { _replayError="SD card unavailable"; finishReplay(false); return; }
    if (_replayDatabase) {
        const bool ok=IRDatabase::send(_tx,_dbCommand,_toggle);
        if (ok) ++_replayedCount;
        else _replayError="Database transmit failed";
        finishReplay(ok);
        return;
    }
    const String path = _replaySequence ? commandPath(_replayPath, _replayedCount + 1) : _replayPath;
    if (!sendFile(path)) { _replayError="Invalid IR data or transmitter error"; finishReplay(false); return; }
    ++_replayedCount;
    if (!_replaySequence || !SD_MMC.exists(commandPath(_replayPath, _replayedCount + 1))) {
        finishReplay(true);
        return;
    }
    _nextReplayAt = millis() + REPLAY_GAP_MS;
}

void IRService::cancel() {
    finishRecording();
    _replaying = false;
    _replayDatabase = false;
    _replayFinished = false;
}

void IRService::poll() {
    if (!_ready) return;
    pollCapture();
    pollReplay();
}

bool IRService::isRecording(const String& path) {
    File f=SD_MMC.open(path,FILE_READ);
    if (!f || f.isDirectory()) return false;
    char magic[10]={};
    if (f.read(reinterpret_cast<uint8_t*>(magic),10)!=10) return false;
    return memcmp(magic,"IRBLASTER1",10)==0 && (f.peek()=='\r' || f.peek()=='\n');
}

void IRService::listFiles(const String& folder, bool database, std::vector<String>& items,
                          size_t offset, size_t limit, bool& more) {
    items.clear(); more=false;
    File root=SD_MMC.open(folder);
    if (!root || !root.isDirectory()) return;
    size_t seen=0, scanned=0;
    for (File e=root.openNextFile();e;e=root.openNextFile()) {
        const bool dir=e.isDirectory();
        String name=e.name();
        int slash=name.lastIndexOf('/');
        if (slash>=0) name.remove(0,slash+1);
        e.close();
        if (!name.length() || name[0]=='.') continue;
        const String path=(folder=="/" ? String("/") : folder+"/")+name;
        String lower=name; lower.toLowerCase();
        // Only inspect raw headers outside database browsing. Never load a tree into RAM.
        if (dir || (database ? lower.endsWith(".csv") : isRecording(path))) {
            if (seen++>=offset) {
                if (items.size()>=limit) { more=true; break; }
                items.push_back(dir ? name+"/" : name);
            }
        }
        if ((++scanned&15)==0) yield();
    }
}

bool IRService::beginReplayPath(const String& path) {
    cancel(); _replayError=""; _replayedCount=0; _replaySucceeded=false;
    _replaySequence=false;
    if (!_ready || !SD_MMC.cardType() || !isRecording(path)) {
        _replayError="Not an IRBLASTER1 file or IR/SD unavailable"; return false;
    }
    _replayPath=path; _nextReplayAt=millis(); _replaying=true;
    return true;
}
bool IRService::beginDatabaseReplay(const IRDbCommand& command) {
    cancel(); _replayError=""; _replayedCount=0; _replaySucceeded=false;
    if (!_ready || !IRDatabase::supported(command)) {
        _replayError="Unsupported protocol or IR not ready: "+command.protocol;
        return false;
    }
    _dbCommand=command; _toggle=!_toggle; _replayDatabase=true;
    _nextReplayAt=millis(); _replaying=true; return true;
}

#include "IRService.h"
#include <SD_MMC.h>
#include <cstring>
#include <strings.h>
#include <algorithm>
#include <cstdlib>
#include <cerrno>
#include <dirent.h>
#include <sys/stat.h>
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

uint32_t protocolCarrier(esp32irpk::IRProtocolID id, uint32_t fallback) {
    using P=esp32irpk::IRProtocolID;
    switch(id) {
        case P::NEC: case P::SAMSUNG32: case P::SAMSUNG36: case P::AEHA: return 38000;
        case P::SONY12: case P::SONY15: case P::SONY20: return 40000;
        case P::JVC: return 37900;
        case P::RC5: case P::RC6_M0_16: case P::RC6_M6_32: return 36000;
        default: return fallback;
    }
}
bool isSony(esp32irpk::IRProtocolID id) {
    using P=esp32irpk::IRProtocolID;
    return id==P::SONY12 || id==P::SONY15 || id==P::SONY20;
}
bool knownBits(uint32_t protocol, uint32_t n, uint64_t bits) {
    if (!n || n>64 || (n<64 && (bits>>n))) return false;
    using P=esp32irpk::IRProtocolID;
    switch(static_cast<P>(protocol)) {
        case P::NEC: return n==32 && uint8_t(bits>>16)==uint8_t(~(bits>>24));
        case P::SAMSUNG32: return n==32;
        case P::SAMSUNG36: return n==36;
        case P::SONY12: return n==12;
        case P::SONY15: return n==15;
        case P::SONY20: return n==20;
        case P::JVC: return n==16;
        case P::RC5: return n==14;
        case P::RC6_M0_16: return n==21;
        case P::RC6_M6_32: return n==36;
        // AEHA may carry longer or variable payloads: preserve raw waveform.
        default: return false;
    }
}
bool parseKeyValue(const String& line, const char* key, uint32_t& value) {
    const String prefix = String(key) + "=";
    if (!line.startsWith(prefix)) return false;
    String number=line.substring(prefix.length());
    if (!number.length()) return false;
    for (unsigned j=0;j<number.length();++j) if (number[j]<'0'||number[j]>'9') return false;
    char* end=nullptr; errno=0;
    unsigned long val=strtoul(number.c_str(),&end,10);
    if (errno==ERANGE || *end || val>UINT32_MAX) return false;
    value=static_cast<uint32_t>(val); return true;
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
    // Drain pending data from previous remote presses/replays before arming.
    esp32irpk::IRReceiveResult<> stale;
    for (int j=0;j<16 && _rx.read(stale);++j) {}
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
    if (!result.raw.ticks || result.raw.len < 6 || result.raw.len > MAX_CAPTURE_TICKS ||
        result.truncated() || result.rmtOverflow() || SD_MMC.exists(path)) return false;
    const auto* candidate=result.candidate();
    size_t count=result.raw.len;
    // Decoder may consume just the first complete frame of a held button.
    if (candidate && candidate->consumed_len>=6 && candidate->consumed_len<=count)
        count=candidate->consumed_len;
    while (count && !result.raw.ticks[count-1]) --count;
    if (count<6) return false;
    for (size_t j=0;j<count;++j) if (!result.raw.ticks[j]) return false;

    File file = SD_MMC.open(path, FILE_WRITE);
    if (!file) return false;

    const esp32irpk::IRDecodedBits* bits = result.bits();
    file.println("IRBLASTER1");
    file.printf("protocol=%u\n", bits ? static_cast<unsigned>(bits->protocol_id) : 0U);
    file.printf("bit_length=%u\n", bits ? bits->bit_length : 0U);
    file.printf("value=%llu\n", static_cast<unsigned long long>(bits ? bits->bits : 0ULL));
    const uint32_t carrier=bits ? protocolCarrier(bits->protocol_id,IRConfig::DEFAULT_CARRIER_HZ) : IRConfig::DEFAULT_CARRIER_HZ;
    file.printf("carrier=%lu\n", static_cast<unsigned long>(carrier));
    file.printf("ticks=%u\n", static_cast<unsigned>(count));
    Serial0.printf("[IR] Saved protocol=%u bits=%u carrier=%lu ticks=%u\n",
        bits?unsigned(bits->protocol_id):0U,bits?unsigned(bits->bit_length):0U,
        static_cast<unsigned long>(carrier),unsigned(count));
    for (size_t i = 0; i < count; ++i) {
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
    if ((bits && bits->isRepeat()) || result.raw.len<6) return;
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
    File file=SD_MMC.open(path,FILE_READ);
    if (!file) { _replayError="Cannot open recording"; return false; }
    String line;
    if (!readLine(file,line) || line!="IRBLASTER1") { _replayError="Bad IR header"; return false; }
    uint32_t carrier=IRConfig::DEFAULT_CARRIER_HZ,tickCount=0,protocol=0,bitLength=0;
    uint64_t bits=0; bool haveBits=false;
    for (int j=0;j<5;++j) {
        if (!readLine(file,line)) { _replayError="Incomplete IR header"; return false; }
        if (parseKeyValue(line,"carrier",carrier) || parseKeyValue(line,"ticks",tickCount) ||
            parseKeyValue(line,"protocol",protocol) || parseKeyValue(line,"bit_length",bitLength)) continue;
        if (line.startsWith("value=")) {
            String number=line.substring(6);
            bool digits=number.length()>0;
            for (unsigned k=0;k<number.length();++k) if(number[k]<'0'||number[k]>'9') digits=false;
            char* end=nullptr; errno=0;
            bits=strtoull(number.c_str(),&end,10);
            haveBits=digits && !*end && errno!=ERANGE;
        }
    }
    if (carrier<20000 || carrier>60000 || !tickCount || tickCount>MAX_CAPTURE_TICKS) {
        _replayError="Invalid carrier or timing count"; return false;
    }
    std::vector<uint16_t> ticks;
    ticks.reserve(tickCount);
    uint32_t value=0; bool digit=false;
    while (file.available()) {
        const int ch=file.read();
        if (ch>='0' && ch<='9') {
            value=value*10+unsigned(ch-'0');
            if (value>65535) { _replayError="Timing out of range"; return false; }
            digit=true;
        } else if (ch==',' || ch=='\r' || ch=='\n') {
            if (!digit || ticks.size()>=tickCount) { _replayError="Malformed timing data"; return false; }
            ticks.push_back(uint16_t(value)); value=0; digit=false;
            if (ch!=',') break;
        } else { _replayError="Invalid timing character"; return false; }
    }
    if (digit && ticks.size()<tickCount) ticks.push_back(uint16_t(value));
    file.close();
    if (ticks.size()!=tickCount) { _replayError="Timing count mismatch"; return false; }
    while (!ticks.empty() && ticks.back()==0) ticks.pop_back();
    bool rawValid=ticks.size()>=6;
    for (auto tick:ticks) if (!tick) rawValid=false;
    const auto id=static_cast<esp32irpk::IRProtocolID>(protocol);
    carrier=protocolCarrier(id,carrier);
    // Prefer a clean regenerated frame for recognized protocols. Keep raw
    // fallback for unknown or unencodable formats, without double-sending.
    uint16_t canonical[134];
    esp32irpk::IRRawTickBuffer out{canonical,134,0};
    bool decoded=false;
    if (haveBits && protocol<=65535 && knownBits(protocol,bitLength,bits)) {
        esp32irpk::IRDecodedBits frame{};
        frame.protocol_id=id; frame.bit_length=uint16_t(bitLength); frame.bits=bits;
        decoded=_tx.encode(frame,out) && out.len>0;
    }
    if (!decoded && !rawValid) { _replayError="No usable decoded or raw frame"; return false; }
    const uint16_t* data=decoded?canonical:ticks.data();
    size_t len=decoded?out.len:ticks.size();
    Serial0.printf("[IR] Replay %s: %s protocol=%lu bits=%lu value=%llu carrier=%lu ticks=%u\n",
        path.c_str(),decoded?"decoded":"raw",static_cast<unsigned long>(protocol),
        static_cast<unsigned long>(bitLength),static_cast<unsigned long long>(bits),
        static_cast<unsigned long>(carrier),unsigned(len));
    if (!_tx.setCarrierHz(carrier)) { _replayError="Carrier setup failed"; return false; }
    const int frames=decoded && isSony(id)?3:1;
    uint32_t duration=0;
    for(size_t j=0;j<len;++j) duration+=uint32_t(data[j])*10U;
    for(int j=0;j<frames;++j) {
        if (!_tx.send(esp32irpk::IRRawTickView{data,len},0)) {
            _replayError="RMT transmit failed"; return false;
        }
        if (j+1<frames && duration<45000) delay((45000-duration+999)/1000);
    }
    Serial0.println("[IR] Local transmit complete");
    return true;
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
    if (!sendFile(path)) { if (!_replayError.length()) _replayError="Invalid IR data or transmitter error"; Serial0.println("[IR] "+_replayError); finishReplay(false); return; }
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
                          size_t offset, size_t limit, bool& more, const std::function<void()>& progress) {
    items.clear(); more=false;
    File root=SD_MMC.open(folder);
    if (!root || !root.isDirectory()) return;
    size_t seen=0, scanned=0;
    for (File e=root.openNextFile();e;e=root.openNextFile()) {
        if(progress) progress();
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

namespace {
char brandLetter(const String& name) {
    if(!name.length()) return '#';
    char ch=name[0];
    if(ch>='a' && ch<='z') ch-=32;
    return ch>='A' && ch<='Z'?ch:'#';
}
unsigned letterBit(char ch) { return ch=='#'?26:unsigned(ch-'A'); }
bool brandLess(const String& a,const String& b) {
    const int cmp=strcasecmp(a.c_str(),b.c_str());
    return cmp<0 || (cmp==0 && a.compareTo(b)<0);
}
// FAT/VFS returns name and type in the directory entry. Unlike
// File::openNextFile(), this does not open each child as a File.
bool scanBrands(const String& folder,const std::function<bool(const String&)>& visit,
                const std::function<void()>& progress) {
    const String path=String(SDConfig::MOUNT_POINT)+folder;
    DIR* dir=opendir(path.c_str());
    if(dir) {
        bool ok=true;
        unsigned scanned=0;
        for(;;) {
            errno=0;
            struct dirent* e=readdir(dir);
            if(!e) { ok=errno==0; break; }
            if(progress) progress();
            if((++scanned&31U)==0) yield();
            if(!e->d_name[0] || e->d_name[0]=='.') continue;
            bool isDir=e->d_type==DT_DIR;
            if(e->d_type==DT_UNKNOWN) {
                struct stat st{};
                const String child=path+"/"+e->d_name;
                if(stat(child.c_str(),&st)!=0) { ok=false; break; }
                isDir=S_ISDIR(st.st_mode);
            }
            if(isDir && !visit(String(e->d_name))) break;
        }
        closedir(dir);
        return ok;
    }
    // Compatibility fallback for filesystems/builds without POSIX access.
    File root=SD_MMC.open(folder);
    if(!root || !root.isDirectory()) return false;
    unsigned scanned=0;
    for(File e=root.openNextFile();e;e=root.openNextFile()) {
        if(progress) progress();
        bool isDir=e.isDirectory();
        String name=e.name(); e.close();
        const int slash=name.lastIndexOf('/');
        if(slash>=0) name.remove(0,slash+1);
        if(isDir && name.length() && name[0]!='.' && !visit(name)) break;
        if((++scanned&15U)==0) yield();
    }
    root.close(); return true;
}
}
void IRService::invalidateBrandIndex() {
    std::vector<String>().swap(_brandIndex);
    _brandIndexRoot=""; _brandLettersMask=0;
    _brandIndexValid=_brandIndexComplete=false;
}
bool IRService::ensureBrandIndex(const String& folder,const std::function<void()>& progress) {
    if(_brandIndexValid && _brandIndexRoot==folder) return true;
    invalidateBrandIndex();
    const uint32_t started=millis();
    // Conservative budget includes String object and estimated allocation
    // overhead; fall back to streaming for unusually large databases.
    constexpr size_t MaxNames=768, MaxBytes=24*1024;
    size_t bytes=0;
    _brandIndexComplete=true;
    const bool ok=scanBrands(folder,[&](const String& name){
        _brandLettersMask|=uint32_t(1U)<<letterBit(brandLetter(name));
        if(_brandIndexComplete) {
            const size_t cost=name.length()+sizeof(String)+24;
            if(_brandIndex.size()>=MaxNames || cost>MaxBytes-bytes || ESP.getFreeHeap()<64*1024) {
                std::vector<String>().swap(_brandIndex);
                _brandIndexComplete=false;
            } else { _brandIndex.push_back(name+"/"); bytes+=cost; }
        }
        return true;
    },progress);
    if(!ok) { invalidateBrandIndex(); return false; }
    if(_brandIndexComplete) std::sort(_brandIndex.begin(),_brandIndex.end(),brandLess);
    _brandIndexRoot=folder; _brandIndexValid=true;
    Serial0.printf("[IRDB] index: %lu ms, %u cached brands, full=%u, heap=%u\n",
        (unsigned long)(millis()-started),unsigned(_brandIndex.size()),unsigned(_brandIndexComplete),unsigned(ESP.getFreeHeap()));
    return true;
}
void IRService::listBrandLetters(const String& folder,std::vector<String>& items,const std::function<void()>& progress) {
    items.clear();
    if(!ensureBrandIndex(folder,progress)) return;
    for(unsigned j=0;j<27;++j)
        if(_brandLettersMask&(uint32_t(1U)<<j)) items.push_back(String(char(j==26?'#':'A'+j)));
}
void IRService::listBrands(const String& folder,char letter,std::vector<String>& items,
                          size_t offset,size_t limit,bool& more,const std::function<void()>& progress) {
    items.clear(); more=false;
    if(!limit || !ensureBrandIndex(folder,progress)) return;
    if(_brandIndexComplete) {
        size_t seen=0;
        for(const auto& name:_brandIndex) {
            if(brandLetter(name)!=letter || seen++<offset) continue;
            if(items.size()==limit) { more=true; break; }
            items.push_back(name);
        }
        return;
    }
    // Very large DB: bounded sorted page with lookahead, using fast
    // directory enumeration rather than opening every child folder.
    String after;
    size_t skip=offset;
    while(true) {
        std::vector<String> page;
        const size_t cap=limit+1;
        if(!scanBrands(folder,[&](const String& raw){
            if(brandLetter(raw)!=letter) return true;
            const String name=raw+"/";
            if(!after.length() || brandLess(after,name)) {
                auto pos=std::lower_bound(page.begin(),page.end(),name,brandLess);
                if(page.size()<cap || pos!=page.end()) {
                    page.insert(pos,name);
                    if(page.size()>cap) page.pop_back();
                }
            }
            return true;
        },progress)) { invalidateBrandIndex(); return; }
        if(skip>=limit) {
            if(page.size()<=limit) return;
            after=page[limit-1]; skip-=limit; continue;
        }
        if(skip>=page.size()) return;
        for(size_t j=skip;j<page.size() && items.size()<limit;++j) items.push_back(page[j]);
        more=page.size()>skip+items.size();
        return;
    }
}

#include "IRDatabase.h"
#include <SD_MMC.h>
#include <cstdlib>

namespace {
constexpr size_t MAX_LINE = 512;
// Returns true for each physical line, even if oversized (then line is empty).
bool readLine(File& file, String& line) {
    line = "";
    bool any = false, overflow = false;
    while (file.available()) {
        const int c = file.read();
        if (c < 0) break;
        any = true;
        if (c == '\n') break;
        if (line.length() < MAX_LINE) line += char(c);
        else overflow = true;
    }
    if (overflow) line = "";
    else line.trim();
    return any;
}
bool fields(const String& line, String (&out)[5]) {
    int col = 0;
    bool quote = false, closed = false;
    for (unsigned i = 0; i < line.length(); ++i) {
        const char ch = line[i];
        if (quote) {
            if (ch == '"') {
                if (i + 1 < line.length() && line[i+1] == '"') { out[col] += '"'; ++i; }
                else { quote = false; closed = true; }
            } else out[col] += ch;
        } else if (ch == ',') {
            if (++col >= 5) return false;
            closed = false;
        } else if (ch == '"' && !out[col].length() && !closed) quote = true;
        else if (closed) { if (ch != ' ' && ch != '\t') return false; }
        else if (ch == '"') return false;
        else out[col] += ch;
    }
    if (quote || col != 4) return false;
    for (auto& v : out) v.trim();
    return true;
}
bool header(File& file) {
    String line;
    if (!readLine(file, line)) return false;
    if (line.startsWith("\xEF\xBB\xBF")) line.remove(0, 3);
    line.toLowerCase();
    return line == "functionname,protocol,device,subdevice,function";
}
bool number(const String& s, int& value) {
    if (!s.length() || s.length() > 5) return false;
    char* end = nullptr;
    const long n = strtol(s.c_str(), &end, 10);
    if (*end || n < -1 || n > 65535) return false;
    value = int(n); return true;
}
bool parse(const String& line, IRDbCommand& c) {
    String a[5];
    if (!fields(line, a) || !a[0].length() || !a[1].length()) return false;
    c.name = a[0]; c.protocol = a[1]; c.protocol.toUpperCase();
    return number(a[2], c.device) && number(a[3], c.subdevice) && number(a[4], c.function);
}
enum class Kind { Invalid, NEC, NECX, Sony12, Sony15, Sony20, JVC, RC5, RC6 };
Kind kind(const IRDbCommand& c) {
    const int d=c.device, s=c.subdevice, f=c.function;
    if (d<0 || f<0) return Kind::Invalid;
    if ((c.protocol=="NEC" || c.protocol=="NEC1" || c.protocol=="NEC2") &&
        d<=255 && s<=255 && f<=255) return Kind::NEC;
    if ((c.protocol=="NECX1" || c.protocol=="NECX2") &&
        d<=255 && s<=255 && f<=255) return Kind::NECX;
    if (c.protocol=="SONY12" && d<=31 && s==-1 && f<=127) return Kind::Sony12;
    if (c.protocol=="SONY15" && d<=255 && s==-1 && f<=127) return Kind::Sony15;
    if (c.protocol=="SONY20" && d<=31 && s>=0 && s<=255 && f<=127) return Kind::Sony20;
    if (c.protocol=="JVC" && d<=255 && s==-1 && f<=255) return Kind::JVC;
    if (c.protocol=="RC5" && d<=31 && s==-1 && f<=127)
        return Kind::RC5; // extended function bit
    if ((c.protocol=="RC6" || c.protocol=="RC6-0") && d<=255 && s==-1 && f<=255)
        return Kind::RC6;
    return Kind::Invalid;
}
}
bool IRDatabase::isCsv(const String& path) {
    File f=SD_MMC.open(path, FILE_READ);
    if (!f || f.isDirectory()) return false;
    return header(f);
}
bool IRDatabase::list(const String& path, size_t offset, size_t limit,
                      std::vector<IRDbCommand>& items, bool& more, const std::function<void()>& progress) {
    items.clear(); more=false;
    File f=SD_MMC.open(path, FILE_READ);
    if (!f || f.isDirectory() || !header(f)) return false;
    String line; size_t seen=0, scanned=0;
    while (readLine(f, line)) {
        if(progress) progress();
        IRDbCommand cmd;
        if (parse(line, cmd) && seen++ >= offset) {
            if (items.size()>=limit) { more=true; break; }
            items.push_back(cmd);
        }
        if ((++scanned & 31)==0) yield();
    }
    return true;
}
bool IRDatabase::supported(const IRDbCommand& c) { return kind(c)!=Kind::Invalid; }
bool IRDatabase::send(esp32irpk::IRSender& tx, const IRDbCommand& c, bool toggle) {
    using namespace esp32irpk;
    const uint32_t d=c.device, f=c.function;
    const auto k=kind(c);
    if (k==Kind::NEC || k==Kind::NECX) {
        // irdb is LSB-first device/subdevice/function. NECx uses half-length leader.
        const uint8_t sub=c.subdevice>=0 ? c.subdevice :
            (k==Kind::NECX ? uint8_t(d) : uint8_t(~d));
        const uint32_t data=d | (uint32_t(sub)<<8) | (f<<16) | (uint32_t(uint8_t(~f))<<24);
        uint16_t ticks[67]; size_t i=0;
        ticks[i++]=k==Kind::NECX ? 451 : 902; ticks[i++]=451;
        for (unsigned b=0;b<32;++b) { ticks[i++]=56; ticks[i++]=(data&(1UL<<b))?169:56; }
        ticks[i++]=56;
        return tx.setCarrierHz(38000) && tx.send(IRRawTickView{ticks,i},0);
    }
    if (k==Kind::Sony12 || k==Kind::Sony15 || k==Kind::Sony20) {
        const uint32_t data=f | (d<<7) | (k==Kind::Sony20 ? uint32_t(c.subdevice)<<12 : 0);
        const auto decoded=k==Kind::Sony12 ? bits::sony12(data) :
            (k==Kind::Sony15 ? bits::sony15(data) : bits::sony20(data));
        // Three SIRC frames with explicit 45ms start-to-start timing.
        uint16_t ticks[48]; IRRawTickBuffer out{ticks,48,0};
        if (!tx.encode(decoded,out) || !tx.setCarrierHz(40000)) return false;
        uint32_t duration=0;
        for (size_t i=0;i<out.len;++i) duration+=ticks[i]*10U;
        for (int i=0;i<3;++i) {
            if (!tx.send(IRRawTickView{ticks,out.len},0)) return false;
            if (i<2 && duration<45000) delay((45000-duration+999)/1000);
        }
        return true;
    }
    if (k==Kind::JVC) return tx.setCarrierHz(37900) && tx.send(bits::jvc(d,f),0);
    if (k==Kind::RC5) {
        const uint16_t data=0x2000 | (f<64 ? 0x1000 : 0) |
            (toggle ? 0x800 : 0) | (d<<6) | (f&63);
        return tx.setCarrierHz(36000) && tx.send(bits::rc5(data),0);
    }
    if (k==Kind::RC6) {
        const uint32_t data=(1UL<<20) | (toggle ? 1UL<<16 : 0) | (d<<8) | f;
        return tx.setCarrierHz(36000) && tx.send(bits::rc6m0(data),0);
    }
    return false;
}

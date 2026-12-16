#include "BtsWire.h"
#include <cassert>
#include <cstring>
using namespace BtsWire;
bool cmd(const char* text) { Command c; return parseCommand(reinterpret_cast<const uint8_t*>(text),strlen(text),c); }
bool status(const char* text) { Status s; return parseStatus(reinterpret_cast<const uint8_t*>(text),strlen(text),s); }
namespace { void testDev5Extension(); }
int main() {
    testDev5Extension();
    assert(cmd("BTS1 4294967295 A 0"));
    assert(cmd("BTS1 123 D 30"));
    assert(cmd("BTS1 123 X 0"));
    assert(!cmd("BTS1 0 X 0"));
    assert(!cmd("BTS1 123 X 1"));
    assert(cmd("BTS1 123 F 22000"));
    assert(cmd("BTS1 123 F 100"));
    assert(cmd("BTS1 123 F 25000"));
    assert(!cmd("BTS1 123 F 25001"));
    assert(!cmd("BTS1 123 F 99"));
    assert(!cmd("BTS1 0 F 22000"));
    assert(cmd("BTS1 123 C 5020"));
    assert(!cmd("BTS1 123 C 5021"));
    assert(!cmd("BTS1 123 D 5020"));
    assert(cmd("BTS1 0 S 0"));
    assert(!cmd("BTS1 0 D 30"));
    assert(!cmd("BTS1 4294967296 D 1"));
    assert(!cmd("BTS1 -1 D 1"));
    assert(!cmd("BTS1 01 A 0"));
    assert(!cmd("BTS1 1 D 101"));
    assert(!cmd("BTS1 1 A 2"));
    assert(!cmd("BTS1 1 D 1 extra"));
    assert(!cmd("BTS1 1 D 1 "));
    assert(status("BTS1 1 1 0 1 0 0 0 30"));
    assert(status("BTS1 1 1 0 1 0 0 0 100 0 5000"));
    assert(status("BTS1 1 1 1 1 0 0 0 100 20 5020"));
    assert(!status("BTS1 1 1 1 1 0 0 0 100 0 5005"));
    assert(!status("BTS1 1 1 1 1 0 0 0 100 21 5000"));
    assert(!status("BTS1 1 1 1 1 0 0 0 100 20"));
    assert(status("BTS1 4294967295 1 1 1 1 30 20 30"));
    assert(!status("BTS1 1 1 0 1 0 1 0 30"));
    assert(!status("BTS1 1 1 1 1 0 31 0 30"));
    assert(!status("BTS1 1 2 0 1 0 0 0 30"));
    assert(!status("BTS1 1 1 0 1 0 0 0 0"));
    assert(!status("BTS1 4294967296 1 0 1 0 0 0 30"));
    char buf[96]; Command c{4294967295U,'D',30};
    formatCommand(buf,c); Command d; assert(parseCommand(reinterpret_cast<const uint8_t*>(buf),strlen(buf),d));
    assert(d.nonce==c.nonce && d.action==c.action && d.value==c.value);
    Status s{123,1,1,1,0,30,20,30}; formatStatus(buf,s); Status t;
    assert(parseStatus(reinterpret_cast<const uint8_t*>(buf),strlen(buf),t));
    assert(t.nonce==s.nonce && t.target==s.target && t.actual==s.actual && t.cap==s.cap && !t.extended);
    s.extended=true; s.boostLimit=20; s.compensation=5010;
    formatStatus(buf,s); assert(parseStatus(reinterpret_cast<const uint8_t*>(buf),strlen(buf),t));
    assert(t.extended && t.boostLimit==20 && t.compensation==5010);
}

namespace {
void testDev5Extension() {
    BtsWire::Status s{};
    s.nonce=1; s.ready=1; s.interlock=1; s.cap=100; s.extended=true; s.dev5=true;
    s.buttonsReady=1; s.mode1=8; s.level1=19; s.mode2=1; s.level2=0;
    char text[96]; BtsWire::formatStatus(text,s);
    BtsWire::Status out{};
    assert(BtsWire::parseStatus(reinterpret_cast<const uint8_t*>(text),strlen(text),out));
    assert(out.dev5 && !out.dev5Power && out.buttonsReady && out.mode1==8 && out.level1==19 && out.mode2==1 && out.level2==0);
    s.dev5Power=true; s.simulated=1; s.power2=0;
    BtsWire::formatStatus(text,s);
    assert(BtsWire::parseStatus(reinterpret_cast<const uint8_t*>(text),strlen(text),out));
    assert(out.dev5Power && out.simulated && out.power1 && !out.power2);
    s.pwmHz=22000; BtsWire::formatStatus(text,s);
    assert(BtsWire::parseStatus(reinterpret_cast<const uint8_t*>(text),strlen(text),out));
    assert(out.pwmHz==22000 && out.dev5Power && !out.power2);
    assert(status("BTS1 1 1 0 1 0 0 0 100 F 1000"));
    assert(!status("BTS1 1 1 0 1 0 0 0 100 F 25001"));
    assert(!status("BTS1 1 1 0 1 0 0 0 100 F 22000 extra"));
    s.level2=1; BtsWire::formatStatus(text,s);
    assert(!BtsWire::parseStatus(reinterpret_cast<const uint8_t*>(text),strlen(text),out));
    BtsWire::Command c{};
    const char* good="BTS1 1 B 5"; const char* bad="BTS1 1 B 6";
    assert(BtsWire::parseCommand(reinterpret_cast<const uint8_t*>(good),strlen(good),c));
    assert(!BtsWire::parseCommand(reinterpret_cast<const uint8_t*>(bad),strlen(bad),c));
}
}

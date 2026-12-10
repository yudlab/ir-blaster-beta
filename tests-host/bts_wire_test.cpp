#include "BtsWire.h"
#include <cassert>
#include <cstring>
using namespace BtsWire;
bool cmd(const char* text) { Command c; return parseCommand(reinterpret_cast<const uint8_t*>(text),strlen(text),c); }
bool status(const char* text) { Status s; return parseStatus(reinterpret_cast<const uint8_t*>(text),strlen(text),s); }
int main() {
    assert(cmd("BTS1 4294967295 A 0"));
    assert(cmd("BTS1 123 D 30"));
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

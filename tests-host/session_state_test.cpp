#include "devices/SessionState.h"
#include <cassert>
int main() {
    SessionState::Pair p;
    assert(p.valid());
    for(unsigned i=0;i<19;++i) assert(p.press(1));
    assert(p.units[0].level==19 && !p.press(1));
    assert(!p.press(2) && p.units[0].level==19);
    assert(p.press(0) && p.units[0].mode==2 && p.units[0].level==0);
    p.units[0].power=0; p.units[0].mode=1;
    assert(!p.press(0) && !p.press(2));
    assert(p.press(1) && p.units[0].power && p.units[0].level==0);
    assert(p.press(1) && p.units[0].level==1);
    for(unsigned i=0;i<8;++i) assert(p.press(3));
    assert(p.units[1].mode==1 && p.units[1].level==0);
    assert(p.press(4) && p.units[1].level==1 && p.units[0].level==1);
    assert(!p.press(5) && p.units[1].level==1);
    assert(p.press(3) && p.units[1].level==0 && p.units[1].power);
    assert(!p.press(6));
    BtsWire::Status s; s.nonce=1; s.dev5Power=true; s.buttonsReady=1;
    s.level1=1; s.mode2=2;
    assert(SessionState::available(s) && p==SessionState::fromStatus(s));
    s.buttonsReady=0; assert(!SessionState::available(s));
}

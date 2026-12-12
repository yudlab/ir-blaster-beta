#pragma once
#include <stdint.h>
#include "devices/BtsWire.h"

// Estimated Dev5 state, using the receiver's existing six-button semantics.
namespace SessionState {
struct Unit {
    uint8_t power=1, mode=1, level=0;
    bool valid() const { return power<=1 && mode>=1 && mode<=8 && level<=19 && (power || (mode==1 && level==0)); }
    bool operator==(const Unit& b) const { return power==b.power && mode==b.mode && level==b.level; }
    bool press(unsigned action) {
        if(action>2 || (!power && action!=1) || (power && action==1 && level==19)) return false;
        if(!power) { power=1; mode=1; level=0; }
        else if(action==0) { mode=mode==8?1:mode+1; level=0; }
        else if(action==1) ++level;
        else if(level) --level;
        else { power=0; mode=1; }
        return true;
    }
};
struct Pair {
    Unit units[2];
    bool valid() const { return units[0].valid() && units[1].valid(); }
    bool operator==(const Pair& b) const { return units[0]==b.units[0] && units[1]==b.units[1]; }
    bool press(unsigned command) { return command<6 && units[command/3].press(command%3); }
};
inline Pair fromStatus(const BtsWire::Status& s) {
    Pair p;
    p.units[0].power=uint8_t(s.power1); p.units[0].mode=uint8_t(s.mode1); p.units[0].level=uint8_t(s.level1);
    p.units[1].power=uint8_t(s.power2); p.units[1].mode=uint8_t(s.mode2); p.units[1].level=uint8_t(s.level2);
    return p;
}
inline bool available(const BtsWire::Status& s) { return s.nonce && s.dev5Power && s.buttonsReady; }
}

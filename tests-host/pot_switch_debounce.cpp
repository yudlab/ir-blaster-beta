#include "app/components/PotSwitchDebounce.h"
#include <cassert>
#include <stdint.h>
int main() {
    PotSwitchDebounce sw;
    auto sample=[&](bool high,uint32_t t){return sw.update(high,t,100,50,50);};
    assert(sw.high());
    assert(!sample(false,0));
    assert(!sample(false,50));
    assert(sample(false,100) && !sw.high());
    assert(!sample(true,110)); // short false OFF
    assert(!sample(false,130) && !sw.high());
    assert(!sample(true,140));
    assert(!sample(true,189));
    assert(sample(true,190) && sw.high());
    assert(!sample(false,200)); // short false ON
    assert(!sample(true,220) && sw.high());
    assert(!sample(false,230));
    assert(!sample(false,340)); // missed samples do not establish stability
    assert(!sample(false,390));
    assert(sample(false,440) && !sw.high());
    sw.reset(); // communication failure forces OFF immediately
    assert(sw.high());
    assert(!sample(false,450));
    assert(!sample(false,500));
    assert(sample(false,550) && !sw.high());
    sw.reset();
    assert(!sample(false,UINT32_MAX-49));
    assert(!sample(false,0));
    assert(sample(false,50) && !sw.high()); // millis rollover
}

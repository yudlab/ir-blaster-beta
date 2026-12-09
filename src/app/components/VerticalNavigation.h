#pragma once
#include <stdint.h>

// Counts deliberate vertical Hall pulses; resets on reversal or idle.
class VerticalNavigation {
public:
    void setThreshold(uint16_t n) { _threshold = n ? n : 1; reset(); }
    void reset() { _pending = 0; _direction = 0; }
    int update(uint32_t now, uint16_t up, uint16_t down) {
        if (_pending && now - _last >= 350) reset();
        const int delta = int(down) - int(up);
        if (!delta) return 0;
        const int dir = delta > 0 ? 1 : -1;
        if (dir != _direction) reset();
        _direction = dir;
        _last = now;
        const uint32_t total = _pending + (delta > 0 ? delta : -delta);
        _pending = total % _threshold;
        return dir * int(total / _threshold);
    }
private:
    uint16_t _threshold = 1, _pending = 0;
    int _direction = 0;
    uint32_t _last = 0;
};

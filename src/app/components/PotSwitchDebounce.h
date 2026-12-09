#pragma once
#include <stdint.h>

// Active-low switch. Fail closed (OFF) at startup or after input loss.
// Advance only on successful samples. No delays or changes to Hall/button input.
class PotSwitchDebounce {
public:
    void reset() {
        stableHigh_=candidateHigh_=true;
        sampled_=false;
        changedAt_=lastSample_=0;
    }
    bool high() const { return stableHigh_; }
    bool update(bool rawHigh,uint32_t now,uint32_t onMs,uint32_t offMs,uint32_t maxGapMs) {
        if(!sampled_ || now-lastSample_>maxGapMs || rawHigh!=candidateHigh_) {
            candidateHigh_=rawHigh;
            changedAt_=now;
        }
        sampled_=true;
        lastSample_=now;
        if(candidateHigh_==stableHigh_) return false;
        const uint32_t interval=candidateHigh_?offMs:onMs;
        if(now-changedAt_<interval) return false;
        stableHigh_=candidateHigh_;
        return true;
    }
private:
    bool stableHigh_=true,candidateHigh_=true,sampled_=false;
    uint32_t changedAt_=0,lastSample_=0;
};

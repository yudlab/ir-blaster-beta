#include "MotorProfile.h"
#include "Bts7960Device.h"
#include "devices/Bts7960WifiConfig.h"
#include <cstring>

namespace {
constexpr char DIR[]="/BTS7960";
constexpr uint32_t SEED=2166136261UL;
constexpr uint32_t HEADER=20, SESSION_HEADER=28, RUN=5, MAX_RUNS=100000;
constexpr uint8_t BUTTON_BASE=101;
constexpr uint32_t ButtonReplayLagMs=350, ButtonConfirmMs=1200;
void put32(uint8_t* b,uint32_t v) {
    for(int i=0;i<4;++i) b[i]=uint8_t(v>>(i*8));
}
uint32_t get32(const uint8_t* b) {
    return uint32_t(b[0])|(uint32_t(b[1])<<8)|(uint32_t(b[2])<<16)|(uint32_t(b[3])<<24);
}
uint32_t mix(uint32_t hash,const uint8_t* data,size_t n) {
    for(size_t i=0;i<n;++i) { hash^=data[i]; hash*=16777619UL; }
    return hash;
}
}
bool MotorProfile::fail(const char* reason) {
    cancel(); error_=reason; Serial0.printf("[BTS profile] %s\n",reason); return false;
}
void MotorProfile::cancel() {
    if(file_) file_.close();
    if(temp_.length()) { storage_.remove(temp_); temp_=""; }
    mode_=Mode::Idle;
}
uint32_t MotorProfile::elapsed(uint32_t now) const {
    return mode_==Mode::Recording || mode_==Mode::Playing ?
        min(uint32_t(now-started_),BtsConfig::MaxProfileMs):0;
}
bool MotorProfile::beginRecord(uint32_t now,uint8_t pot,uint8_t cap,uint8_t minimum) {
    cancel(); error_=""; combined_=false;
    if(pot>100 || !cap || cap>100 || minimum>100) return fail("Invalid recording input");
    if(!storage_.isMounted()) return fail("SD not mounted");
    if(!storage_.exists(DIR) && !storage_.createDirectory(DIR)) return fail("Cannot create BTS7960 folder");
    // Unique name; unfinished files use .tmp, never a playable extension.
    const String stem=String(DIR)+"/REC_"+String(now);
    path_=stem+".btr"; temp_=stem+".tmp";
    for(unsigned i=1;storage_.exists(path_) || storage_.exists(temp_);++i) {
        path_=stem+"_"+String(i)+".btr"; temp_=stem+"_"+String(i)+".tmp";
    }
    file_=storage_.openFile(temp_,FILE_WRITE);
    uint8_t header[HEADER]={};
    if(!file_ || file_.write(header,HEADER)!=HEADER) return fail("SD recording open failed");
    started_=segmentAt_=millis(); duration_=count_=0; hash_=SEED;
    value_=pot; cap_=cap; minimum_=minimum; legacy_=false;
    uint8_t meta[4]; put32(meta,uint32_t(cap_)|(uint32_t(minimum_)<<8));
    hash_=mix(hash_,meta,4); mode_=Mode::Recording;
    return true;
}
bool MotorProfile::append(uint32_t length,uint8_t pot) {
    if(!length) return true;
    if(pot>100 || count_>=MAX_RUNS || length>BtsConfig::MaxProfileMs-duration_) return false;
    uint8_t b[RUN]; put32(b,length); b[4]=pot;
    if(file_.write(b,RUN)!=RUN) return false;
    hash_=mix(hash_,b,RUN); duration_+=length; ++count_; return true;
}
bool MotorProfile::sample(uint32_t now,uint8_t pot) {
    if(mode_!=Mode::Recording || pot>100) return false;
    if(pot==value_) return true;
    const uint32_t at=started_+elapsed(now);
    if(!append(at-segmentAt_,value_)) return fail("SD recording write failed");
    segmentAt_=at; value_=pot; return true;
}
bool MotorProfile::save(uint32_t now) {
    if(mode_!=Mode::Recording) return false;
    const uint32_t at=started_+elapsed(now);
    if(combined_) {
        duration_=at-started_;
        if(duration_<lastEventAt_) return fail("Recording cutoff before event");
    } else if(!append(at-segmentAt_,value_)) return fail("SD recording write failed");
    if(!duration_ || !count_) return fail("Empty or failed recording");
    uint8_t h[SESSION_HEADER]={}; memcpy(h,combined_?"BTR3":"BTR2",4);
    put32(h+4,duration_); put32(h+8,count_); put32(h+12,hash_); put32(h+16,uint32_t(cap_)|(uint32_t(minimum_)<<8));
    if(combined_) {
        for(unsigned i=0;i<2;++i) { h[20+3*i]=initial_.units[i].power; h[21+3*i]=initial_.units[i].mode; h[22+3*i]=initial_.units[i].level; }
    }
    const size_t headerSize=combined_?SESSION_HEADER:HEADER;
    if(!file_.seek(0) || file_.write(h,headerSize)!=headerSize) return fail("SD header write failed");
    file_.flush();
    if(file_.getWriteError()) return fail("SD flush failed");
    file_.close();
    if(storage_.exists(path_) || !storage_.rename(temp_,path_)) return fail("SD final rename failed");
    temp_=""; mode_=Mode::Idle;
    Serial0.printf("[BTS profile] Saved %s: %lu ms, %lu runs\n",path_.c_str(),
        (unsigned long)duration_,(unsigned long)count_);
    return true;
}
bool MotorProfile::readRun(uint32_t& length,uint8_t& pot) {
    uint8_t b[RUN];
    if(file_.read(b,RUN)!=RUN) return false;
    length=get32(b); pot=b[4];
    return length>0 && length<=BtsConfig::MaxProfileMs && pot<=100;
}
bool MotorProfile::prepare(const String& path,const std::function<void()>& service) {
    cancel(); error_=""; path_=path; combined_=false; buttonCount_=0;
    file_=storage_.openFile(path,FILE_READ);
    uint8_t h[HEADER];
    if(!file_ || file_.isDirectory() || file_.read(h,HEADER)!=HEADER)
        return fail("Invalid motor profile");
    if(memcmp(h,"BTR3",4)==0) return prepareSession(h,service);
    legacy_=memcmp(h,"BTR1",4)==0;
    if(!legacy_ && memcmp(h,"BTR2",4)!=0) return fail("Invalid motor profile version");
    duration_=get32(h+4); count_=get32(h+8); hash_=get32(h+12);
    const uint32_t meta=get32(h+16);
    const uint32_t storedCap=legacy_?meta:(meta&255U);
    const uint32_t storedMinimum=legacy_?30U:((meta>>8)&255U);
    if(!duration_ || duration_>BtsConfig::MaxProfileMs || !count_ || count_>MAX_RUNS ||
       !storedCap || storedCap>100 || storedMinimum>100 || (!legacy_ && (meta>>16)) ||
       (legacy_ && storedCap<30) || file_.size()!=HEADER+count_*RUN)
        return fail("Invalid profile size/cap");
    cap_=uint8_t(storedCap); minimum_=uint8_t(storedMinimum);
    uint32_t total=0,check=legacy_?SEED:mix(SEED,h+16,4);
    // Validate at zero output, servicing the live connection periodically.
    uint8_t b[RUN];
    for(uint32_t i=0;i<count_;++i) {
        if(file_.read(b,RUN)!=RUN) return fail("Truncated profile");
        const uint32_t n=get32(b);
        if(!n || n>duration_-total || b[4]>100) return fail("Invalid profile run");
        total+=n; check=mix(check,b,RUN);
        if((i&31U)==0) { if(service) service(); yield(); }
    }
    if(total!=duration_ || check!=hash_ || !file_.seek(HEADER)) return fail("Profile integrity failed");
    if(!readRun(endAt_,value_)) return fail("Profile first run failed");
    remaining_=count_-1; mode_=Mode::Prepared; return true;
}
void MotorProfile::startPlayback(uint32_t now) {
    if(mode_==Mode::Prepared) { started_=now; mode_=Mode::Playing; awaitingButton_=false; }
}
MotorProfile::Step MotorProfile::advance(uint32_t now,int lastSentPot) {
    if(mode_!=Mode::Playing) return Step::Error;
    const uint32_t t=now-started_;
    if(t<endAt_) return Step::Continue;
    // Never skip a recorded run or send catch-up bursts after a delay.
    if(lastSentPot!=value_ || t-endAt_>BtsConfig::MaxReplayLagMs) {
        fail("Replay timing missed - stopped"); return Step::Error;
    }
    if(!remaining_) {
        if(endAt_!=duration_) { fail("Replay duration mismatch"); return Step::Error; }
        cancel(); return Step::Finished;
    }
    uint32_t length; uint8_t pot;
    if(!readRun(length,pot) || length>duration_-endAt_ || t>=endAt_+length) {
        fail("Replay read/timing error"); return Step::Error;
    }
    --remaining_; endAt_+=length; value_=pot;
    return Step::Continue;
}

bool MotorProfile::beginSession(uint32_t now,const Bts7960Device& device) {
    const auto& s=device.status();
    if(!SessionState::available(s) || s.buttonsBusy || device.buttonPending() || s.target>s.cap)
        return fail("Wait for Dev5 ready and idle");
    // Reuse the transactional file creation, then expand the placeholder.
    if(!beginRecord(now,uint8_t(s.target),uint8_t(s.cap),0)) return false;
    initial_=expected_=SessionState::fromStatus(s);
    if(!initial_.valid()) return fail("Invalid Dev5 initial state");
    uint8_t ext[8]={};
    for(unsigned i=0;i<2;++i) { ext[3*i]=initial_.units[i].power; ext[3*i+1]=initial_.units[i].mode; ext[3*i+2]=initial_.units[i].level; }
    if(file_.write(ext,sizeof(ext))!=sizeof(ext)) return fail("SD session header failed");
    combined_=true; hash_=mix(hash_,ext,sizeof(ext)); buttonCount_=0;
    buttonSerial_=device.buttonAckSerial(); awaitingButton_=false; lastEventAt_=0; peakDuty_=value_;
    return appendEvent(0,value_) || fail("SD initial PWM write failed");
}
bool MotorProfile::appendEvent(uint32_t at,uint8_t code) {
    if(at<lastEventAt_ || at>BtsConfig::MaxProfileMs || count_>=MAX_RUNS ||
       (code>cap_ && (code<BUTTON_BASE || code>BUTTON_BASE+5))) return false;
    uint8_t b[RUN]; put32(b,at); b[4]=code;
    if(file_.write(b,RUN)!=RUN) return false;
    hash_=mix(hash_,b,RUN); lastEventAt_=at; ++count_; return true;
}
bool MotorProfile::sampleSession(uint32_t now,const Bts7960Device& device,bool finalizing) {
    const auto& s=device.status();
    if(!combined_ || mode_!=Mode::Recording || !SessionState::available(s) || s.target>cap_)
        return fail("Session feedback lost");
    const uint32_t t=elapsed(now);
    if(!finalizing && s.target!=value_) {
        if(!appendEvent(t,uint8_t(s.target))) return fail("SD PWM event write failed");
        value_=uint8_t(s.target); if(value_>peakDuty_) peakDuty_=value_;
    }
    if(device.buttonAckSerial()!=buttonSerial_) {
        if(device.buttonAckSerial()!=buttonSerial_+1) return fail("Missed button acknowledgement");
        buttonSerial_=device.buttonAckSerial();
        if(device.buttonAckAccepted()) {
            // The accepted ACK is sent at pulse start, before the new state
            // changes. It must agree with every previously accepted action.
            if(!(expected_==SessionState::fromStatus(s))) return fail("Dev5 pre-press state mismatch");
            const unsigned cmd=device.buttonAckCommand();
            if(!expected_.press(cmd) || !appendEvent(t,uint8_t(BUTTON_BASE+cmd))) return fail("Invalid button event / SD write");
            ++buttonCount_; awaitingButton_=true; buttonAt_=millis();
        }
    }
    if(awaitingButton_ && millis()-buttonAt_>ButtonConfirmMs) return fail("Dev5 pulse not confirmed");
    if(!s.buttonsBusy && !device.buttonPending()) {
        if(!(expected_==SessionState::fromStatus(s))) return fail("Dev5 state changed unexpectedly");
        awaitingButton_=false;
    }
    return true;
}
bool MotorProfile::prepareSession(const uint8_t* h,const std::function<void()>& service) {
    combined_=true; legacy_=false; minimum_=0;
    duration_=get32(h+4); count_=get32(h+8); hash_=get32(h+12);
    const uint32_t meta=get32(h+16);
    uint8_t ext[8];
    if(!duration_ || duration_>BtsConfig::MaxProfileMs || !count_ || count_>MAX_RUNS ||
       !meta || meta>100 || file_.size()!=SESSION_HEADER+count_*RUN ||
       file_.read(ext,sizeof(ext))!=sizeof(ext) || ext[6] || ext[7])
        return fail("Invalid session header");
    cap_=uint8_t(meta);
    for(unsigned i=0;i<2;++i) { initial_.units[i].power=ext[3*i]; initial_.units[i].mode=ext[3*i+1]; initial_.units[i].level=ext[3*i+2]; }
    if(!initial_.valid()) return fail("Invalid session initial state");
    auto verify=initial_; uint32_t prev=0, check=mix(mix(SEED,h+16,4),ext,sizeof(ext));
    peakDuty_=0; buttonCount_=0;
    for(uint32_t i=0;i<count_;++i) {
        uint8_t b[RUN]; if(file_.read(b,RUN)!=RUN) return fail("Truncated session");
        const uint32_t at=get32(b); const uint8_t code=b[4];
        if(at<prev || at>duration_ || (!i && (at || code>cap_))) return fail("Invalid event timing");
        if(code<=cap_) { if(code>peakDuty_) peakDuty_=code; }
        else if(code>=BUTTON_BASE && code<=BUTTON_BASE+5) {
            if(!verify.press(code-BUTTON_BASE))
                return fail("Invalid button sequence");
            ++buttonCount_;
        } else return fail("Invalid event code");
        prev=at; check=mix(check,b,RUN);
        if((i&31U)==0) { if(service) service(); yield(); }
    }
    if(check!=hash_ || !file_.seek(SESSION_HEADER)) return fail("Session integrity failed");
    uint8_t b[RUN]; if(file_.read(b,RUN)!=RUN) return fail("Missing initial PWM");
    value_=b[4]; remaining_=count_-1; expected_=initial_; eventAt_=0;
    if(!nextSessionEvent()) return fail("Session lookahead failed");
    mode_=Mode::Prepared; return true;
}
bool MotorProfile::nextSessionEvent() {
    nextEvent_=remaining_!=0;
    if(!nextEvent_) return true;
    uint8_t b[RUN]; if(file_.read(b,RUN)!=RUN) return false;
    const uint32_t at=get32(b); const uint8_t code=b[4];
    if(at<eventAt_ || at>duration_ || (code>cap_ && (code<BUTTON_BASE || code>BUTTON_BASE+5))) return false;
    eventAt_=at; eventCode_=code; --remaining_; return true;
}
bool MotorProfile::initialMatches(const Bts7960Device& device) const {
    const auto& s=device.status();
    return !combined_ || (SessionState::available(s) && !s.buttonsBusy &&
        !device.buttonPending() && initial_==SessionState::fromStatus(s));
}
String MotorProfile::initialDescription() const {
    String out;
    for(unsigned i=0;i<2;++i) {
        const auto& u=initial_.units[i];
        if(i) out+=" / ";
        out+=String(i+1)+":";
        if(!u.power) out+="OFF";
        else out+=String("M")+String(u.mode)+" L"+String(u.level);
    }
    return out;
}
MotorProfile::Step MotorProfile::advanceSession(uint32_t now,Bts7960Device& device) {
    const auto& s=device.status();
    const auto error=[this](const char* why){ fail(why); return Step::Error; };
    if(mode_!=Mode::Playing || !combined_ || !SessionState::available(s)) return error("Session control lost");
    const uint32_t t=now-started_;
    if(awaitingButton_) {
        if(now-buttonAt_>ButtonConfirmMs) return error("Replay button confirmation timeout");
        if(device.buttonAckSerial()!=buttonSerial_) {
            if(device.buttonAckSerial()!=buttonSerial_+1 || !device.buttonAckAccepted() ||
               device.buttonAckCommand()!=expectedButton_) return error("Replay button refused");
            if(!device.buttonPending() && !s.buttonsBusy) {
                if(!(expected_==SessionState::fromStatus(s))) return error("Replay Dev5 state mismatch");
                awaitingButton_=false;
            }
        }
    } else if(!(expected_==SessionState::fromStatus(s))) return error("Replay Dev5 changed externally");
    if(nextEvent_ && t>=eventAt_) {
        const bool button=eventCode_>=BUTTON_BASE;
        if(t-eventAt_>(button?ButtonReplayLagMs:BtsConfig::MaxReplayLagMs)) return error("Session replay timing missed");
        if(button) {
            if(awaitingButton_ || device.buttonPending() || s.buttonsBusy) return Step::Continue;
            const unsigned cmd=eventCode_-BUTTON_BASE;
            auto next=expected_;
            if(!next.press(cmd)) return error("Replay invalid button");
            if(!device.queueButton(cmd)) return Step::Continue;
            expected_=next; buttonSerial_=device.buttonAckSerial(); expectedButton_=uint8_t(cmd);
            buttonAt_=now; awaitingButton_=true;
        } else {
            // Do not silently skip a PWM change that has not reached the receiver.
            if(s.target!=value_) return Step::Continue;
            value_=eventCode_;
        }
        if(!nextSessionEvent()) return error("Replay SD read failed");
    }
    if(t>=duration_ && !nextEvent_) {
        if(s.target!=value_) {
            if(t-duration_>BtsConfig::MaxReplayLagMs && !awaitingButton_) return error("Final PWM not acknowledged");
            return Step::Continue;
        }
        if(awaitingButton_) { value_=0; return Step::Continue; }
        cancel(); return Step::Finished;
    }
    return Step::Continue;
}

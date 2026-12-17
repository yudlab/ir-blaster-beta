#include "MotorProfile.h"
#include "devices/BtsSerialConfig.h"
#include <cstring>

namespace {
constexpr char DIR[]="/BTS7960";
constexpr uint32_t SEED=2166136261UL;
constexpr uint32_t HEADER=20, RUN=5, MAX_RUNS=100000;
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
    cancel(); error_=reason; Serial.printf("[BTS profile] %s\n",reason); return false;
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
    cancel(); error_="";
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
    if(!append(at-segmentAt_,value_)) return fail("SD recording write failed");
    if(!duration_ || !count_) return fail("Empty or failed recording");
    uint8_t h[HEADER]={}; memcpy(h,"BTR2",4);
    put32(h+4,duration_); put32(h+8,count_); put32(h+12,hash_); put32(h+16,uint32_t(cap_)|(uint32_t(minimum_)<<8));
    const size_t headerSize=HEADER;
    if(!file_.seek(0) || file_.write(h,headerSize)!=headerSize) return fail("SD header write failed");
    file_.flush();
    if(file_.getWriteError()) return fail("SD flush failed");
    file_.close();
    if(storage_.exists(path_) || !storage_.rename(temp_,path_)) return fail("SD final rename failed");
    temp_=""; mode_=Mode::Idle;
    Serial.printf("[BTS profile] Saved %s: %lu ms, %lu runs\n",path_.c_str(),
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
    cancel(); error_=""; path_=path;
    file_=storage_.openFile(path,FILE_READ);
    uint8_t h[HEADER];
    if(!file_ || file_.isDirectory() || file_.read(h,HEADER)!=HEADER)
        return fail("Invalid motor profile");
    if(memcmp(h,"BTR3",4)==0) return fail("Combined Dev5 recording unsupported");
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
    if(mode_==Mode::Prepared) { started_=now; mode_=Mode::Playing;  }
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

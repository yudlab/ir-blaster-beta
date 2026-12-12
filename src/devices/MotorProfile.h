#pragma once
#include <Arduino.h>
#include <FS.h>
#include <functional>
#include "storage/StorageManager.h"
#include "devices/SessionState.h"
class Bts7960Device;

// BTR1/BTR2: 20-byte little-endian header, then 5-byte duration/pot runs.
// BTR3: 28-byte header and timestamped PWM/button events. All formats stream from SD.
class MotorProfile {
public:
    enum class Mode { Idle, Recording, Prepared, Playing };
    enum class Step { Continue, Finished, Error };
    explicit MotorProfile(StorageManager& storage):storage_(storage){}
    bool beginRecord(uint32_t now,uint8_t pot,uint8_t cap,uint8_t minimum);
    bool sample(uint32_t now,uint8_t pot);
    bool beginSession(uint32_t now,const Bts7960Device& device);
    bool sampleSession(uint32_t now,const Bts7960Device& device,bool finalizing=false);
    bool sessionSettled() const { return !awaitingButton_; }
    Step advanceSession(uint32_t now,Bts7960Device& device);
    bool combined() const { return combined_; }
    bool initialMatches(const Bts7960Device& device) const;
    String initialDescription() const;
    uint8_t peakDuty() const { return peakDuty_; }
    uint32_t buttonCount() const { return buttonCount_; }
    bool save(uint32_t now);
    bool prepare(const String& path,const std::function<void()>& service={});
    void startPlayback(uint32_t now);
    Step advance(uint32_t now,int lastSentPot);
    void cancel();
    Mode mode() const { return mode_; }
    uint8_t value() const { return value_; }
    uint8_t cap() const { return cap_; }
    uint8_t minimum() const { return minimum_; }
    bool legacy() const { return legacy_; }
    uint32_t duration() const { return duration_; }
    uint32_t elapsed(uint32_t now) const;
    uint32_t count() const { return count_; }
    const String& path() const { return path_; }
    const String& error() const { return error_; }
private:
    StorageManager& storage_;
    File file_;
    Mode mode_=Mode::Idle;
    String path_,temp_,error_;
    uint32_t started_=0,segmentAt_=0,duration_=0,count_=0,hash_=0;
    uint32_t remaining_=0,endAt_=0;
    uint8_t value_=0,cap_=0,minimum_=30;
    bool legacy_=false, combined_=false, nextEvent_=false, awaitingButton_=false;
    SessionState::Pair initial_, expected_;
    uint32_t eventAt_=0, lastEventAt_=0, buttonSerial_=0, buttonAt_=0, buttonCount_=0;
    uint8_t eventCode_=0, peakDuty_=0, expectedButton_=0;
    bool appendEvent(uint32_t at,uint8_t code);
    bool nextSessionEvent();
    bool prepareSession(const uint8_t* header,const std::function<void()>& service);
    bool append(uint32_t length,uint8_t pot);
    bool readRun(uint32_t& length,uint8_t& pot);
    bool fail(const char* reason);
};

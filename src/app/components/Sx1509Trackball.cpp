#include "Sx1509Trackball.h"
#include "config.h"
#include <Wire.h>

namespace {
constexpr uint8_t INPUT_DISABLE_B=0x00, INPUT_DISABLE_A=0x01;
constexpr uint8_t PULL_UP_B=0x06, PULL_UP_A=0x07, PULL_DOWN_B=0x08, PULL_DOWN_A=0x09;
constexpr uint8_t OPEN_DRAIN_B=0x0A, POLARITY_B=0x0C, POLARITY_A=0x0D;
constexpr uint8_t DIR_B=0x0E, DIR_A=0x0F, DATA_B=0x10, DATA_A=0x11;
constexpr uint8_t CLOCK=0x1E, MISC=0x1F, LED_ENABLE_B=0x20, LED_ENABLE_A=0x21;
// Bank-local mask: IO8-15 map to bits 0-7. Do not use Arduino bit().
constexpr uint8_t bankBit(int p) { return uint8_t(1U << (p & 7)); }
constexpr int ledPins[] = {TrackballConfig::PIN_LED_RED, TrackballConfig::PIN_LED_GREEN,
    TrackballConfig::PIN_LED_BLUE, TrackballConfig::PIN_LED_WHITE};
constexpr uint8_t inputs=bankBit(TrackballConfig::PIN_UP)|bankBit(TrackballConfig::PIN_DOWN)|
    bankBit(TrackballConfig::PIN_LEFT)|bankBit(TrackballConfig::PIN_RIGHT)|bankBit(TrackballConfig::PIN_BUTTON);
constexpr uint8_t outputs=bankBit(ledPins[0])|bankBit(ledPins[1])|bankBit(ledPins[2])|bankBit(ledPins[3]);
static_assert(bankBit(0)==0x01 && bankBit(8)==0x01 && bankBit(12)==0x10 && bankBit(15)==0x80,
    "SX1509 register masks must be bank-local");
static_assert(TrackballConfig::PIN_UP>=0 && TrackballConfig::PIN_UP<8 &&
    TrackballConfig::PIN_DOWN>=0 && TrackballConfig::PIN_DOWN<8 &&
    TrackballConfig::PIN_LEFT>=0 && TrackballConfig::PIN_LEFT<8 &&
    TrackballConfig::PIN_RIGHT>=0 && TrackballConfig::PIN_RIGHT<8 &&
    TrackballConfig::PIN_BUTTON>=0 && TrackballConfig::PIN_BUTTON<8 &&
    ledPins[0]>=12 && ledPins[0]<=15 && ledPins[1]>=12 && ledPins[1]<=15 &&
    ledPins[2]>=12 && ledPins[2]<=15 && ledPins[3]>=12 && ledPins[3]<=15 &&
    outputs==0xF0, "Trackball Hall/button bank A, unique LED pins IO12-15");
static_assert(TrackballConfig::LED_CLOCK_DIVIDER>=1 && TrackballConfig::LED_CLOCK_DIVIDER<=7,
    "SX1509 LED clock divider must be 1-7");
// IO12-15 each have TOn, IOn, Off, TRise, TFall registers.
constexpr uint8_t timingBase(int pin) { return uint8_t(0x55+5*(pin-12)); }
bool readReg(uint8_t reg,uint8_t& value) {
    Wire.beginTransmission(TrackballConfig::ADDRESS);
    Wire.write(reg);
    const uint8_t status = Wire.endTransmission(false);
    if (status != 0) {
        Serial0.printf("[SX1509] Read reg 0x%02X: I2C error %u\n", reg, status);
        return false;
    }
    if (Wire.requestFrom(static_cast<int>(TrackballConfig::ADDRESS),1)!=1) {
        Serial0.printf("[SX1509] Read reg 0x%02X: no data\n", reg);
        return false;
    }
    value=Wire.read(); return true;
}
bool writeReg(uint8_t reg,uint8_t value) {
    Wire.beginTransmission(TrackballConfig::ADDRESS);
    Wire.write(reg); Wire.write(value);
    const uint8_t status = Wire.endTransmission();
    if (status != 0) Serial0.printf("[SX1509] Write reg 0x%02X: I2C error %u\n", reg, status);
    return status==0;
}
bool modify(uint8_t reg,uint8_t mask,uint8_t value) {
    uint8_t old;
    return readReg(reg,old)&&writeReg(reg,(old&~mask)|(value&mask));
}
bool writeBrightness(int channel,uint8_t brightness) {
    return writeReg(timingBase(ledPins[channel])+1,brightness);
}
}
bool Sx1509Trackball::configure() {
    // Keep Hall inputs unchanged; initialise the LED bank independently.
    if (!modify(DIR_A,inputs,inputs) ||
        !modify(LED_ENABLE_A,inputs,0) ||
        !modify(INPUT_DISABLE_A,inputs,0) ||
        !modify(POLARITY_A,inputs,0) ||
        !modify(PULL_DOWN_A,inputs,0) ||
        !modify(PULL_UP_A,inputs,inputs)) return false;
    return configureLedOutputs();
}
bool Sx1509Trackball::configureLedOutputs() {
    // First make LED pins high impedance and disable the LED engine. Set
    // output polarity/latch before enabling the selected electrical mode.
    if(!modify(DIR_B,outputs,outputs) ||
       !modify(LED_ENABLE_B,outputs,0) ||
       !modify(POLARITY_B,outputs,0) ||
       !modify(PULL_UP_B,outputs,0) ||
       !modify(PULL_DOWN_B,outputs,0) ||
       !modify(INPUT_DISABLE_B,outputs,outputs)) return false;
    if(TrackballConfig::LED_DIRECT_ACTIVE_HIGH) {
        uint8_t raw;
        if(!readReg(DATA_B,raw)) return false;
        // IO8-11 are unused on this board; preserve their latch baseline.
        _bankBBase=raw & ~outputs;
        _lastLedBits=0; _lastLedWriteAt=millis();
        if(!writeReg(DATA_B,_bankBBase) || !modify(OPEN_DRAIN_B,outputs,0) ||
           !modify(DIR_B,outputs,0)) return false;
        Serial0.println("[SX1509] LEDs: direct active-high GPIO PWM");
        return true;
    }
    // The SX1509 LED engine sinks current; use an external inverting
    // high-side driver for active-high trackball channels in this mode.
    if(!modify(DATA_B,outputs,outputs) ||
       !modify(OPEN_DRAIN_B,outputs,outputs) ||
       !modify(CLOCK,0x60,0x40) ||
       !modify(MISC,0xF0,TrackballConfig::LED_CLOCK_DIVIDER<<4)) return false;
    for(int channel=0;channel<4;++channel) {
        const uint8_t reg=timingBase(ledPins[channel]);
        if(!writeReg(reg,0) || !writeReg(reg+1,_brightness[channel]) ||
           !writeReg(reg+2,0) || !writeReg(reg+3,0) ||
           !writeReg(reg+4,0)) return false;
    }
    if(!modify(DIR_B,outputs,0) || !modify(LED_ENABLE_B,outputs,outputs) ||
       !modify(DATA_B,outputs,0)) return false;
    Serial0.println("[SX1509] LEDs: open-drain hardware PWM");
    return true;
}
bool Sx1509Trackball::begin() {
    _sampleValid=false;
    _rawInputs=0xFF;
    _lastAttempt=millis();
    Wire.beginTransmission(TrackballConfig::ADDRESS);
    const uint8_t status = Wire.endTransmission();
    if (status != 0) {
        _ready = false;
        Serial0.printf("[SX1509] No ACK at 0x%02X (Wire error %u); retrying\n", TrackballConfig::ADDRESS, status);
        return false;
    }
    _ready=configure();
    if (!_ready) Serial0.println("[SX1509] Address ACK received but register configuration failed");
    Serial0.printf("[SX1509] Trackball 0x%02X: %s\n",TrackballConfig::ADDRESS,
        _ready?"ready (LED IO12-15)":"not ready; retrying");
    return _ready;
}
void Sx1509Trackball::offline() {
    if(_ready) Serial0.println("[SX1509] Trackball disconnected");
    _ready=false; _sampleValid=false; _lastAttempt=millis();
    _rawInputs=0xFF;
}
bool Sx1509Trackball::sample(uint8_t& levels,bool& buttonHigh,uint32_t now) {
    if(!_ready) {
        if(now-_lastAttempt>=TrackballConfig::RETRY_MS) begin();
        return false;
    }
    uint8_t raw;
    if(!readReg(DATA_A,raw)){offline();return false;}
    _rawInputs=raw;
    _sampleValid=true;
    levels=((raw&bankBit(TrackballConfig::PIN_UP))?1:0)|
        ((raw&bankBit(TrackballConfig::PIN_DOWN))?2:0)|
        ((raw&bankBit(TrackballConfig::PIN_LEFT))?4:0)|
        ((raw&bankBit(TrackballConfig::PIN_RIGHT))?8:0);
    buttonHigh=(raw&bankBit(TrackballConfig::PIN_BUTTON))!=0;
    return true;
}
void Sx1509Trackball::setBrightness(int channel,uint8_t brightness) {
    if(channel<0||channel>3)return;
    if(_brightness[channel]==brightness)return;
    _brightness[channel]=brightness;
    if(_ready && !TrackballConfig::LED_DIRECT_ACTIVE_HIGH && !writeBrightness(channel,brightness))offline();
}
void Sx1509Trackball::setLed(int channel,bool on) {
    setBrightness(channel,on?TrackballConfig::LED_ON_BRIGHTNESS:0);
}
void Sx1509Trackball::setRGBW(uint8_t red,uint8_t green,uint8_t blue,uint8_t white) {
    setBrightness(0,red); setBrightness(1,green);
    setBrightness(2,blue); setBrightness(3,white);
}
void Sx1509Trackball::allOff() { setRGBW(0,0,0,0); }

void Sx1509Trackball::updateLedOutput(uint32_t now) {
    if(!_ready || !TrackballConfig::LED_DIRECT_ACTIVE_HIGH) return;
    // One bank write only when the output bits actually change. No delay or
    // catch-up bursts; all timing is cooperative with motor/network tasks.
    const uint32_t phase=now%TrackballConfig::LED_FRAME_MS;
    uint8_t bits=0;
    for(int ch=0;ch<4;++ch) {
        const uint32_t on=(uint32_t(_brightness[ch])*TrackballConfig::LED_FRAME_MS+127)/255;
        if(phase<on) bits|=bankBit(ledPins[ch]);
    }
    // Reassert the complete LED bank, clearing stale red/green bits.
    if(bits==_lastLedBits && now-_lastLedWriteAt<250) return;
    if(!writeReg(DATA_B,_bankBBase|bits)) { offline(); return; }
    _lastLedBits=bits; _lastLedWriteAt=now;
}

void Sx1509Trackball::printLedDiagnostics() {
    uint8_t data=0, dir=0, drain=0, enable=0;
    const bool ok=_ready && readReg(DATA_B,data) && readReg(DIR_B,dir) &&
        readReg(OPEN_DRAIN_B,drain) && readReg(LED_ENABLE_B,enable);
    Serial0.printf("[LED] ready=%u readback=%u RGBW=%u,%u,%u,%u expectedIO=0x%02X DATA_B=0x%02X DIR_B=0x%02X OD_B=0x%02X LED_EN_B=0x%02X\n",
        unsigned(_ready),unsigned(ok),unsigned(_brightness[0]),unsigned(_brightness[1]),unsigned(_brightness[2]),unsigned(_brightness[3]),
        unsigned(_lastLedBits),unsigned(data),unsigned(dir),unsigned(drain),unsigned(enable));
}

#include "Sx1509Trackball.h"
#include "config.h"
#include <Wire.h>
namespace {
constexpr uint8_t DATA_A=0x11, DATA_B=0x10, DIR_A=0x0F, DIR_B=0x0E;
constexpr uint8_t PULL_UP_A=0x07, PULL_DOWN_A=0x09, OPEN_DRAIN_B=0x0A, LED_ENABLE_B=0x20;
constexpr uint8_t bit(int p) { return uint8_t(1U << (p & 7)); }
constexpr uint8_t inputs=bit(TrackballConfig::PIN_UP)|bit(TrackballConfig::PIN_DOWN)|bit(TrackballConfig::PIN_LEFT)|bit(TrackballConfig::PIN_RIGHT)|bit(TrackballConfig::PIN_BUTTON);
constexpr uint8_t outputs=bit(TrackballConfig::PIN_LED_RED)|bit(TrackballConfig::PIN_LED_GREEN)|bit(TrackballConfig::PIN_LED_BLUE)|bit(TrackballConfig::PIN_LED_WHITE);
static_assert(TrackballConfig::PIN_UP < 8 && TrackballConfig::PIN_DOWN < 8 && TrackballConfig::PIN_LEFT < 8 && TrackballConfig::PIN_RIGHT < 8 && TrackballConfig::PIN_BUTTON < 8 && TrackballConfig::PIN_LED_RED >= 8 && TrackballConfig::PIN_LED_GREEN >= 8 && TrackballConfig::PIN_LED_BLUE >= 8 && TrackballConfig::PIN_LED_WHITE >= 8, "Inputs bank A, LEDs bank B");
bool readReg(uint8_t reg,uint8_t& value) {
    Wire.beginTransmission(TrackballConfig::ADDRESS); Wire.write(reg);
    if(Wire.endTransmission(false)!=0 || Wire.requestFrom(static_cast<int>(TrackballConfig::ADDRESS),1)!=1) return false;
    value=Wire.read(); return true;
}
bool writeReg(uint8_t reg,uint8_t value) {
    Wire.beginTransmission(TrackballConfig::ADDRESS); Wire.write(reg); Wire.write(value);
    return Wire.endTransmission()==0;
}
bool modify(uint8_t reg,uint8_t mask,uint8_t value) {
    uint8_t old; return readReg(reg,old)&&writeReg(reg,(old&~mask)|(value&mask));
}
}
bool Sx1509Trackball::configure() {
    const uint8_t ledBits=TrackballConfig::LED_ACTIVE_HIGH?_ledState:uint8_t(~_ledState);
    return modify(DIR_A,inputs,inputs)&&modify(PULL_DOWN_A,inputs,0)&&modify(PULL_UP_A,inputs,inputs)&&
        modify(LED_ENABLE_B,outputs,0)&&modify(OPEN_DRAIN_B,outputs,0)&&readReg(DATA_B,_bankB)&&
        writeReg(DATA_B,_bankB=(_bankB&~outputs)|(ledBits&outputs))&&modify(DIR_B,outputs,0);
}
bool Sx1509Trackball::begin() {
    _lastAttempt=millis(); _ready=configure();
    Serial0.printf("[SX1509] Trackball 0x%02X: %s\n",TrackballConfig::ADDRESS,_ready?"ready":"not ready; retrying");
    return _ready;
}
void Sx1509Trackball::offline() {
    if(_ready) Serial0.println("[SX1509] Trackball disconnected");
    _ready=false; _lastAttempt=millis();
}
bool Sx1509Trackball::sample(uint8_t& levels,bool& buttonHigh,uint32_t now) {
    if(!_ready) {
        if(now-_lastAttempt>=TrackballConfig::RETRY_MS) begin();
        return false;
    }
    uint8_t raw;
    if(!readReg(DATA_A,raw)){offline();return false;}
    levels=((raw&bit(TrackballConfig::PIN_UP))?1:0)|((raw&bit(TrackballConfig::PIN_DOWN))?2:0)|((raw&bit(TrackballConfig::PIN_LEFT))?4:0)|((raw&bit(TrackballConfig::PIN_RIGHT))?8:0);
    buttonHigh=(raw&bit(TrackballConfig::PIN_BUTTON))!=0;
    return true;
}
void Sx1509Trackball::setLed(int channel,bool on) {
    const int pins[]={TrackballConfig::PIN_LED_RED,TrackballConfig::PIN_LED_GREEN,TrackballConfig::PIN_LED_BLUE,TrackballConfig::PIN_LED_WHITE};
    if(channel<0||channel>3)return;
    const uint8_t mask=bit(pins[channel]);
    _ledState=on?(_ledState|mask):(_ledState&~mask);
    if(!_ready)return;
    const uint8_t value=(on==TrackballConfig::LED_ACTIVE_HIGH)?(_bankB|mask):(_bankB&~mask);
    if(!writeReg(DATA_B,value))offline();else _bankB=value;
}

#include "Potentiometer.h"
#include "config.h"
#include <Wire.h>

namespace {
// AIN0 vs GND, +/-4.096 V range (125 uV/count), continuous,
// 128 samples/s, comparator disabled. Input must still remain within supply rails.
constexpr uint16_t CONFIG = 0x4283;
}

bool Potentiometer::configure() {
    Wire.beginTransmission(PotConfig::ADC_ADDRESS);
    Wire.write(uint8_t(1));
    Wire.write(uint8_t(CONFIG >> 8));
    Wire.write(uint8_t(CONFIG & 0xFF));
    return Wire.endTransmission() == 0;
}

bool Potentiometer::readRegister(uint8_t reg, uint16_t& value) {
    Wire.beginTransmission(PotConfig::ADC_ADDRESS);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<int>(PotConfig::ADC_ADDRESS), 2) != 2) return false;
    const uint8_t high = Wire.read();
    const uint8_t low = Wire.read();
    value = (uint16_t(high) << 8) | low;
    return true;
}

void Potentiometer::update(uint32_t now) {
    const uint32_t interval = _configured ? PotConfig::SAMPLE_MS : PotConfig::RETRY_MS;
    if (_attempted && now - _lastPoll < interval) return;
    _attempted = true;
    _lastPoll = now;
    if (!_configured) {
        _configured = configure();
        _valid = false;
        return; // Wait until next poll for conversion; never block for ADC.
    }
    uint16_t cfg = 0, value = 0;
    if (!readRegister(1, cfg) || (cfg & 0x7FFF) != CONFIG ||
        !readRegister(0, value)) {
        _configured = false;
        _valid = false;
        return;
    }
    _raw = static_cast<int16_t>(value);
    _valid = true;
}

int Potentiometer::millivolts() const {
    return (int32_t(_raw) * 125) / 1000;
}

int Potentiometer::percentage() const {
    const int mv = constrain(millivolts(), 0, PotConfig::FULL_SCALE_MV);
    return (mv * 100 + PotConfig::FULL_SCALE_MV / 2) / PotConfig::FULL_SCALE_MV;
}

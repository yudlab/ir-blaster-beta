#include "Potentiometer.h"
#include "config.h"
#include <Wire.h>
#include <esp_efuse.h>
#include <esp_efuse_table.h>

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

void Potentiometer::updateNative(uint32_t now) {
    if (_strapBlocked || (_attempted && now - _lastPoll < PotConfig::SAMPLE_MS)) return;
    _attempted = true;
    _lastPoll = now;
    if (!_configured) {
        // Read only. Verify with the pot disconnected before wiring.
        if (esp_efuse_read_field_bit(ESP_EFUSE_STRAP_JTAG_SEL)) {
            _strapBlocked = true;
            _valid = false;
            Serial0.println("[POT] GPIO3 blocked: STRAP_JTAG_SEL is set; do not connect");
            return;
        }
        analogReadResolution(12);
        analogSetPinAttenuation(PotConfig::PIN_ADC, ADC_11db);
        _configured = true;
        Serial0.println("[POT] GPIO3 ADC1 enabled; STRAP_JTAG_SEL=0");
    }
    uint32_t rawSum = 0, mvSum = 0;
    for (int i = 0; i < 4; ++i) {
        rawSum += analogRead(PotConfig::PIN_ADC);
        mvSum += analogReadMilliVolts(PotConfig::PIN_ADC);
    }
    _raw = static_cast<int16_t>(rawSum / 4);
    _nativeMv = static_cast<int>(mvSum / 4);
    _valid = true;
}

void Potentiometer::update(uint32_t now) {
    if (!PotConfig::USE_EXTERNAL_ADC) {
        updateNative(now);
        return;
    }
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
    if (!PotConfig::USE_EXTERNAL_ADC) return _nativeMv;
    return (int32_t(_raw) * 125) / 1000;
}

int Potentiometer::percentage() const {
    int percent;
    if (!PotConfig::USE_EXTERNAL_ADC) {
        percent = (int32_t(constrain(int(_raw), 0, 4095)) * 100 + 2047) / 4095;
    } else {
        const int mv = constrain(millivolts(), 0, PotConfig::FULL_SCALE_MV);
        percent = (mv * 100 + PotConfig::FULL_SCALE_MV / 2) / PotConfig::FULL_SCALE_MV;
    }
    return PotConfig::INVERT_PERCENTAGE ? 100 - percent : percent;
}

#include "app/Application.h"

namespace {
const char* level(bool high) { return high ? "HIGH" : "LOW"; }
}

void Application::updatePinObserver() {
    // Only poll optional ADC when observer is open; no extra bus load elsewhere.
    if (_screen != Screen::PIN_OBSERVER) return;
    const uint32_t now = millis();
    if (now - _lastPinObserver < PotConfig::SAMPLE_MS) return;
    renderPinObserver(false);
}

void Application::renderPinObserver(bool initial) {
    const uint32_t now = millis();
    _lastPinObserver = now;
    _pot.update(now);
    String rows[7];
    if (PotConfig::USE_EXTERNAL_ADC) {
        rows[0] = "ADS1115 0x48 A0: ";
        rows[0] += _pot.valid() ? "ONLINE" : "NO DATA / RETRY";
    } else {
        rows[0] = "GPIO3 ADC1: ";
        rows[0] += _pot.strapBlocked() ? "BLOCKED / JTAG STRAP" :
            (_pot.valid() ? "READY / STRAP=0" : "NO DATA");
    }
    if (_pot.valid()) {
        rows[1] = String("ADC raw: ") + _pot.raw() + "  " + _pot.millivolts() + " mV";
        rows[2] = String("POT level: ") + _pot.percentage() + (PotConfig::INVERT_PERCENTAGE ? "% (reversed)" :
            (PotConfig::USE_EXTERNAL_ADC ? "% (voltage)" : "% (ADC scale)"));
    } else {
        rows[1] = "ADC raw: --    Voltage: --";
        rows[2] = "POT level: --";
    }
    const bool ready = _trackball.inputsReady();
    rows[3] = "SX1509 0x3E: ";
    rows[3] += ready ? "ONLINE" : "NO DATA";
    rows[4] = "IO5 POT switch: ";
    if (ready) {
        rows[4] += _trackball.potSwitchHigh() ? "OFF" : "ON";
        rows[4] += _trackball.rawPotSwitchHigh() ? " (raw HIGH)" : " (raw LOW)";
        const uint8_t raw = _trackball.rawInputs();
        rows[5] = String("IO0-4 U/D/L/R/B: ") + ((raw & 1) ? "1" : "0") + "/" +
            ((raw & 2) ? "1" : "0") + "/" + ((raw & 4) ? "1" : "0") + "/" +
            ((raw & 8) ? "1" : "0") + "/" + ((raw & 16) ? "1" : "0");
    } else {
        rows[4] += "--";
        rows[5] = "IO0-4 U/D/L/R/B: --";
    }
    rows[6] = String("GPIO0 BOOT: ") + level(digitalRead(InputConfig::PIN_BOOT) != LOW);
    _display.drawPinObserver(rows, initial);
}

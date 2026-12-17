#include <Arduino.h>
#include <esp_arduino_version.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include "config.h"
#include "app/Application.h"

Application app;

void setup() {
    // Native USB CDC diagnostics; UART0 GPIO43/44 belong only to the motor link.
    Serial.begin(BoardConfig::SERIAL_BAUD);

    const uint32_t serialWaitStart = millis();
    while (!Serial && millis() - serialWaitStart < 1500) {
        delay(10);
    }
    delay(100);

    Serial.println();
    Serial.println("================================================");
    Serial.println("ESP IR Blaster booting");
    Serial.printf("Board: %s\n", BoardConfig::NAME);
    Serial.printf("CPU: %lu MHz | Free heap: %u | PSRAM: %u\n",
                   static_cast<unsigned long>(getCpuFrequencyMhz()),
                   static_cast<unsigned>(ESP.getFreeHeap()),
                   static_cast<unsigned>(ESP.getFreePsram()));
    Serial.printf("Arduino ESP32: %s | SDK: %s | Reset reason: %d\n",
                   ESP_ARDUINO_VERSION_STR, ESP.getSdkVersion(), static_cast<int>(esp_reset_reason()));
    Serial.printf("Internal heap: %u free, largest block %u | PSRAM total: %u\n",
                   static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                   static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                   static_cast<unsigned>(ESP.getPsramSize()));
    if (!psramFound()) Serial.println("[MEM] PSRAM not detected; using internal RAM.");
    Serial.println("Native USB CDC diagnostics enabled");
    Serial.println("================================================");
    Serial.flush();

    app.begin();
    Serial.println("[BOOT] Application initialisation complete");
}

void loop() {
    app.update();
}

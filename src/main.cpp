#include <Arduino.h>
#include <esp_arduino_version.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include "config.h"
#include "app/Application.h"

Application app;

void setup() {
    // Serial0 is the hardware UART connected to the USB-to-UART bridge
    // (typically /dev/ttyUSB0). Keep Serial available for native USB CDC/HID.
    Serial0.begin(BoardConfig::SERIAL_BAUD);
    Serial.begin(BoardConfig::SERIAL_BAUD);

    const uint32_t serialWaitStart = millis();
    while (!Serial0 && millis() - serialWaitStart < 1500) {
        delay(10);
    }
    delay(100);

    Serial0.println();
    Serial0.println("================================================");
    Serial0.println("ESP IR Blaster booting");
    Serial0.printf("Board: %s\n", BoardConfig::NAME);
    Serial0.printf("CPU: %lu MHz | Free heap: %u | PSRAM: %u\n",
                   static_cast<unsigned long>(getCpuFrequencyMhz()),
                   static_cast<unsigned>(ESP.getFreeHeap()),
                   static_cast<unsigned>(ESP.getFreePsram()));
    Serial0.printf("Arduino ESP32: %s | SDK: %s | Reset reason: %d\n",
                   ESP_ARDUINO_VERSION_STR, ESP.getSdkVersion(), static_cast<int>(esp_reset_reason()));
    Serial0.printf("Internal heap: %u free, largest block %u | PSRAM total: %u\n",
                   static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                   static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                   static_cast<unsigned>(ESP.getPsramSize()));
    if (!psramFound()) Serial0.println("[MEM] PSRAM not detected; using internal RAM.");
    Serial0.println("Verbose UART logging: enabled (UART0 / Serial0)");
    Serial0.println("================================================");
    Serial0.flush();

    app.begin();
    Serial0.println("[BOOT] Application initialisation complete");
}

void loop() {
    app.update();
}
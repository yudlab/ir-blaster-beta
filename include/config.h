#pragma once

#include <Arduino.h>

// Target: GOOUUU ESP32-S3-CAM N16R8.
// Camera, SD, PSRAM and onboard LED pins remain reserved.

namespace BoardConfig {
    constexpr char NAME[] = "GOOUUU ESP32-S3-CAM N16R8";
    constexpr uint32_t SERIAL_BAUD = 115200;
}

namespace DisplayConfig {
    constexpr int WIDTH = 240;
    constexpr int HEIGHT = 320;
    // ST7789 landscape orientation: rotate the native 240 x 320 panel 90 degrees clockwise (320 x 240).
    constexpr uint8_t ROTATION = 3;
    constexpr int PIN_SCLK = 42;
    constexpr int PIN_MOSI = 41;
    constexpr int PIN_MISO = -1;
    constexpr int PIN_CS = 47;
    constexpr int PIN_DC = 45;
    // Hardware reset is tied high externally; use the controller's software reset.
    constexpr int PIN_RESET = -1;
    constexpr int PIN_BACKLIGHT = -1;
    constexpr bool BACKLIGHT_ACTIVE_HIGH = true;
    constexpr bool STARTUP_COLOR_TEST = true;
    constexpr uint32_t SPI_CLOCK_HZ = 10000000;
}

// Onboard BOOT button (active LOW, with internal pull-up).
namespace InputConfig {
    constexpr int PIN_BOOT = 0;
    constexpr uint32_t DEBOUNCE_MS = 35;
    constexpr uint32_t STARTUP_SETTLE_MS = 500;
    constexpr uint32_t STARTUP_QUIET_MS = 150;
    constexpr uint32_t DOUBLE_PRESS_WINDOW_MS = 1000;
    constexpr uint32_t HOLD_TO_HOME_MS = 800;
}

// SX1509 I2C bus; separate from camera SCCB.
namespace I2CConfig {
    constexpr int PIN_SDA = 14;
    constexpr int PIN_SCL = 21;
    constexpr uint32_t CLOCK_HZ = 100000; // Conservative bring-up speed for soldered wires.
    constexpr uint8_t SX1509_PRIMARY_ADDRESS = 0x3E;
    constexpr uint8_t SX1509_SECONDARY_ADDRESS = 0x3F;
}

// IR signals use native ESP32-S3 RMT GPIOs; do not route through SX1509.
namespace IRConfig {
    constexpr int PIN_TX = 1;
    constexpr int PIN_RX = 2;
    constexpr bool RX_INVERTED = true;
    constexpr uint32_t DEFAULT_CARRIER_HZ = 38000;
}

// BlackBerry trackball: pin numbers refer to SX1509 I/O, not ESP GPIO.
namespace TrackballConfig {
    constexpr uint8_t ADDRESS = I2CConfig::SX1509_PRIMARY_ADDRESS;
    constexpr int PIN_UP = 0;
    constexpr int PIN_DOWN = 1;
    constexpr int PIN_LEFT = 2;
    constexpr int PIN_RIGHT = 3;
    constexpr int PIN_BUTTON = 4;
    constexpr uint32_t RETRY_MS = 2000;
    constexpr uint16_t I2C_TIMEOUT_MS = 10;
    constexpr int PIN_LED_RED = 12;
    constexpr int PIN_LED_GREEN = 13;
    constexpr int PIN_LED_BLUE = 14;
    constexpr int PIN_LED_WHITE = 15;
    // Direct active-high trackball inputs: push-pull GPIO, cooperative PWM.
    // Set false ONLY if wired through inverting high-side drivers or sink LEDs.
    constexpr bool LED_DIRECT_ACTIVE_HIGH = true;
    constexpr uint8_t LED_ON_BRIGHTNESS = 255;
    constexpr uint8_t LED_YELLOW_RED = 255, LED_YELLOW_GREEN = 255;
    constexpr uint8_t LED_CLOCK_DIVIDER = 1;
    constexpr uint32_t LED_IDLE_PERIOD_MS = 1600, LED_IDLE_ON_MS = 250;
    constexpr uint32_t LED_LOADING_PERIOD_MS = 300, LED_LOADING_ON_MS = 150;
    constexpr uint32_t LED_TASK_PERIOD_MS = 2000, LED_TASK_FADE_MS = 800;
    constexpr uint32_t LED_FRAME_MS = 16;
    constexpr uint32_t LED_ANIMATION_MS = 25;
    constexpr bool INPUT_ACTIVE_LOW = true;
    constexpr uint32_t POLL_MS = 2;
    // Navigation only: deliberate horizontal rolls; USB pointer is unfiltered.
    constexpr uint16_t NAV_HORIZONTAL_EDGES = 3;
    constexpr uint32_t NAV_HORIZONTAL_WINDOW_MS = 350;
    constexpr uint32_t NAV_VERTICAL_GUARD_MS = 120;
    constexpr uint32_t NAV_HORIZONTAL_RELEASE_MS = 200;
}

// Switched potentiometer: native ADC by default; optional external ADC.
namespace PotConfig {
    constexpr bool USE_EXTERNAL_ADC = false;
    constexpr bool INVERT_PERCENTAGE = true; // Reverse knob direction; raw ADC stays physical.
    constexpr int PIN_ADC = 3; // ADC1_CH2; verify STRAP_JTAG_SEL=0 before wiring.
    constexpr uint8_t ADC_ADDRESS = 0x48; // ADS1115 ADDR tied to GND.
    constexpr uint32_t SAMPLE_MS = 100;
    constexpr uint32_t RETRY_MS = 2000;
    constexpr int FULL_SCALE_MV = 3300; // Nominal pot supply, not mechanical angle.
}

// Reserved connector design; no card outputs or power enabled by firmware.
namespace CardSlotConfig {
    constexpr uint8_t ADDRESS = I2CConfig::SX1509_SECONDARY_ADDRESS;
    constexpr int PIN_DIGITAL[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    constexpr int CONTACT_COUNT = 12; // 1 GND, 2 switched 3.3 V, 3-12 digital.
}
// Native UART0 is dedicated to the Arduino Mega link. Isolate any onboard
// USB-UART bridge TX from GPIO44 before connecting the level-shifted Mega TX.
namespace EquipmentPortConfig {
    constexpr int CONTACT_COUNT = 6;
    constexpr int PIN_RX = 44;
    constexpr int PIN_TX = 43;
    constexpr uint32_t BAUD = 115200;
    constexpr int PIN_AUX = -1;
}

// GOOUUU onboard microSD slot: SD_MMC, 1-bit mode.
namespace SDConfig {
    constexpr int PIN_CMD = 38;
    constexpr int PIN_CLK = 39;
    constexpr int PIN_D0 = 40;
    constexpr char MOUNT_POINT[] = "/sdcard";
}

namespace CameraConfig {
    constexpr int PIN_SIOD = 4, PIN_SIOC = 5, PIN_VSYNC = 6, PIN_HREF = 7;
    constexpr int PIN_Y2 = 11, PIN_Y3 = 9, PIN_Y4 = 8, PIN_Y5 = 10;
    constexpr int PIN_Y6 = 12, PIN_Y7 = 18, PIN_Y8 = 17, PIN_Y9 = 16;
    constexpr int PIN_PCLK = 13, PIN_XCLK = 15, PIN_PWDN = -1, PIN_RESET = -1;
}
namespace ReservedPins {
    constexpr int CAMERA[] = {4,5,6,7,8,9,10,11,12,13,15,16,17,18};
    constexpr int SD_CARD[] = {38, 39, 40};
    constexpr int RGB_LED = 48;
    // GPIO26-37 are connected to flash/PSRAM resources on N16R8 modules.
}

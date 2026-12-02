# ESP-IR-Blaster hardware pinout

Target: GOOUUU ESP32-S3-CAM N16R8. Camera support has been removed. Camera GPIOs are now used by the trackball.

| Function | GPIO |
|---|---:|
| IR transmitter | 1 |
| IR receiver | 2 |
| Trackball UP | 4 |
| Trackball DOWN | 5 |
| Trackball LEFT | 6 |
| Trackball RIGHT | 7 |
| Trackball LED red | 8 |
| Trackball LED green | 9 |
| Trackball LED blue | 10 |
| Trackball LED white | 11 |
| SX1509 I2C SDA | 14 |
| SX1509 I2C SCL | 21 |
| SD_MMC CMD | 38 |
| SD_MMC CLK | 39 |
| SD_MMC D0 | 40 |
| TFT MOSI | 41 |
| TFT SCLK | 42 |
| TFT DC | 45 |
| TFT CS | 47 |
| Onboard RGB LED | 48 |
| BOOT / select | 0 |

## Trackball signal assumptions

The firmware currently configures the four Hall-effect direction inputs as INPUT_PULLUP and counts HIGH-to-LOW transitions. The four LED channels are independent active-HIGH outputs. Serial monitor commands: LED R, LED G, LED B, LED W, LED TEST, and LED OFF.

Use the trackball module's correct supply voltage and a suitable current-limiting resistor or driver for each LED channel. Do not connect a 5 V logic output directly to an ESP32-S3 GPIO. Verify the module's signal polarity and LED input polarity before connecting power.

## Expansion

The SX1509 I2C detection and register-level driver are retained for future expansion. The trackball no longer depends on the expander.

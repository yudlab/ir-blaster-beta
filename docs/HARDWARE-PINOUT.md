# ESP-IR-Blaster hardware pinout

Target: GOOUUU ESP32-S3-CAM N16R8. Camera restored; trackball uses one SX1509 at address 0x3E.

| ESP32 function | GPIO |
|---|---:|
| BOOT | 0 |
| IR TX / RX | 1 / 2 |
| Camera SCCB SDA / SCL | 4 / 5 |
| Camera VSYNC / HREF | 6 / 7 |
| Camera D0-D7 | 11, 9, 8, 10, 12, 18, 17, 16 |
| Camera PCLK / XCLK | 13 / 15 |
| SX1509 SDA / SCL | 14 / 21 |
| USB native D- / D+ | 19 / 20 |
| SD CMD / CLK / D0 | 38 / 39 / 40 |
| TFT MOSI / SCLK / DC / CS | 41 / 42 / 45 / 47 |
| Onboard RGB LED | 48 |

| BlackBerry trackball label | SX1509 I/O |
|---|---:|
| UP | 0 |
| DOWN | 1 |
| LEFT | 2 |
| RIGHT | 3 |
| Button | 4 |
| Red | 8 |
| Green | 9 |
| Blue | 10 |
| White | 11 |

Power SX1509 at 3.3 V logic, common ground, and set address straps for 0x3E. Use the trackball's rated supply and 3.3 V-compatible signals. Verify LED polarity and current limiting; use a suitable driver if LED current exceeds expander ratings. Do not connect the old direct trackball wiring to camera pins. Keep GPIO19/20 for USB. IO5-7 and IO12-15 remain unused. Direction labels refer to the module silkscreen; existing physical rotation mapping is preserved. BOOT remains available alongside the ball button. LED channels are on/off, not PWM.

The SX1509 is sampled in one bank read every 2 ms when the application loop is free. Missing devices are retried every 2 seconds. No GPIO fallback to camera pins. Fast movement can be missed during blocking operations. IR remains native RMT.

## Camera and QR

Camera menu: Take Photo (JPEG preview, select to save in /DCIM) or Scan QR Code (grayscale preview, automatic detection, select to save original decoded bytes in /QR_CODES). Back discards an unsaved QR. Files use unique names even after reboot. QR mode requires working PSRAM; photo mode can attempt a single DRAM buffer if PSRAM is unavailable. Camera is released on exit. The preview displays a shortened printable representation; saved bytes are not truncated or automatically executed.

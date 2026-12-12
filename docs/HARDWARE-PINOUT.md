# ESP-IR-Blaster hardware pinout

Target: GOOUUU ESP32-S3-CAM N16R8. Camera restored; trackball uses one SX1509 at address 0x3E.

| ESP32 function | GPIO |
|---|---:|
| BOOT | 0 |
| IR TX / RX | 1 / 2 |
| POT ADC (conditional, see below) | 3 |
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
| Red | 12 |
| Green | 13 |
| Blue | 14 |
| White | 15 |

Power SX1509 at 3.3 V logic, common ground, and set address straps for 0x3E. Use the trackball's rated supply and 3.3 V-compatible signals. Verify LED polarity and current limiting; use a suitable driver if LED current exceeds expander ratings. Do not connect the old direct trackball wiring to camera pins. Keep GPIO19/20 for USB. IO5–11 remain unused; the potentiometer switch is no longer used. Direction labels refer to the module silkscreen; existing physical rotation mapping is preserved. BOOT remains available alongside the ball button. LED channels default to active-high push-pull GPIO with cooperative PWM; open-drain hardware PWM remains optional.

The SX1509 is sampled in one bank read every 2 ms when the application loop is free. Missing devices are retried every 2 seconds. No GPIO fallback to camera pins. Fast movement can be missed during blocking operations. IR remains native RMT.

## Camera and QR

Camera menu: Take Photo (JPEG preview, select to save in /DCIM) or Scan QR Code (grayscale preview, automatic detection, select to save original decoded bytes in /QR_CODES). Back discards an unsaved QR. Files use unique names even after reboot. QR mode requires working PSRAM; photo mode can attempt a single DRAM buffer if PSRAM is unavailable. Camera is released on exit. The preview displays a shortened printable representation; saved bytes are not truncated or automatically executed.

## RGBW wiring and PWM modes

Default `TrackballConfig::LED_DIRECT_ACTIVE_HIGH=true` is for direct active-high, 3.3 V-compatible trackball LED inputs with appropriate current limiting. Check source-current ratings and use drivers if required. The cooperative GPIO PWM is best-effort and can flicker during long blocking operations. For external inverting high-side drivers set `LED_DIRECT_ACTIVE_HIGH=false`. SX1509 hardware LED mode is open-drain/current-sinking, not an active-high current source. For this active-high trackball use four inverting high-side switches (e.g. logic-level P-channel MOSFETs rated at VGS=-3.3 V). Each source goes to 3.3 V, gate to its SX1509 IO12-15 and to 3.3 V through a 10k pull-up, drain to the corresponding trackball LED input through appropriate current limiting. Verify the trackball LED supply and resistor requirements before applying power; use an appropriate level-shifting driver for other supply voltages. For common-anode LEDs only, direct sinking with current limiting is an alternative. Do not wire common-cathode LEDs directly expecting active-high PWM.

Serial commands: LED R 128, LED G 64, LED B 255, LED W 0, LED RGBW 32 64 128 0, LED TEST, LED OFF. Brightness 0-255. Manual LED commands override the automatic animation for five seconds; LED AUTO returns immediately to automatic status. Hardware PWM mode uses continuous intensity control.

## Proposed removable expansion card (12 contacts)

Use a dedicated second SX1509 at 0x3F on the same I2C bus. This keeps card removal independent of trackball input. Proposed contacts: 1 GND, 2 switched/current-limited 3.3 V, 3-12 SX1509 #2 IO0-9 respectively. IO10-15 remain spare (e.g. detection/enable). Card logic is 3.3 V digital only; no native ADC, UART or arbitrary frequency PWM on SX1509. Do not connect card contacts directly to 5 V, motors, or unknown signals. Use protection, ground-first contacts, power switch, and high-impedance signal buffers/ESD protection as appropriate. Firmware does not drive this connector or enable card power yet.

## Proposed six-contact equipment port

1: 3.3 V regulated output; 2: protected 5 V output; 3: GND; 4: RX (device input); 5: TX (device output); 6: AUX (analogue input OR PWM output via protected switching, not both simultaneously). RX/TX remain unassigned until a UART bridge or native GPIO remap is selected. UART0 GPIO43/44 are used by Serial0/programming and must not be wired to equipment without resolving that conflict. GPIO3/46 are strapping pins, not default external contacts. With camera, USB, SD, IR and TFT retained, GPIO3 is the only unassigned ADC1 pin; it is usable conditionally for the potentiometer after checking the JTAG strapping eFuse. An external I2C ADC is the alternative. Use a dedicated PWM generator/controller for motor-driver duty commands. For simultaneous pot recording and PWM replay, use separate signal paths or a smart UART accessory; never drive a pot wiper. Use separate motor supply, shared ground as appropriate, level shifting and hardware stop/enable with safe startup and communication timeout. No motor control is enabled by this commit.

## Bring-up diagnostics

I2C now starts at 100 kHz and prints the address scan on UART0 (115200 baud). Send uppercase SCAN followed by newline to repeat. SDA GPIO14 and SCL GPIO21 are unchanged. Check both lines idle near 3.3 V, common ground, power and reset high, and address straps (00=0x3E, 01=0x3F, 10=0x70, 11=0x71). Do not share GPIO21 with TFT BL/BLK: connect the backlight to its rated supply independently. TFT RES must be held high externally. TFT displays red, green and blue for 250 ms each on startup before I2C setup. A blank screen despite the colour test is not explained by a missing SX1509. The TFT driver has no MISO readback; software cannot confirm the panel received the commands. Temporarily isolate the expander and disconnect the RGBW drivers when checking wiring. No automatic address reassignment (second address is reserved for the card slot).

## Analogue potentiometer and Pin Observer

Home > Pin Observer shows native GPIO3 ADC1 (default) or optional ADS1115 A0 raw count, millivolts, percentage, SX1509 connectivity, unused IO5, raw trackball IO0–4 and GPIO0 BOOT. Inputs only; no pin direction changes on reserved native pins, no motor control. Screen refresh is limited to 100 ms and only changed rows redraw. Trackball reads its existing bank A register; IO5 is unused. Fast Hall pulses can be missed by the display; it is not a logic analyser. A disconnected ADC is retried every 2 seconds while observing. An open/unwired pot wiper cannot be detected reliably.

| Connection | Destination |
|---|---|
| Pot outer high | 3.3 V |
| Pot wiper | GPIO3 (default, only after strap check) OR ADS1115 A0 (optional) |
| Pot outer low | GND |
| ADS1115 VDD, GND | 3.3 V, common GND |
| ADS1115 SDA, SCL | GPIO14, GPIO21 (existing shared bus) |
| ADS1115 ADDR | GND (0x48) |
| ADS1115 ALERT/RDY | Unconnected |

The ADS1115 uses continuous conversion at 128 SPS, +/-4.096 V gain, but input voltage must stay within the 0–3.3 V supply rails. 125 uV/count; approximately 26400 counts at 3.3 V. Displayed percentage is voltage ratio, not shaft angle for logarithmic pots. Check outer terminals and wiper with an ohmmeter before wiring. Use 3.3 V logic/pull-ups. No new library dependency. The ADS1115 is optional; set PotConfig::USE_EXTERNAL_ADC=true to select it instead of GPIO3.

### Native ADC (default): no ADS1115 needed

Flash with GPIO3 disconnected. Open Home > Pin Observer. Only if it reads GPIO3 ADC1: READY / STRAP=0, power off and connect the pot as above. If BLOCKED / JTAG STRAP, leave GPIO3 disconnected and use an external ADC or reallocate another pin. Check that the physical board has no extra circuitry attached to GPIO3. STRAP_JTAG_SEL is checked read-only; no eFuses are changed. The check happens after boot and cannot prevent a strap conflict during reset if wired prematurely. GPIO3 is ADC1_CH2 and JTAG strapping is enabled only by the relevant eFuse; this code conservatively refuses if STRAP_JTAG_SEL is set. GPIO3 uses 12-bit readings (0–4095), 11 dB attenuation, four-sample averaging, and calibrated millivolts from separate ADC conversions. The native ADC can saturate near 3.1 V, and may have poor accuracy at the low end. Percentage is raw ADC scale rather than measured voltage or shaft angle. Never exceed 3.3 V input. An unwired ADC can float; READY means configuration is permitted, not pot detected. Verify boot at minimum, middle and maximum knob positions before permanent soldering.

## Camera and navigation settings update

Both photo and QR previews rotate 90 degrees anticlockwise in a centered portrait viewport, preserving the full QVGA field of view. JPEG capture keeps the original sensor orientation and original bytes. Press the physical trackball button once in photo preview to save the latest displayed frame to /DCIM; preview stays active and can capture again. QR decoding uses unrotated grayscale data; press the ball once on the QR result to save. BOOT retains back/home gestures. A very short press can be missed while a camera frame or SD write is blocking. Hold the ball briefly if necessary.

Home > Settings > Trackball sensitivity provides independent Up/Down and Left/Right levels, saved to ESP32 NVS on selection. Defaults retain previous navigation behavior (vertical one pulse; horizontal three pulses). USB mouse sensitivity is independent. Reset defaults restores those levels. No pin assignments change.

Pot direction is inverted by default (`PotConfig::INVERT_PERCENTAGE=true`): the reported level is 100 minus the original percentage for either ADC backend. Raw ADC and millivolt readings are unchanged. Set the flag to false to restore the original direction.

## Trackball indicators

SX1509 primary 0x3E: idle blue heartbeat (250 ms every 1600 ms) and three quick selection flashes; running motor, recording, replay, shutdown, active Dev5 level/button pulse, IR recording/replay or USB keyboard job uses yellow (red+green, 800 ms fade in, 800 ms fade out, 400 ms dark). Loading uses a fast blue blink (150 ms on/off), starting immediately before storage work, and is serviced during IR directory/brand/CSV and SD Explorer scans. Loading temporarily takes priority over yellow; otherwise active tasks take priority over selection flashes. Automatic red error pulses are disabled; screen/serial diagnostics remain. LED timings and yellow colour balance are configurable in include/config.h. No blocking animation delays. Direct GPIO PWM depends on the application loop; external driver mode provides hardware PWM.

## Full-screen camera and trackball hold

Photo and QR previews retain the 90-degree CCW rotation and fill the 320x240 landscape display with an aspect-preserving center crop (240x180 of the rotated 240x320 source). The saved JPEG and QR decoder still use the complete original frame. Status overlays are temporary; no permanent footer. Short ball press/release captures a photo or saves a found QR. Holding the ball for 800 ms in a preview or result exits directly to Home, frees camera resources, and suppresses capture and the release click. BOOT navigation is unchanged. The trackball is polled, so a short press during blocking camera/TFT/SD work can still be missed.

Standby and loading explicitly set red, green and white to zero; error hooks log only. Direct GPIO mode reasserts the full LED bank every 250 ms. `LED BLUEONLY` lights just IO14 for five seconds and prints register diagnostics; `LED STATUS` prints the current channel targets and bank registers. If red is still visible with only IO14 asserted, verify physical LED labels/wiring and whether the light is on the board rather than the trackball.

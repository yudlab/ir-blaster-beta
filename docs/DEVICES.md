# Arduino Mega Pro (RX/TX)

Home > Devices contains Stop all tasks and **ARDUINOMEGAPRO(RX/TX)**. Select the latter to connect and open the existing motor controls directly. The old ESP8266 Wi-Fi controller and all auxiliary subdevices have been removed. Flash both repositories' current main firmware.

## Controls

- Start motor (requires connected zero PWM and physical knob at zero); Stop motor sets zero without disconnecting.
- While started, knob 0% maps to configured minimum, default 30%; knob 100% maps to maximum, default 100%. Knob direction remains inverted as previously configured.
- Record motor PWM / Stop & save recording stores acknowledged motor target duty changes with their timing on the Toolbox SD card under `/BTS7960`. Recording is limited to one hour. Existing BTR1/BTR2 motor-only recordings remain readable; BTR3 combined/auxiliary recordings are explicitly rejected. Recording tracks acknowledged target duty, not exact motor speed or ramped current.
- Replay recordings works through zero segments and stops at completion/error. Start replay with the knob at zero, load compensation disabled, and the expected receiver cap. The configured maximum still limits playback.
- Minimum speed, maximum speed, load compensation, PWM frequency, Connect/Disconnect. Frequency options: 1, 8, 16, 20, 22 (default), 25 kHz. The Mega generates Timer1 hardware PWM and confirms the nominal setting. The Toolbox persists settings; compensation is off on boot/reconnect and cannot be enabled until the Mega's current-sense input is calibrated.
- Stop all tasks disarms the motor and stops replay/recording, saving an active recording at the stop request. A healthy link remains connected; no automatic motion resumes.

Back/Home retains the UART link and live motor service, including recording/replay. Explicit Disconnect stops motion and cancels unsaved recording/replay. If serial link fails, receiver stops on timeout, and the Toolbox retries without restoring movement. Wi-Fi Explorer is independent of the motor transport.

## Wiring

GOOUUU ESP32-S3-CAM N16R8: GPIO43 TX, GPIO44 RX, GND. Mega Pro ATmega2560 5 V/16 MHz: D19 RX1, D18 TX1, GND. Use level translation in both directions. **Mega TX must never be connected directly to ESP RX.** If GPIO44 is driven by an onboard USB-UART adapter, physically isolate its TX line from GPIO44 first; unplugging USB alone may not suffice. Keep the serial link disconnected during ESP UART0 uploads. Application diagnostics now use native USB CDC, not UART0. Camera, SD, TFT, IR, trackball, native USB HID, and physical pot pin assignments are otherwise unchanged.

See the receiver's [complete wiring and protocol guide](https://github.com/yudlab/esp-motor-driver-bts7960/blob/main/docs/TOOLBOX_REMOTE.md). Begin tests without motor power connected; verify stop and interlock before attaching the moving mechanism.

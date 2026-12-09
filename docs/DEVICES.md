# Devices: BTS7960[WiFi]

The ESP-Toolbox connects to the ESP8266 motor controller in yudlab/esp-motor-driver-bts7960. It hosts the private WPA2 access point configured in the two repositories, IP 192.168.4.1, WebSocket port 81, path /bts7960. Set the same unique 12–63 character password in the gitignored local headers (include/devices/Bts7960WifiLocal.h and include/config/RemoteWifiLocal.h). No router required. Wi-Fi Explorer and Devices are mutually exclusive.

## Motor control

Select BTS7960[WiFi], wait for Connected, set the analogue knob to 1–30%, and explicitly select Arm / STOP. Zero disarms (even with nonzero minimum offset), and increasing the knob after stopping never automatically arms. The old physical pot switch and its debounce have been removed; IO5 is unused. The separate ESP8266 GPIO13 interlock remains mandatory. Manual STOP and zero use the existing Q 0 command to disarm while keeping Wi-Fi/WebSocket connected. The client enters Disarming, waits for an outstanding reply if necessary, sends Q, and confirms disarmed status before returning to Ready. A late/missing reply or fault closes the connection using the existing S command and lease fallback. No new motor duty is sent while disarming. Exiting the device or explicitly reconnecting shuts down Wi-Fi.

Logical level = 0 when knob is 0 or disarmed; otherwise configured minimum + knob. Examples: minimum 30 and knob 1 => level 31%; minimum 20 and knob 5 => level 25%. The TFT displays Pot, Level and actual PWM separately; full scale = minimum + 100. Physical duty = round(level * remote cap / full scale). With minimum 30 and cap 100, full scale 130 corresponds to 100% PWM. Zero also maps to zero in the shared calculation, including legacy profiles. Only positive knob positions request the additive mapping. Set Minimum speed while stopped (0–100 in steps of 5), stored in Preferences. Forward only. Applied PWM is not speed feedback. Ramp, interlock, 1500-ms rearm delay, 600-ms ACK timeout, 1000-ms remote lease remain. Normal stop requires an acknowledgment; network failure can delay stop until remote watchdog. Use independent hardware cutoff and overcurrent protection. Test disconnected motor power.

## Recordings

Arm, select Start recording, vary knob, select Stop & save or turn knob to zero. The motor disarms before saving; the SD save waits until a disarmed acknowledgment or connection shutdown. No automatic restart. Up to one hour. Link/input faults abort unfinished recordings. Back/Home discard unfinished recording. Files are /BTS7960/REC_*.btr.

Select Replay recordings, select a file, connect, set the physical knob to 1–30%, explicitly select Play once. Positive physical knob position permits replay; zero aborts replay, as does a recorded zero value. Replay ends with disarm, retaining the connection on healthy links. Older recordings containing zero values now terminate at that point; they are not silently driven at nonzero minimum. The profile cap must match remote cap. Verify physical starting phase. No auto-loop.

BTR2: 20-byte little-endian header, BTR2 magic, total ms, count, FNV-1a checksum, packed cap and minimum; 5-byte runs (uint32 ms, uint8 knob). Consecutive identical sent values coalesce across 1000-ms boundaries. BTR1 retains legacy floor mapping for nonzero values. Playback streams from SD and validates duration/checksum before arming; timing depends on network, 100-ms pot sampling and ramp, not exact measured motor speed. Aborts on missed runs or >150-ms scheduler lag. Temporary files cannot be played. Browsing/validating files may deliberately disconnect; ordinary stop/rearm does not rescan.

DeviceTransport, WifiWebSocketTransport, Bts7960Device, MotorProfile and DeviceViews are separate components. No serial/BLE motor transport yet.

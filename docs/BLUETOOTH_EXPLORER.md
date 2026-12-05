# Bluetooth Explorer (phases 1–4)

Home > Bluetooth > Scan nearby devices. The ESP32-S3 supports BLE only, not Bluetooth Classic. Scan runs asynchronously for six seconds and retains up to 40 results sorted by signal strength. Non-connectable advertising devices are marked ADV. Select a connectable device to discover GATT services and characteristics.

The connected menu includes direct read actions for recognised readable characteristics, device information, GATT services and Disconnect. The registry identifies standard services and characteristics and interprets battery percentage, temperature, humidity, pressure, heart rate (when readable), time and device-information text. Unknown UUIDs remain browsable. No proprietary command meaning is guessed.

In a service, choose a characteristic to see read and write actions according to its actual properties. UUID and properties shows R (read), W (write with response), WNR (write without response), N (notify) and I (indicate). Notifications and indications are identified but live subscriptions are deferred to phase 6. Some heart-rate and other measurement characteristics are notification-only and will not offer a read.

Manual writes use a hex editor with up to 16 bytes. Select two hex digits per byte, Undo last digit if needed, then Review and send. Confirm Send value explicitly (default is Cancel). Only operate devices you own or have permission to use; unknown writes may change device state. A write without response does not verify that the peripheral accepted the command.

Trackball UP/DOWN moves; RIGHT or BOOT double press selects; LEFT or BOOT single press goes back; hold BOOT returns home and stops BLE. Bluetooth starts only when scanning. Wi-Fi Explorer and Bluetooth are separate modes.

Scan results are capped at 40 devices, displayed discovery at 24 services/96 characteristics and raw read previews at 32 bytes (library discovery caches may allocate additional memory). Connection attempts have a 5-second timeout; GATT discovery, reads and writes use NimBLE synchronous procedures and may briefly block input. Protected devices can require pairing that is not supported by this TFT UI. No saved profiles, live notifications, persistent commands or Bluetooth HID are included.

Library pinned to NimBLE-Arduino 2.3.7. Hardware tests: scan, connect, inspect known and custom UUIDs, read battery/temperature, manually write to a known writable test peripheral, cancel, disconnect, repeat scan, return home, and verify Wi-Fi and USB still work after BLE teardown.

## Arduino ESP32 3.3.7+ controller startup

Arduino's automatic Bluetooth memory management can release BLE controller memory before setup when using third-party NimBLE-Arduino 2.3.7. A strong `bleInUse()` override keeps BLE memory reserved without starting the radio. On core 3.3.12+ the scanner refuses to initialise a controller reported as already released; heap integrity is checked before initialisation. See espressif/arduino-esp32 issue #12436 (matching LoadProhibited exception address 0x0005004c). The reservation reduces available internal heap even when BLE is idle. No PSRAM or hardware configuration changes are made. Boot logging reports actual PSRAM size, core version and largest internal free block. PlatformIO monitor uses the exception decoder; keep the ELF from the flashed build when reporting crashes.

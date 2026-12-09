# Application architecture

`src/app/Application.cpp` is the composition root: boot hardware in the existing order, then call each cooperative update once per Arduino loop. No new FreeRTOS task, core affinity or hardware configuration is introduced.

- `components/UsbHid`: owns USB HID interfaces, mouse filtering/sensitivity and the keyboard file job. Startup and DELAY commands use deadlines; the BOOT button cancels a job even during a delay. SD line reads, USB reports and existing HOTKEY dwell can still block briefly.
- `components/Input.cpp`: BOOT interrupt queue, button gestures, trackball sampling and LED confirmation via Sx1509Trackball; camera is lazy-initialised and updated by CameraViews.
- `components/SerialCommands.cpp`: serial navigation and IR/LED command dispatch.
- `views/Navigation.cpp`: common navigation, feature dispatch and Home.
- `views/UsbViews.cpp`, `IrViews.cpp`, `StorageViews.cpp`, `WifiViews.cpp`: feature-specific select/back/render and workflow handling.
- `wifi/WifiExplorer`, `ExplorerHttp`, `ExplorerPage`: on-demand Wi-Fi lifecycle, authenticated SD file API and embedded responsive browser UI. No extra RTOS task.

To add a screen to an existing feature, keep its enum in that feature's contiguous range and update its select/back/render handlers and selection count. To add a new feature, register a screen group in Navigation and call its update from Application if needed. Do not add blocking loops to Application.

Regression checklist: boot with/without SX1509; camera-independent SD mount and file browser paging; single IR capture/replay, ordered sequence capture/replay and cancellation; mouse movement, sensitivity persistence, click and long hold; keyboard TXT/KBD, DELAY cancellation, key release, return to menus; serial commands and LED confirmation. Verify on hardware before merging.

- Bluetooth: `bluetooth/BluetoothService` owns BLE scan, connection and GATT discovery; `GattRegistry` maps standard UUIDs and decodes values; `views/BluetoothViews.cpp` owns device and characteristic navigation. Radio initialized only when scanning and stopped on exit.

## Devices

The Devices menu is a separate view with its own updateDevices() loop. DeviceTransport abstracts message transport; WifiWebSocketTransport handles Wi-Fi and WebSockets, and Bts7960Device handles the motor protocol, arming and heartbeat. The existing Wi-Fi Explorer is stopped before opening Devices; leaving or returning Home stops the motor session and releases Wi-Fi. Future UART or BLE implementations can implement DeviceTransport. See docs/DEVICES.md.

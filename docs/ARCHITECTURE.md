# Application structure

The firmware uses a lightweight, embedded-friendly version of Atomic Design. It is a separation of responsibilities, not a UI framework: components are small reusable drawing primitives, views compose them into screens, and controllers handle application behaviour.

## Source layout

- `app/Application.cpp` — application lifecycle and module orchestration. Keep this file focused on setup order and the main loop.
- `app/UsbHIDController.*` — native USB HID mouse/keyboard ownership, pointer acceleration/filtering and low-level keyboard output. Its `setup()` is called once and its `loop()` is serviced on every application iteration.
- `app/NavigationController.cpp` — entry point from the Home menu.
- `app/SelectionController.cpp` — actions for the currently selected menu item, including IR workflows.
- `app/InputController.cpp` — selection movement and trackball LED helpers.
- `app/StorageController.cpp` — SD browser, file operations, keyboard-file discovery and SD toolbox actions.
- `app/views/ScreenRenderer.cpp` — maps application screen state to a view.
- `app/components/ScreenComponents.*` — reusable list and message drawing primitives.
- `display/`, `ir/`, `storage/` — hardware/display, IR protocol and filesystem services.

## Module lifecycle

`main.cpp` calls `Application::setup()` once and `Application::loop()` continuously. The application calls each active module's `setup()` during initialisation and its `loop()` on every iteration. A module may have an intentionally lightweight loop when it has no periodic work; device-specific logic stays inside the module rather than leaking into the application coordinator.

## Adding a menu option

1. Add the option label to the relevant menu list in `views/ScreenRenderer.cpp`.
2. Add its selected-item action in `SelectionController.cpp` (or the relevant controller when it belongs to input, navigation or storage).
3. If it needs a new screen, add the screen state to `Application.h` and render it in `ScreenRenderer.cpp`.
4. Reuse `ScreenComponents::list()` and `ScreenComponents::message()` for standard list/message layouts. Add a new component only when a visual pattern is genuinely reused.
5. Keep hardware/protocol work in the existing `IRService`, `StorageManager` or display layer rather than placing it in a view.

## Design constraints

- Keep the main loop non-blocking where practical; avoid adding delays to input polling or screen navigation.
- Keep views focused on drawing. They should not perform IR transmission, file writes or hardware configuration.
- Keep components small and stateless. Pass the display and data they need; do not add a global UI framework or dynamic allocation-heavy abstractions.
- Preserve existing screen navigation and hardware pin assignments unless a change is explicitly required.

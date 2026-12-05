#include "BluetoothService.h"
#include "GattRegistry.h"
#include <algorithm>
#include <esp_arduino_version.h>
#include <esp_heap_caps.h>

#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 3, 7)
#include <esp32-hal-bt.h>

// Arduino 3.3.7+ releases unused BLE controller memory in initArduino(),
// before setup(). NimBLE-Arduino 2.3.7 does not register with that hook.
// A strong definition overrides the weak framework default at link time.
// Reserve only BLE memory; this does not start the radio at boot.
extern "C" bool bleInUse(void) { return true; }
#endif

namespace {
constexpr uint8_t MAX_DEVICES = 40;
constexpr size_t MAX_SERVICES = 24;
constexpr size_t MAX_CHARACTERISTICS = 96;
constexpr uint32_t SCAN_MS = 6000;
constexpr uint32_t CONNECT_MS = 5000;
}

void BluetoothService::scan() {
    clearConnection();
    _devices.clear();
    _error = "";
    if (!NimBLEDevice::isInitialized()) {
        Serial0.printf("[BLE] Init requested: internal free=%u largest=%u PSRAM free=%u\n",
                       static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                       static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                       static_cast<unsigned>(ESP.getFreePsram()));
#if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 3, 12)
        const bool released = btMemReleased(BT_MODE_BLE);
        Serial0.printf("[BLE] Controller memory: %s\n", released ? "RELEASED" : "reserved");
        if (released) {
            fail("BLE controller memory was released at boot. Check framework/build.");
            return;
        }
#endif
        if (!heap_caps_check_integrity_all(false)) {
            Serial0.println("[BLE] Heap integrity check failed; refusing controller initialisation.");
            fail("Heap integrity check failed.");
            return;
        }
        Serial0.println("[BLE] Starting NimBLE controller...");
        Serial0.flush();
        if (!NimBLEDevice::init("ESP-Toolbox")) {
            fail("BLE initialisation failed."); return;
        }
        Serial0.printf("[BLE] Controller ready; free heap=%u\n",
                       static_cast<unsigned>(ESP.getFreeHeap()));
    }
    auto* scanner = NimBLEDevice::getScan();
    if (scanner->isScanning()) scanner->stop();
    scanner->clearResults();
    scanner->setMaxResults(MAX_DEVICES);
    scanner->setActiveScan(true);
    scanner->setInterval(100);
    scanner->setWindow(60);
    if (!scanner->start(SCAN_MS, false, true)) {
        fail("Could not start BLE scan."); return;
    }
    _state = State::Scanning;
    Serial0.println("[BLE] Scan started.");
}

void BluetoothService::finishScan() {
    auto* scanner = NimBLEDevice::getScan();
    const auto results = scanner->getResults();
    _devices.reserve(MAX_DEVICES);
    for (int i = 0; i < results.getCount() && _devices.size() < MAX_DEVICES; ++i) {
        const auto* d = results.getDevice(i);
        if (!d) continue;
        String name(d->getName().c_str());
        if (!name.length()) name = d->getAddress().toString().c_str();
        if (name.length() > 26) name.remove(26);
        _devices.push_back({d->getAddress(), name, d->getRSSI(), d->isConnectable()});
    }
    scanner->clearResults();
    std::sort(_devices.begin(), _devices.end(), [](const Device& a, const Device& b) {
        return a.rssi > b.rssi;
    });
    _state = State::Devices;
    Serial0.printf("[BLE] Scan finished: %u devices\n", static_cast<unsigned>(_devices.size()));
}

void BluetoothService::connect(size_t index) {
    if (_state != State::Devices || index >= _devices.size()) return;
    if (!_devices[index].connectable) { fail("Device is advertising only."); return; }
    _selected = index;
    _state = State::Connecting;
}

void BluetoothService::connectSelected() {
    _client = NimBLEDevice::createClient();
    if (!_client) { fail("Could not allocate BLE client."); return; }
    _client->setConnectTimeout(CONNECT_MS);
    if (!_client->connect(_devices[_selected].address)) {
        const int error = _client->getLastError();
        clearConnection();
        fail("Connection failed: " + String(error)); return;
    }
    _truncated = false;
    const auto& services = _client->getServices(true);
    for (auto* service : services) {
        if (_services.size() >= MAX_SERVICES) { _truncated = true; break; }
        const size_t index = _services.size();
        _services.push_back(service);
        if (_characteristics.size() >= MAX_CHARACTERISTICS) { _truncated = true; continue; }
        for (auto* characteristic : service->getCharacteristics(true)) {
            if (_characteristics.size() >= MAX_CHARACTERISTICS) { _truncated = true; break; }
            _characteristics.push_back({characteristic, index});
        }
        if (!_client->isConnected()) { clearConnection(); fail("Device disconnected during discovery."); return; }
        yield();
    }
    _state = State::Connected;
}

void BluetoothService::update() {
    if (_state == State::Scanning && !NimBLEDevice::getScan()->isScanning()) finishScan();
    else if (_state == State::Connecting) connectSelected();
    else if (_state == State::Connected && (!_client || !_client->isConnected())) {
        clearConnection();
        fail("Device disconnected.");
    }
}

void BluetoothService::clearConnection() {
    _characteristics.clear();
    _services.clear();
    _truncated = false;
    if (_client) {
        // NimBLE takes ownership of pending asynchronous disconnect/deletion.
        NimBLEDevice::deleteClient(_client);
        _client = nullptr;
    }
}

void BluetoothService::disconnect() {
    clearConnection();
    _state = State::Devices;
}
void BluetoothService::stop() {
    if (NimBLEDevice::isInitialized()) {
        auto* scanner = NimBLEDevice::getScan();
        if (scanner->isScanning()) scanner->stop();
        clearConnection();
        NimBLEDevice::deinit(true);
    }
    _devices.clear();
    _state = State::Off;
}
void BluetoothService::fail(const String& message) {
    _error = message;
    _state = State::Error;
}
String BluetoothService::deviceInfo() const {
    if (_selected >= _devices.size()) return "No device selected.";
    const auto& d = _devices[_selected];
    return d.name + "\nAddress: " + String(d.address.toString().c_str()) +
        "\nScan RSSI: " + String(d.rssi) + " dBm\nServices: " + String(_services.size()) +
        "\nCharacteristics: " + String(_characteristics.size()) +
        (_truncated ? "\nDiscovery display limit reached." : "");
}
String BluetoothService::read(size_t index) {
    if (!_client || !_client->isConnected() || index >= _characteristics.size()) return "Not connected.";
    auto* c = _characteristics[index].remote;
    if (!c->canRead()) return "Characteristic is not readable.";
    const auto value = c->readValue();
    return GattRegistry::describeValue(c->getUUID(), value.data(), value.size());
}
bool BluetoothService::write(size_t index, const uint8_t* data, size_t length) {
    if (!_client || !_client->isConnected() || index >= _characteristics.size() || !length || length > 16) return false;
    auto* c = _characteristics[index].remote;
    if (!c->canWrite() && !c->canWriteNoResponse()) return false;
    return c->writeValue(data, length, c->canWrite());
}

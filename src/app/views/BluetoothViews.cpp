#include "app/Application.h"
#include "bluetooth/GattRegistry.h"

namespace {
String shortLabel(const String& label) {
    if (label.length() <= 44) return label;
    return label.substring(0, 41) + "...";
}
String hexPreview(const std::vector<uint8_t>& bytes, int nibble) {
    String out;
    for (uint8_t b : bytes) {
        char hex[4];
        snprintf(hex, sizeof(hex), "%02X ", unsigned(b));
        out += hex;
    }
    if (nibble >= 0) {
        char hex[3];
        snprintf(hex, sizeof(hex), "%X_", unsigned(nibble));
        out += hex;
    }
    return out.length() ? out : String("(empty)");
}
}

bool Application::isBluetoothScreen() const {
    return _screen >= Screen::BLE_MENU && _screen <= Screen::BLE_MESSAGE;
}

void Application::openBluetooth() {
    _screen = Screen::BLE_MENU;
    _selectedItem = 0;
    render();
}

void Application::scanBluetooth() {
    _ble.scan();
    _lastBleState = _ble.state();
    _screen = Screen::BLE_PROGRESS;
    _selectedItem = 0;
    updateBluetooth();
    render();
}

void Application::updateBluetooth() {
    _ble.update();
    if (!isBluetoothScreen()) return;
    const auto state = _ble.state();
    if (state == _lastBleState && !(state == BluetoothService::State::Error && _screen == Screen::BLE_PROGRESS)) return;
    _lastBleState = state;
    if (state == BluetoothService::State::Devices) _screen = Screen::BLE_DEVICES;
    else if (state == BluetoothService::State::Connected) _screen = Screen::BLE_CONNECTED;
    else if (state == BluetoothService::State::Error) {
        _bleMessage = _ble.error();
        _bleReturn = Screen::BLE_MENU;
        _screen = Screen::BLE_MESSAGE;
    } else return;
    _selectedItem = 0;
    render();
}

std::vector<String> Application::bluetoothItems() {
    std::vector<String> labels;
    switch (_screen) {
        case Screen::BLE_MENU:
            return {"Scan nearby devices"};
        case Screen::BLE_DEVICES:
            for (const auto& d : _ble.devices())
                labels.push_back(shortLabel(d.name + " " + String(d.rssi) + " dBm" + (d.connectable ? "" : " [ADV]")));
            labels.emplace_back("Rescan");
            break;
        case Screen::BLE_CONNECTED:
            for (const auto& item : _ble.characteristics()) {
                auto* c = item.remote;
                if (c->canRead() && GattRegistry::recognised(c->getUUID()))
                    labels.push_back(shortLabel("Read " + GattRegistry::characteristicName(c->getUUID())));
            }
            labels.emplace_back("Device information");
            labels.emplace_back("Explore GATT services");
            labels.emplace_back("Disconnect");
            break;
        case Screen::BLE_SERVICES:
            for (auto* s : _ble.services()) labels.push_back(shortLabel(GattRegistry::serviceName(s->getUUID())));
            break;
        case Screen::BLE_CHARACTERISTICS:
            for (const auto& item : _ble.characteristics())
                if (item.service == _bleService)
                    labels.push_back(shortLabel(GattRegistry::characteristicName(item.remote->getUUID()) +
                                     " [" + GattRegistry::properties(*item.remote) + "]"));
            break;
        case Screen::BLE_ACTION: {
            if (_bleCharacteristic >= _ble.characteristics().size()) break;
            auto* c = _ble.characteristics()[_bleCharacteristic].remote;
            if (c->canRead()) labels.emplace_back("Read value");
            if (c->canWrite() || c->canWriteNoResponse()) labels.emplace_back("Write hex value");
            labels.emplace_back("UUID and properties");
            break;
        }
        case Screen::BLE_HEX:
            for (size_t i = 0; i < 16; ++i) {
                char text[] = {"0123456789ABCDEF"[i], '\0'};
                labels.emplace_back(text);
            }
            labels.emplace_back("Undo last digit");
            labels.emplace_back("Review and send");
            break;
        case Screen::BLE_CONFIRM:
            return {"Send value", "Cancel"};
        default: break;
    }
    return labels;
}

int Application::bluetoothItemCount() {
    const int count = static_cast<int>(bluetoothItems().size());
    return count ? count : 1;
}

void Application::bleShowMessage(const String& text, Screen backTo) {
    _bleMessage = text;
    _bleReturn = backTo;
    _screen = Screen::BLE_MESSAGE;
    _selectedItem = 0;
    render();
}

void Application::selectBluetooth() {
    const size_t index = static_cast<size_t>(_selectedItem);
    switch (_screen) {
        case Screen::BLE_MENU:
            scanBluetooth();
            return;
        case Screen::BLE_DEVICES:
            if (index >= _ble.devices().size()) { scanBluetooth(); return; }
            _ble.connect(index);
            _screen = Screen::BLE_PROGRESS;
            _lastBleState = _ble.state();
            if (_ble.state() == BluetoothService::State::Error) updateBluetooth();
            break;
        case Screen::BLE_CONNECTED: {
            size_t action = 0;
            for (size_t i = 0; i < _ble.characteristics().size(); ++i) {
                auto* c = _ble.characteristics()[i].remote;
                if (c->canRead() && GattRegistry::recognised(c->getUUID())) {
                    if (action++ == index) {
                        _display.drawMessage("READING", "Waiting for device...");
                        bleShowMessage(_ble.read(i), Screen::BLE_CONNECTED);
                        return;
                    }
                }
            }
            if (index == action) { bleShowMessage(_ble.deviceInfo(), Screen::BLE_CONNECTED); return; }
            if (index == action + 1) _screen = Screen::BLE_SERVICES;
            else {
                _ble.disconnect();
                _lastBleState = _ble.state();
                _screen = Screen::BLE_DEVICES;
            }
            break;
        }
        case Screen::BLE_SERVICES:
            if (index >= _ble.services().size()) return;
            _bleService = index;
            _screen = Screen::BLE_CHARACTERISTICS;
            break;
        case Screen::BLE_CHARACTERISTICS: {
            size_t row = 0;
            for (size_t i = 0; i < _ble.characteristics().size(); ++i) {
                if (_ble.characteristics()[i].service == _bleService && row++ == index) {
                    _bleCharacteristic = i;
                    _screen = Screen::BLE_ACTION;
                    break;
                }
            }
            break;
        }
        case Screen::BLE_ACTION: {
            if (_bleCharacteristic >= _ble.characteristics().size()) return;
            auto* c = _ble.characteristics()[_bleCharacteristic].remote;
            size_t action = 0;
            if (c->canRead() && index == action++) {
                _display.drawMessage("READING", "Waiting for device...");
                bleShowMessage(_ble.read(_bleCharacteristic), Screen::BLE_ACTION);
                return;
            }
            if ((c->canWrite() || c->canWriteNoResponse()) && index == action++) {
                _bleBytes.clear();
                _bleNibble = -1;
                _screen = Screen::BLE_HEX;
                break;
            }
            bleShowMessage(String(c->getUUID().toString().c_str()) + "\n\nProperties: " +
                           GattRegistry::properties(*c) + "\nR read, W write, WNR no response\nN notify, I indicate",
                           Screen::BLE_ACTION);
            return;
        }
        case Screen::BLE_HEX:
            if (index < 16 && _bleBytes.size() < 16) {
                if (_bleNibble < 0) _bleNibble = static_cast<int>(index);
                else {
                    _bleBytes.push_back(static_cast<uint8_t>((_bleNibble << 4) | index));
                    _bleNibble = -1;
                }
            } else if (index == 16) {
                if (_bleNibble >= 0) _bleNibble = -1;
                else if (!_bleBytes.empty()) {
                    _bleNibble = _bleBytes.back() >> 4;
                    _bleBytes.pop_back();
                }
            } else if (index == 17 && !_bleBytes.empty() && _bleNibble < 0) {
                _screen = Screen::BLE_CONFIRM;
                _selectedItem = 1; // explicit opt-in
                render();
                return;
            }
            render();
            return;
        case Screen::BLE_CONFIRM:
            if (index == 0) {
                _display.drawMessage("WRITING", "Waiting for device...");
                const bool ok = _ble.write(_bleCharacteristic, _bleBytes.data(), _bleBytes.size());
                bleShowMessage(ok ? "Write submitted. Device response may vary." :
                               "Write failed. Check permissions or pairing.", Screen::BLE_ACTION);
                return;
            }
            _screen = Screen::BLE_HEX;
            break;
        case Screen::BLE_MESSAGE:
            backBluetooth();
            return;
        default: return;
    }
    _selectedItem = 0;
    render();
}

void Application::backBluetooth() {
    switch (_screen) {
        case Screen::BLE_MENU: returnHome(); return;
        case Screen::BLE_PROGRESS:
        case Screen::BLE_DEVICES:
            _ble.stop();
            _lastBleState = _ble.state();
            _screen = Screen::BLE_MENU;
            break;
        case Screen::BLE_CONNECTED:
            _ble.disconnect();
            _lastBleState = _ble.state();
            _screen = Screen::BLE_DEVICES;
            break;
        case Screen::BLE_SERVICES: _screen = Screen::BLE_CONNECTED; break;
        case Screen::BLE_CHARACTERISTICS: _screen = Screen::BLE_SERVICES; break;
        case Screen::BLE_ACTION: _screen = Screen::BLE_CHARACTERISTICS; break;
        case Screen::BLE_HEX: _screen = Screen::BLE_ACTION; break;
        case Screen::BLE_CONFIRM: _screen = Screen::BLE_HEX; break;
        case Screen::BLE_MESSAGE:
            _screen = _bleReturn;
            if (_screen == Screen::BLE_MENU) { _ble.stop(); _lastBleState = _ble.state(); }
            break;
        default: return;
    }
    _selectedItem = 0;
    render();
}

void Application::renderBluetooth() {
    if (_screen == Screen::BLE_PROGRESS) {
        _display.drawMessage("BLUETOOTH", _ble.state() == BluetoothService::State::Scanning ?
            "Scanning nearby BLE devices (6 seconds).\nBack: cancel." :
            "Connecting and discovering services...");
        return;
    }
    if (_screen == Screen::BLE_MESSAGE) {
        _display.drawMessage("BLUETOOTH", _bleMessage);
        return;
    }
    String title = "BLUETOOTH", footer;
    switch (_screen) {
        case Screen::BLE_MENU: footer = "BLE only - radio starts on scan"; break;
        case Screen::BLE_DEVICES: title = "NEARBY DEVICES"; footer = "Strongest first; ADV = advertising only"; break;
        case Screen::BLE_CONNECTED: title = "CONNECTED DEVICE"; footer = _ble.truncated() ? "Discovery display limit reached" : "Available actions"; break;
        case Screen::BLE_SERVICES: title = "GATT SERVICES"; footer = _ble.services().empty() ? "No services discovered" : "Select a service"; break;
        case Screen::BLE_CHARACTERISTICS: title = "CHARACTERISTICS"; footer = "R W WNR N I = capabilities"; break;
        case Screen::BLE_ACTION: title = "CHARACTERISTIC"; footer = "Select an available action"; break;
        case Screen::BLE_HEX: title = "HEX VALUE (16 MAX)"; footer = shortLabel(hexPreview(_bleBytes, _bleNibble)); break;
        case Screen::BLE_CONFIRM: title = "CONFIRM WRITE"; footer = shortLabel(hexPreview(_bleBytes, -1)); break;
        default: break;
    }
    _display.drawList(title, bluetoothItems(), _selectedItem, footer);
}

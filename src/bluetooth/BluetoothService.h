#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <vector>

class BluetoothService {
public:
    enum class State { Off, Scanning, Devices, Connecting, Connected, Error };
    struct Device {
        NimBLEAddress address;
        String name;
        int rssi;
        bool connectable;
    };
    struct Characteristic {
        NimBLERemoteCharacteristic* remote;
        size_t service;
    };

    void scan();
    void connect(size_t index);
    void update();
    void stop();
    void disconnect();
    State state() const { return _state; }
    const String& error() const { return _error; }
    const std::vector<Device>& devices() const { return _devices; }
    const std::vector<NimBLERemoteService*>& services() const { return _services; }
    const std::vector<Characteristic>& characteristics() const { return _characteristics; }
    String deviceInfo() const;
    String read(size_t index);
    bool write(size_t index, const uint8_t* data, size_t length);
    bool truncated() const { return _truncated; }

private:
    State _state = State::Off;
    NimBLEClient* _client = nullptr;
    std::vector<Device> _devices;
    std::vector<NimBLERemoteService*> _services;
    std::vector<Characteristic> _characteristics;
    size_t _selected = 0;
    bool _truncated = false;
    String _error;
    void finishScan();
    void connectSelected();
    void clearConnection();
    void fail(const String& message);
};

#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>

namespace GattRegistry {
String serviceName(const NimBLEUUID& uuid);
String characteristicName(const NimBLEUUID& uuid);
String properties(const NimBLERemoteCharacteristic& characteristic);
String describeValue(const NimBLEUUID& uuid, const uint8_t* data, size_t length);
bool recognised(const NimBLEUUID& uuid);
}

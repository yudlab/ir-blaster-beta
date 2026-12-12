#pragma once
#include <Arduino.h>
#include <FS.h>
#include <vector>
#include <functional>
#include <ESP32IRPulseKit.h>

struct IRDbCommand {
    String name, protocol;
    int device = -1, subdevice = -1, function = -1;
};
namespace IRDatabase {
    bool isCsv(const String& path);
    bool list(const String& path, size_t offset, size_t limit,
              std::vector<IRDbCommand>& items, bool& more, const std::function<void()>& progress={});
    bool send(esp32irpk::IRSender& tx, const IRDbCommand& command, bool toggle);
    bool supported(const IRDbCommand& command);
}

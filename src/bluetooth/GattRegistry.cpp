#include "GattRegistry.h"

namespace {
struct Name { uint16_t id; const char* label; };
constexpr Name services[] = {
    {0x1800, "Generic Access"}, {0x1801, "Generic Attribute"},
    {0x1805, "Current Time"}, {0x1809, "Health Thermometer"},
    {0x180A, "Device Information"}, {0x180D, "Heart Rate"},
    {0x180F, "Battery"}, {0x1810, "Blood Pressure"},
    {0x1812, "Human Interface Device"}, {0x1815, "Automation IO"},
    {0x181A, "Environmental Sensing"}
};
constexpr Name characteristics[] = {
    {0x2A00, "Device name"}, {0x2A01, "Appearance"},
    {0x2A19, "Battery level"}, {0x2A24, "Model number"},
    {0x2A25, "Serial number"}, {0x2A26, "Firmware revision"},
    {0x2A27, "Hardware revision"}, {0x2A28, "Software revision"},
    {0x2A29, "Manufacturer"}, {0x2A37, "Heart rate"},
    {0x2A6D, "Pressure"}, {0x2A6E, "Temperature"},
    {0x2A6F, "Humidity"}, {0x2A08, "Date time"},
    {0x2A2B, "Current time"}, {0x2A4B, "Report map"},
    {0x2A4D, "HID report"}, {0x2A56, "Digital IO"},
    {0x2A58, "Analog IO"}
};
template<size_t N> const char* lookup(const NimBLEUUID& uuid, const Name (&entries)[N]) {
    for (const auto& entry : entries)
        if (uuid == NimBLEUUID(entry.id)) return entry.label;
    return nullptr;
}
bool is(const NimBLEUUID& uuid, uint16_t id) { return uuid == NimBLEUUID(id); }
uint16_t le16(const uint8_t* d) { return uint16_t(d[0]) | (uint16_t(d[1]) << 8); }
uint32_t le32(const uint8_t* d) { return uint32_t(le16(d)) | (uint32_t(le16(d + 2)) << 16); }
}

String GattRegistry::serviceName(const NimBLEUUID& uuid) {
    const char* label = lookup(uuid, services);
    return label ? String(label) : String(uuid.toString().c_str());
}
String GattRegistry::characteristicName(const NimBLEUUID& uuid) {
    const char* label = lookup(uuid, characteristics);
    return label ? String(label) : String(uuid.toString().c_str());
}
bool GattRegistry::recognised(const NimBLEUUID& uuid) {
    return lookup(uuid, characteristics) != nullptr;
}
String GattRegistry::properties(const NimBLERemoteCharacteristic& c) {
    String flags;
    if (c.canRead()) flags += "R ";
    if (c.canWrite()) flags += "W ";
    if (c.canWriteNoResponse()) flags += "WNR ";
    if (c.canNotify()) flags += "N ";
    if (c.canIndicate()) flags += "I ";
    flags.trim();
    return flags.length() ? flags : String("-");
}
String GattRegistry::describeValue(const NimBLEUUID& uuid, const uint8_t* d, size_t n) {
    if (!n) return "No data received (empty or access denied).";
    String result;
    if (is(uuid, 0x2A19) && n >= 1 && d[0] <= 100) result = String(d[0]) + "% battery";
    else if (is(uuid, 0x2A6E) && n >= 2 && le16(d) != 0x8000)
        result = String(static_cast<int16_t>(le16(d)) / 100.0f, 2) + " C";
    else if (is(uuid, 0x2A6F) && n >= 2 && le16(d) <= 10000)
        result = String(le16(d) / 100.0f, 2) + "% RH";
    else if (is(uuid, 0x2A6D) && n >= 4 && le32(d) != 0xFFFFFFFF)
        result = String(le32(d) / 10.0, 1) + " Pa";
    else if (is(uuid, 0x2A37) && n >= 2 && (!(d[0] & 1) || n >= 3))
        result = String((d[0] & 1) ? le16(d + 1) : d[1]) + " bpm";
    else if ((is(uuid, 0x2A08) || is(uuid, 0x2A2B)) && n >= 7) {
        char date[32];
        snprintf(date, sizeof(date), "%04u-%02u-%02u %02u:%02u:%02u",
                 unsigned(le16(d)), unsigned(d[2]), unsigned(d[3]), unsigned(d[4]), unsigned(d[5]), unsigned(d[6]));
        result = date;
    } else if (is(uuid, 0x2A00) || (uuid.bitSize() == 16 &&
               (is(uuid, 0x2A24) || is(uuid, 0x2A25) || is(uuid, 0x2A26) ||
                is(uuid, 0x2A27) || is(uuid, 0x2A28) || is(uuid, 0x2A29)))) {
        for (size_t i = 0; i < n && i < 80; ++i)
            result += (d[i] >= 32 && d[i] < 127) ? char(d[i]) : '?';
        if (n > 80) result += "...";
    }
    if (result.length()) result += "\n\n";
    result += "HEX (" + String(n) + " bytes):\n";
    for (size_t i = 0; i < n && i < 32; ++i) {
        char hex[4];
        snprintf(hex, sizeof(hex), "%02X ", unsigned(d[i]));
        result += hex;
        if ((i + 1) % 16 == 0) result += '\n';
    }
    if (n > 32) result += "...";
    return result;
}

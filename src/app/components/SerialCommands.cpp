#include "app/Application.h"

void Application::updateSerial() {
    if (_usb.keyboardActive()) return;
    static String serialLine;
    while (Serial.available() && !_usb.keyboardActive()) {
        const char key = static_cast<char>(Serial.read());
        if (key == '\r') continue;
        if (key == '\n') {
            if (serialLine.startsWith("LED ")) {
                String cmd = serialLine.substring(4);
                cmd.trim();
                cmd.toUpperCase();
                if (cmd == "OFF" || cmd == "TEST") {
                    for (int i = 0; i < 4; ++i) setTrackballLed(i, cmd == "TEST");
                    if (cmd == "OFF") _trackballError = false;
                } else {
                    const int channel = cmd == "R" ? 0 : cmd == "G" ? 1 :
                                        cmd == "B" ? 2 : cmd == "W" ? 3 : -1;
                    if (channel >= 0) setTrackballLed(channel, true);
                }
            } else if (serialLine.length()) {
                Serial.println("Unknown command. Use the IR menu or LED commands.");
            }
            serialLine = "";
            continue;
        }
        if (!serialLine.length() && key == 'w') moveSelection(-1);
        else if (!serialLine.length() && key == 's') moveSelection(1);
        else if (!serialLine.length() && key == 'e') select();
        else if (!serialLine.length() && key == 'b') back();
        else if (serialLine.length() < 160) serialLine += key;
    }
}

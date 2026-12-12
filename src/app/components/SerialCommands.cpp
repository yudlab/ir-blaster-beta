#include "app/Application.h"
#include "I2CDiagnostics.h"
#include <cstdio>
#include <cctype>

void Application::updateSerial() {
    if (_usb.keyboardActive()) return;
    static String serialLine;
    while ((Serial.available() || Serial0.available()) && !_usb.keyboardActive()) {
        const char key = static_cast<char>(Serial.available() ? Serial.read() : Serial0.read());
        if (key == '\r') continue;
        if (key == '\n') {
            if (serialLine.equalsIgnoreCase("SCAN") || serialLine.equalsIgnoreCase("I2C SCAN")) {
                scanI2CBus();
            } else if (serialLine.startsWith("LED ")) {
                String cmd = serialLine.substring(4);
                cmd.trim();
                cmd.toUpperCase();
                if (cmd == "STATUS") { _trackball.printLedDiagnostics(); serialLine=""; continue; }
                if (cmd == "BLUEONLY") {
                    _ledManualOverride=true; _ledManualAt=millis();
                    _trackball.setRGBW(0,0,TrackballConfig::LED_ON_BRIGHTNESS,0);
                    _trackball.updateLedOutput(millis()); _trackball.printLedDiagnostics();
                    serialLine=""; continue;
                }
                if (cmd == "AUTO") {
                    _ledManualOverride=false;
                    _ledAnimationAt=millis()-TrackballConfig::LED_ANIMATION_MS;
                    Serial.println("Automatic trackball indicators enabled");
                    serialLine=""; continue;
                }
                _ledManualOverride=true; _ledManualAt=millis();
                if (cmd == "OFF" || cmd == "TEST") {
                    for (int i = 0; i < 4; ++i) setTrackballLed(i, cmd == "TEST");
                    Serial.println("Manual LED test for 5 seconds; LED AUTO restores immediately");
                } else {
                    // LED R 128 or LED RGBW 32 64 128 0. Reject malformed values.
                    unsigned r,g,b,w;
                    char extra;
                    if (sscanf(cmd.c_str(), "RGBW %u %u %u %u %c", &r,&g,&b,&w,&extra)==4 &&
                        r<=255 && g<=255 && b<=255 && w<=255) {
                        _trackball.setRGBW(r,g,b,w);
                    } else {
                        char letter = 0;
                        unsigned value;
                        const int n=sscanf(cmd.c_str(), "%c %u %c",&letter,&value,&extra);
                        const int channel = letter=='R'?0:letter=='G'?1:letter=='B'?2:letter=='W'?3:-1;
                        if (channel>=0 && n==1 && cmd.length()==1) setTrackballLed(channel,true);
                        else if (channel>=0 && n==2 && value<=255) _trackball.setBrightness(channel,value);
                        else Serial.println("Use LED R 0-255, LED RGBW r g b w, LED TEST, LED OFF, LED AUTO, LED STATUS or LED BLUEONLY.");
                    }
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

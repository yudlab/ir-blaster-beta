#pragma once

#include <Arduino.h>
#include <vector>
#include "display/TFTDisplay.h"

// Small, reusable visual primitives shared by application views.
namespace ScreenComponents {
    void list(TFTDisplay& display, const String& title,
              const std::vector<String>& items, int selected,
              const String& footer = String());
    void message(TFTDisplay& display, const String& title, const String& body);
}

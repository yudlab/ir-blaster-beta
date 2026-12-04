#include "ScreenComponents.h"

namespace ScreenComponents {
void list(TFTDisplay& display, const String& title,
          const std::vector<String>& items, int selected,
          const String& footer) {
    display.drawList(title, items, selected, footer);
}

void message(TFTDisplay& display, const String& title, const String& body) {
    display.drawMessage(title, body);
}
}

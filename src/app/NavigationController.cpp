#include "Application.h"

void Application::openHomeItem() {
    switch (_selectedItem) {
        case 0: _screen = Screen::IR_MENU; _selectedItem = 0; break;
        case 1: _messageTitle = "TRACKBALL"; _messageBody = "UP / DOWN: move selection\nLEFT: back  RIGHT: open\nBOOT button: select"; _screen = Screen::MESSAGE; break;
        case 2:
            if (!_storage.isMounted()) _storage.begin();
            _screen = Screen::SD_TOOLBOX;
            _selectedItem = 0;
            break;
        case 3: _screen = Screen::SYSTEM_INFO; break;
        case 4:
            _screen = Screen::MOUSE_MENU;
            _selectedItem = 0;
            break;
        case 5:
            _screen = Screen::KEYBOARD_MENU;
            _selectedItem = 0;
            break;
    }
    render();
}


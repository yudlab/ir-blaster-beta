#include "app/Application.h"

bool Application::isWifiScreen() const {
    return _screen >= Screen::WIFI_MODE && _screen <= Screen::WIFI_SESSION;
}

void Application::openWifi() {
    // Explorer would reconfigure the same Wi-Fi radio and drop the controller.
    if(_motorDevice.state()!=Bts7960Device::State::Off) {
        _messageTitle="DEVICE CONNECTED";
        _messageBody="Disconnect ESP-CLIENT-SFFHY in Devices before using Wi-Fi Explorer.";
        _screen=Screen::MESSAGE; render(); return;
    }
    _wifi.stop();
    if (!_storage.isMounted() && !_storage.begin()) {
        _messageTitle = "SD NOT READY";
        _messageBody = "Insert an SD card to use Wi-Fi Explorer.";
        _screen = Screen::MESSAGE;
        render();
        return;
    }
    _wifi.loadSettings();
    _screen = Screen::WIFI_MODE;
    _selectedItem = _wifi.lastMode() == "network" ? 1 : 0;
    render();
}

void Application::selectWifi() {
    if (_screen == Screen::WIFI_MODE && _selectedItem == 1) {
        _screen = Screen::WIFI_NETWORK;
        _selectedItem = 0;
        for(size_t i=0;i<_wifi.savedNetworkCount();++i)
            if(_wifi.networkSsid(i)==_wifi.savedSsid()) { _selectedItem=int(i); break; }
    } else if (_screen == Screen::WIFI_MODE || _screen == Screen::WIFI_NETWORK) {
        const bool hotspot = _screen == Screen::WIFI_MODE;
        if (hotspot) _wifi.startHotspot();
        else if (size_t(_selectedItem) < _wifi.savedNetworkCount()) _wifi.startSavedNetwork(size_t(_selectedItem));
        else _wifi.startHotspot(true);
        _screen = Screen::WIFI_SESSION;
        _lastWifiState = _wifi.state();
    } else if (_screen == Screen::WIFI_SESSION && _wifi.state() == WifiExplorer::State::Error) {
        backWifi();
        return;
    }
    render();
}

void Application::backWifi() {
    if (_screen == Screen::WIFI_MODE) {
        returnHome();
        return;
    }
    _wifi.stop();
    if (_screen == Screen::WIFI_NETWORK) {
        _screen=Screen::WIFI_MODE; _selectedItem=1;
    } else {
        _screen=Screen::WIFI_MODE;
        _selectedItem=_wifi.lastMode()=="network"?1:0;
    }
    render();
}

void Application::updateWifi() {
    _wifi.update();
    if (_screen == Screen::WIFI_SESSION && _lastWifiState != _wifi.state()) {
        _lastWifiState = _wifi.state();
        render();
    }
}

void Application::renderWifi() {
    if (_screen == Screen::WIFI_MODE) {
        _display.drawList("WI-FI EXPLORER", {"ESP Hotspot", "Connect to network"},
                          _selectedItem, _wifi.settingsSaved()?"Choose connection every time":"SD settings unavailable / corrupt");
        return;
    }
    if (_screen == Screen::WIFI_NETWORK) {
        std::vector<String> options;
        for(size_t i=0;i<_wifi.savedNetworkCount();++i)
            options.push_back(String("Saved: ")+_wifi.networkSsid(i));
        options.emplace_back("Set up / update network");
        _display.drawList("WI-FI NETWORK", options, _selectedItem,
            String(_wifi.savedNetworkCount())+" saved / 32; 2.4 GHz Wi-Fi");
        return;
    }
    using State = WifiExplorer::State;
    const State state = _wifi.state();
    if (state == State::Error || state == State::Off) {
        _display.drawMessage("WI-FI ERROR", _wifi.error() + "\nBack: choose mode again.");
        return;
    }
    if (state == State::Connecting) {
        _display.drawMessage("CONNECTING", "Joining Wi-Fi network...\nBack: cancel.");
        return;
    }
    String body;
    if (state == State::Hotspot || state == State::Setup) {
        body = "Join: " + _wifi.hotspotName() + "\nWi-Fi password: " + _wifi.sessionPassword() + "\n";
    } else body = "Network: " + _wifi.savedSsid() + "\n";
    body += "Open: http://" + _wifi.address() + "\nLogin: admin\nPassword: " + _wifi.sessionPassword();
    if (!_wifi.settingsSaved()) body += "\nSD settings not saved.";
    body += "\nBack: stop Wi-Fi.";
    _display.drawMessage(state == State::Setup ? "NETWORK SETUP" : "WI-FI EXPLORER", body);
}

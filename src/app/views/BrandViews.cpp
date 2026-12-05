#include "app/Application.h"

namespace {
constexpr int LETTER_COUNT = 27;
constexpr char INITIALS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ#";
}

void Application::openBrandLetters(bool forCopy) {
    _brandForCopy = forCopy;
    _brandInitial = 'A';
    _brandOffset = 0;
    _brandSelection = 0;
    loadBrandLetters();
    render();
}

void Application::loadBrandLetters() {
    _irItems.clear();
    _irItems.reserve(LETTER_COUNT);
    for (int i = 0; i < LETTER_COUNT; ++i) {
        char label[] = {INITIALS[i], '\0'};
        _irItems.emplace_back(i == LETTER_COUNT - 1 ? "# (0-9 / other)" : label);
    }
    _screen = Screen::IR_BRAND_LETTERS;
    _selectedItem = _brandInitial == '#' ? LETTER_COUNT - 1 : _brandInitial - 'A';
}

void Application::loadBrandPage() {
    _ir.listUniversalBrands(_irItems, _brandOffset, UNIVERSAL_PAGE_SIZE,
                            &_brandHasMore, _brandInitial);
    _screen = Screen::IR_BRAND_LIST;
    _selectedItem = 0;
}

int Application::brandItemCount() const {
    int count = static_cast<int>(_irItems.size());
    if (_screen == Screen::IR_BRAND_LIST) {
        count += (_brandOffset > 0 ? 1 : 0) + (_brandHasMore ? 1 : 0);
    }
    return count > 0 ? count : 1;
}

void Application::selectBrand() {
    if (_screen == Screen::IR_BRAND_LETTERS) {
        if (_selectedItem < 0 || _selectedItem >= LETTER_COUNT) return;
        _brandInitial = INITIALS[_selectedItem];
        _brandOffset = 0;
        loadBrandPage();
        render();
        return;
    }

    const int itemCount = static_cast<int>(_irItems.size());
    const int previousIndex = itemCount;
    const int nextIndex = itemCount + (_brandOffset > 0 ? 1 : 0);
    if (_brandOffset > 0 && _selectedItem == previousIndex) {
        _brandOffset = _brandOffset >= UNIVERSAL_PAGE_SIZE
            ? _brandOffset - UNIVERSAL_PAGE_SIZE : 0;
        loadBrandPage();
    } else if (_brandHasMore && _selectedItem == nextIndex) {
        _brandOffset += UNIVERSAL_PAGE_SIZE;
        loadBrandPage();
    } else if (_selectedItem >= 0 && _selectedItem < itemCount) {
        _brandSelection = _selectedItem;
        const String brand = _irItems[_selectedItem];
        if (_brandForCopy) {
            startCopyBrand(brand);
            return;
        }
        _universalBrand = brand;
        _universalLevel = 1;
        _universalOffset = 0;
        _ir.listUniversalCategories(_universalBrand, _irItems, 0,
                                    UNIVERSAL_PAGE_SIZE, &_universalHasMore);
        _screen = Screen::IR_UNIVERSAL;
        _selectedItem = 0;
    } else {
        // An empty letter is not an error: Back returns to the alphabet.
        return;
    }
    render();
}

void Application::backBrand() {
    if (_screen == Screen::IR_BRAND_LIST) {
        loadBrandLetters();
    } else {
        _screen = Screen::IR_MENU;
        _selectedItem = _brandForCopy ? 1 : 2;
    }
    render();
}

void Application::renderBrand() {
    if (_screen == Screen::IR_BRAND_LETTERS) {
        _display.drawList(_brandForCopy ? "COPY: A-Z" : "UNIVERSAL: A-Z",
                          _irItems, _selectedItem, "Choose first letter");
        return;
    }
    char letter[] = {_brandInitial, '\0'};
    const String title = String(_brandForCopy ? "COPY BRAND: " : "IRDB BRAND: ") + letter;
    std::vector<String> labels = _irItems;
    if (_brandOffset > 0) labels.emplace_back("[<] Previous page");
    if (_brandHasMore) labels.emplace_back("[>] Next page");
    _display.drawList(title, labels, _selectedItem,
                      _irItems.empty() ? "No brands. Back to A-Z" : "Choose a brand");
}

void Application::startCopyBrand(const String& brand) {
    if (!_ir.beginCopyBrand(brand)) {
        _messageTitle = "COPY UNAVAILABLE";
        _messageBody = "Could not open the selected brand folder.";
        _screen = Screen::IR_STATUS;
    } else {
        static const char* buttons[] = {"Power", "Volume_Up", "Volume_Down", "Mute"};
        _copyButtonIndex = 0;
        if (_ir.beginCopyCapture(buttons[0])) _screen = Screen::IR_COPY_WAIT;
        else {
            _messageTitle = "RECEIVER NOT READY";
            _messageBody = "Could not start IR capture.";
            _screen = Screen::IR_STATUS;
        }
    }
    _selectedItem = 0;
    render();

}

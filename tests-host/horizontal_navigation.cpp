// Standalone host test: c++ -std=c++11 tests-host/horizontal_navigation.cpp -o /tmp/nav-test && /tmp/nav-test
#include "../src/app/components/HorizontalNavigation.h"
#include <cassert>
using Action = HorizontalNavigation::Action;

int main() {
    HorizontalNavigation nav(3, 350, 120, 200);
    auto right = [&](uint32_t t) { return nav.update(t, 0, 0, 0, 1); };
    auto left = [&](uint32_t t) { return nav.update(t, 0, 0, 1, 0); };
    assert(right(10) == Action::None);
    assert(right(40) == Action::None);
    assert(right(70) == Action::Select);
    assert(right(100) == Action::None);
    assert(right(250) == Action::None);
    assert(right(300) == Action::None);
    assert(left(501) == Action::None);
    assert(left(540) == Action::None);
    assert(left(580) == Action::Back);
    nav.reset();
    assert(right(0) == Action::None);
    assert(right(400) == Action::None);
    assert(right(800) == Action::None); // expired candidates
    nav.reset();
    assert(right(10) == Action::None);
    assert(right(20) == Action::None);
    assert(left(30) == Action::None); // reversal clears previous right edges
    assert(left(40) == Action::None);
    assert(left(50) == Action::Back);
    nav.reset();
    assert(right(10) == Action::None);
    assert(right(20) == Action::None);
    assert(nav.update(30, 1, 0, 0, 1) == Action::None);
    assert(right(50) == Action::None);
    assert(right(100) == Action::None);
    assert(right(149) == Action::None);
    assert(right(150) == Action::None);
    assert(right(160) == Action::None);
    assert(right(170) == Action::Select);
    nav.reset();
    assert(nav.update(10, 0, 0, 3, 3) == Action::None);
    assert(right(20) == Action::None);
    nav.clearCandidate();
    assert(right(30) == Action::None);
    assert(right(40) == Action::None);
    assert(right(50) == Action::Select);
    nav.reset();
    assert(right(UINT32_MAX - 30) == Action::None);
    assert(right(UINT32_MAX - 10) == Action::None);
    assert(right(10) == Action::Select); // millis wrap
    nav.setThreshold(1);
    assert(right(100) == Action::Select);
    nav.setThreshold(5);
    assert(nav.update(110, 0, 0, 0, 4) == Action::None);
    assert(right(120) == Action::Select);
}


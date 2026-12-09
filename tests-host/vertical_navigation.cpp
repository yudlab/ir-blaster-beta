#include "../src/app/components/VerticalNavigation.h"
#include <cassert>
int main() {
    VerticalNavigation v;
    assert(v.update(1, 0, 3) == 3);
    v.setThreshold(3);
    assert(v.update(10, 0, 2) == 0);
    assert(v.update(20, 0, 1) == 1);
    assert(v.update(30, 2, 0) == 0);
    assert(v.update(40, 0, 2) == 0);
    assert(v.update(400, 0, 1) == 0);
    assert(v.update(410, 0, 5) == 2);
    assert(v.update(420, 3, 0) == -1);
}

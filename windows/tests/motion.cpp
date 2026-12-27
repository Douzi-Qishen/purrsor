#include <initializer_list>
#include "../src/motion.h"
#include <assert.h>
#include <stdio.h>
int main() {
    PetState c;
    constexpr double scale = 40.5;
    auto tick = [&](double x, double y, bool held = false, bool nap = true, bool busy = false) {
        c.step(1. / 60, x, y, scale, held, nap, busy);
    };
    for (int button : {1, 2, 4}) {
        c.reset(200, 200, scale);
        c.press(button, 200, 200, false);
        tick(219, 200);
        assert(!c.down && !c.drag && c.action == (button == 1 ? Left : button == 2 ? Right : Both));
        for (int t = 0; t < 600; t++)
            tick(219, 200);
        assert(c.action == Nap);
    }
    c.reset(50, 200, scale);
    c.press(1, 50, 200, false);
    tick(53, 200, true);
    assert(!c.drag);
    tick(82, 200, true);
    assert(c.drag && c.action == Drag);
    c.press(2, 82, 200, false);
    tick(116, 200, true);
    assert(c.drag);
    tick(116, 200);
    assert(!c.down && !c.drag && c.action != Drag);
    c.press(1, 116, 200, true);
    tick(180, 200, true);
    assert(!c.drag);
    c.reset(70, 30, scale);
    for (int i = 0; i < 500; i++)
        tick(70, 30, false, false);
    assert(c.action == Sit);
    tick(70, 30, false, true, true);
    assert(c.action == Loading);
    c.reset(120, 100, scale);
    for (int i = 0; i < 90; i++)
        tick(120 + 12 * i, 100);
    assert(c.action == Run);
    for (int i = 0; i < 480; i++)
        tick(1188, 100);
    assert(c.action == Nap);
    tick(1190, 100);
    assert(c.action == Wake);
    c.play(Roll);
    tick(1190, 100);
    assert(c.action == Roll);
    c.reset(500, 500, scale);
    for (int i = 0; i < 8; ++i)
        tick(i % 2 ? 500 : 620, 500);
    assert(c.action == Spin);
    for (int skin = 0; skin < 2; skin++)
        for (int i = 0; i < 16; i++) {
            c.reset(0, 0, scale);
            for (int j = 0; j < 2000; j++) {
                double t = j / 60., x = 1200 * sin(t * 5.) + 180, y = 500 * cos(t * 1.2);
                if (j % 170 == 5)
                    c.press(1, x, y, false);
                if (j % 170 == 55)
                    c.play((Action)i);
                tick(x, y, j % 170 >= 5 && j % 170 < 21);
                int idx = frameIndex(c.action, c.phase(), c.heading, skin);
                assert(idx >= skin * PER_COAT && idx < (skin + 1) * PER_COAT);
                assert(isfinite(c.x) && isfinite(c.y));
            }
        }
    puts("PASS: short clicks, genuine drag, multiple buttons, text, idle, naps, loading, running, waking, "
         "scrolling, shaking and 64,000 simulation steps");
}

#include <initializer_list>
#include "../src/motion.h"
#include <assert.h>
#include <stdio.h>
static void checkVisibility() {
    PetVisibility v;
    assert(v.alpha(0) == 255);
    v.typed(400, 210);
    assert(v.alpha(0) == 0);
    assert(!v.show(400, 210, false, 1, 60));
    assert(!v.show(401, 211, false, 1, 61)); // ignore jitter
    v.typed(401, 211);
    assert(!v.show(404, 211, false, 2, 62)); // threshold scales with DPI
    assert(v.show(405, 211, false, 2, 63));
    assert(v.alpha(63) == 0 && abs(v.alpha(63.11) - 128) <= 1);
    assert(v.show(406, 211, false, 2, 63.12));
    assert(v.alpha(63.22) == 255);
    v.typed(406, 211);
    assert(v.show(406, 211, true, 2, 64)); // a click restores it without moving
    assert(v.alpha(64.1) > 0);
    v.typed(406, 211); // interrupt a fade
    assert(v.alpha(64.1) == 0 && !v.show(406, 211, false, 1, 65));
    v.lostCursor();
    assert(v.show(406, 211, false, 1, 66));
    assert(v.alpha(66) == 0 && v.alpha(66.3) == 255);
    v.lostCursor();
    assert(v.alpha(68) == 0 && v.show(406, 211, false, 1, 69));
    assert(v.alpha(69.3) == 255);
    puts(
        "PASS immediate typing hide, jitter, mouse, click, cursor restoration and interrupted 220 ms fade");
}
static void checkDot() {
    constexpr double unit = 40.5;
    assert(PetState::swatReach(300, 400, unit, false) == 1);
    assert(PetState::swatReach(0, 0, unit, true) == 1);
    assert(fabs(500 * PetState::swatReach(300, 400, unit, true) - .35 * unit) < .001);
    for (double rate : {.52, 1., 1.75}) {
        PetState dot, plain;
        dot.reset(200, 200, unit, true);
        plain.reset(200, 200, unit);
        assert(fabs(plain.x - 200 - unit * 1.26) < .001);
        assert(dot.x - plain.x > 35 && dot.x - plain.x < 37);
        auto step = [&](double x) {
            dot.step(1. / 60, x, 200, unit, false, true, false, rate, true);
            plain.step(1. / 60, x, 200, unit, false, true, false, rate);
        };
        for (int i = 0; i < 6; ++i)
            step(1000);
        assert(dot.x < plain.x && dot.x > 350 && dot.x < 850);
        for (int i = 0; i < 240; ++i)
            step(1000);
        assert(fabs(dot.x - (1000 - PetState::dotGap * unit)) < .1);
        assert(fabs(plain.x - (1000 + 1.26 * unit)) < .1);
        step(-800); // preserve classic snap, dot mode can be left behind
        assert(dot.x > 500 && fabs(plain.x - (-800 + 1.26 * unit)) < .001);
        for (int i = 0; i < 240; ++i)
            step(-800);
        assert(fabs(dot.x - (-800 + PetState::dotGap * unit)) < .1);
        dot.press(1, -800, 200, false);
        dot.step(.016, -780, 200, unit, true, true, false, rate, true);
        assert(dot.action == Drag && dot.drag);
        step(-780);
        assert(!dot.down && !dot.drag);
    }
    for (double mx : {-1910., -970., -10.}) {
        int edge = PetState::edgeSide(mx, -1920, 0, unit);
        PetState c;
        c.reset(mx, 500, unit, true, edge);
        assert(c.x > -1910 + unit && c.x < -10 - unit);
        for (int i = 0; i < 480; ++i)
            c.step(1. / 60, mx, 500, unit, false, true, false, 1, true, edge);
        assert(c.action == Nap && fabs(mx - c.x) > 85);
        assert(c.x > -1910 + unit && c.x < -10 - unit);
    }
    puts("PASS dot-only distance, delayed following, classic snap, dragging, napping and display edges");
}
int main() {
    checkVisibility();
    checkDot();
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

#pragma once
#include <math.h>
#include <stdint.h>
struct Motion {
    int offset, directions, count;
    double duration;
};
#include "motions.inc"
enum Action {
    Idle,
    Walk,
    Run,
    Sit,
    Loading,
    Lie,
    Nap,
    Wake,
    Left,
    Right,
    Both,
    Spin,
    Purr,
    Drag,
    Meow,
    Roll,
    ActionCount
};
static_assert(sizeof(motions) / sizeof(Motion) == ActionCount, "Atlas mismatch");
struct Frame {
    uint32_t offset, size;
    int16_t originX, originY, pawX, pawY;
};
static_assert(sizeof(Frame) == 16, "Atlas packing");
inline double limit(double v, double lo, double hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
inline double angle(double dx, double dy) {
    return atan2(dy, dx) * 57.29577951308232;
}
inline double turn(double from, double to, double rate) {
    double d = fmod(to - from + 900., 360.) - 180.;
    return fmod(from + rate * d + 360., 360.);
}
inline int frameIndex(Action action, double phase, double heading, int coat) {
    auto m = motions[action];
    int dir = (int)floor((heading + 360) * m.directions / 360. + 0.5) % m.directions;
    int idx = (int)limit(floor(phase * m.count), 0, m.count - 1);
    return (coat ? PER_COAT : 0) + m.offset + dir * m.count + idx;
}

// Pure visibility state; neither a key value nor the text being typed is retained.
struct PetVisibility {
    static constexpr double fadeSeconds = .22;
    bool typing = false, cursorMissing = false;
    double x = 0, y = 0, returningAt = -1;

    void typed(double mx, double my) {
        typing = true;
        x = mx;
        y = my;
    }
    // The cursor may be hidden by Windows itself, independently of our layer.
    void lostCursor() { cursorMissing = true; }
    void reveal(double now) {
        typing = cursorMissing = false;
        returningAt = now;
    }
    bool show(double mx, double my, bool mouseAction, double density, double now) {
        if (typing && !cursorMissing && !mouseAction && hypot(mx - x, my - y) < 2 * density)
            return false;
        if (typing || cursorMissing)
            reveal(now);
        return true;
    }
    uint8_t alpha(double now) const {
        if (typing || cursorMissing)
            return 0;
        if (returningAt < 0)
            return 255;
        double t = limit((now - returningAt) / fadeSeconds, 0, 1);
        return (uint8_t)round(255 * t * t * (3 - 2 * t));
    }
};

struct PetState {
    // In dot mode the pointer can leave the cat behind. Stop on the side from
    // which it arrived so it need not cross the click point to settle.
    static constexpr double dotGap = 2.16;
    int side = 1;
    double x = 0, y = 0, px = 0, py = 0, startX = 0, startY = 0, heading = 135;
    double time = 0, rest = 0, speed = 0, lastTurn = 0, cooldown = 0, hop = 0;
    int lastSign = 0, turns = 0;
    bool down = false, drag = false, text = false, reverse = false;
    Action action = Idle;
    // Select the side with more room near an edge, leaving space for the sprite.
    static int edgeSide(double mx, double left, double right, double unit) {
        double room = (dotGap + 1.2) * unit;
        return fmin(mx - left, right - mx) >= room ? 0 : (mx - left > right - mx ? -1 : 1);
    }
    void reset(double mx, double my, double unit, bool dotMode = false, int edge = 0) {
        *this = PetState();
        if (dotMode && edge < 0) {
            side = -1;
            heading = 45;
        }
        x = mx + (dotMode ? side * dotGap : 1.26) * unit;
        y = my - .28 * unit;
        px = mx;
        py = my;
    }
    void set(Action a) {
        if (action != a) {
            action = a;
            time = 0;
        }
    }
    void play(Action a) {
        if (drag)
            return;
        rest = 0;
        time = 0;
        action = a;
    }
    // A dot click should not pull a distant cat across the screen.
    static double swatReach(double dx, double dy, double unit, bool dotMode) {
        if (!dotMode)
            return 1;
        double distance = hypot(dx, dy);
        return distance > unit * .35 ? unit * .35 / distance : 1;
    }
    // Event edges trigger swats. A live button sample alone authorizes dragging.
    void press(int button, double mx, double my, bool overText) {
        if (!down) {
            startX = mx;
            startY = my;
            text = overText;
        }
        down = true;
        if (!drag)
            play(button == 1 ? Left : button == 2 ? Right : Both);
    }
    void release() {
        if (down) {
            down = false;
            drag = false;
            rest = 0;
            if (action == Drag)
                set(Idle);
        }
    }
    double phase() const { return fmod(time / motions[action].duration, 1.0); }
    void step(double dt, double mx, double my, double unit, bool held, bool allowNap, bool busy,
              double chase = 1, bool dotMode = false, int edge = 0) {
        dt = limit(dt, .001, .12);
        if (!held)
            release();
        double dx = mx - px, dy = my - py, delta = hypot(dx, dy);
        px = mx;
        py = my;
        bool moved = delta > .3;
        if (!dotMode && delta > unit * 28) {
            reset(mx, my, unit);
            return;
        }
        double velocity = delta / dt;
        speed += (velocity - speed) * (1. - exp(-dt * 16.));
        rest = (moved || down || busy) ? 0 : rest + dt;
        time += dt;
        lastTurn += dt;
        cooldown -= dt;
        if (held && down && !text && hypot(mx - startX, my - startY) > unit * .17)
            drag = true;
        if (drag) {
            set(Drag);
            if (moved)
                heading = turn(heading, angle(dx, dy), 1 - exp(-dt * 20.));
            x = mx;
            y = my;
            return;
        }
        if (!down && cooldown <= 0 && fabs(dx) > unit * .08 && fabs(dx) > fabs(dy)) {
            int sign = dx > 0 ? 1 : -1;
            if (sign != lastSign) {
                turns = lastTurn < .23 ? turns + 1 : 0;
                lastTurn = 0;
                lastSign = sign;
                if (turns >= 4) {
                    play(speed > unit * 20 ? Spin : Purr);
                    cooldown = 3;
                    turns = 0;
                }
            }
        }
        if ((action == Nap || action == Lie) && moved) {
            play(Wake);
        }
        if (action == Wake && speed > unit * 4)
            set(Walk);
        bool gesture = action >= Left || action == Wake;
        if (gesture && time >= motions[action].duration) {
            set(Idle);
            gesture = false;
        }
        double distance = hypot(mx - x, my - y);
        if (dotMode && edge)
            side = edge;
        else if (dotMode && fabs(mx - x) > unit * .5)
            side = mx > x ? -1 : 1;
        double gap = unit * (dotMode ? dotGap : 1.28);
        bool chaseNow = distance > gap + unit * .15 && (dotMode || rest < .18 || distance > unit * 3);
        if (!gesture) {
            if (busy && !moved)
                set(Loading);
            else if (chaseNow || (moved && speed > unit * 1.2))
                set(speed > unit * 10 || distance > unit * 4 ? Run : Walk);
            else if (rest > 5.2 && allowNap)
                set(rest > 6.4 ? Nap : Lie);
            else if (rest > 3)
                set(Sit);
            else if (rest > .11 || action == Loading || action == Sit || action == Nap || action == Lie)
                set(Idle);
        }
        if (action == Walk || action == Run) {
            if (distance > unit * .3)
                heading = turn(heading, angle(mx - x, my - y), 1 - exp(-dt * 22));
            double gain = 1 - exp(-dt * (dotMode ? 5.5 : 17.) / chase);
            if (distance > gap) {
                x += (mx - x) * (1 - gap / distance) * gain;
                y += (my - y) * (1 - gap / distance) * gain;
            } else if (moved && distance < gap * .85) {
                x += dx * .26;
                y += dy * .26;
            }
        } else if (action == Left || action == Right || action == Both) {
            if (distance > unit * .35)
                heading = angle(mx - x, my - y);
        } else {
            if (rest > .35 || action != Idle) {
                double gain = 1 - exp(-dt * (dotMode ? 5.5 / chase : 9.));
                heading = turn(heading, dotMode && side < 0 ? 45 : 135, 1 - exp(-dt * 9));
                x += (mx + (dotMode ? side * dotGap : 1.26) * unit - x) * gain;
                y += (my - .28 * unit - y) * gain;
            }
        }
    }
};

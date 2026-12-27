#pragma once
// Adapted from CatKit/Yarn.swift (MIT, Leolty).
#include "motion.h"
#include <algorithm>
#include <string.h>
namespace wool {
struct Point {
    double x = 0, y = 0;
    Point operator+(Point b) const { return {x + b.x, y + b.y}; }
    Point operator-(Point b) const { return {x - b.x, y - b.y}; }
    Point operator*(double t) const { return {x * t, y * t}; }
    double norm() const { return hypot(x, y); }
};
struct Ball {
    static constexpr Point curl[] = {{-.50, .78}, {-.74, .92},  {-.62, 1.09}, {-.28, 1.14}, {.07, 1.22},
                                     {.11, 1.40}, {-.05, 1.56}, {.07, 1.71},  {.42, 1.74}};
    double dpi = 1, spin = 0, clock = 0, start = 0, batAt = -1;
    Point lo, hi, center, velocity, offset, anchor, thread[9], push;
    bool held = false, dragged = false, settling = false;
    struct Sample {
        double time;
        Point at;
    };
    Sample history[32];
    int count = 0;
    double radius() const { return 18.5 * dpi; }
    bool active() const { return held || batAt >= 0 || velocity.norm() > 0 || settling; }
    void setBounds(Point a, Point b, double scale) {
        dpi = scale;
        lo = a;
        hi = b;
    }
    void move(Point p) {
        double m = radius() + 4 * dpi;
        p.x = limit(p.x, lo.x + m, std::max(lo.x + m, hi.x - m));
        p.y = limit(p.y, lo.y + m, std::max(lo.y + m, hi.y - m));
        spin = fmod(spin + (p.x - center.x) / radius(), 6.2831853);
        center = p;
    }
    void place(Point p) {
        held = dragged = settling = false;
        velocity = {};
        batAt = -1;
        move(p);
        spin = 0;
        for (int i = 0; i < 9; i++)
            thread[i] = center + curl[i] * radius();
    }
    void grab(Point p) {
        held = true;
        dragged = false;
        offset = center - p;
        anchor = p;
        velocity = {};
        batAt = -1;
        start = clock;
        count = 1;
        history[0] = {clock, center};
    }
    void drag(Point p) {
        if (!held)
            return;
        if ((p - anchor).norm() > 3 * dpi)
            dragged = true;
        if (!dragged)
            return;
        move(p + offset);
        while (count > 0 && (clock - history[0].time > .08 || count == 32)) {
            --count;
            memmove(history, history + 1, sizeof(Sample) * count);
        }
        history[count++] = {clock, center};
    }
    void release(Point impulse) {
        if (!held)
            return;
        held = false;
        if (!dragged) {
            batAt = std::max(clock, start + .18);
            push = impulse;
        } else if (count && clock - history[0].time > .008) {
            velocity = (center - history[0].at) * (1. / (clock - history[0].time));
            if (velocity.norm() > 2200 * dpi)
                velocity = velocity * (2200 * dpi / velocity.norm());
        }
        settling = true;
    }
    void step(double dt) {
        dt = limit(dt, 0, .05);
        clock += dt;
        if (!held) {
            if (batAt >= 0 && clock >= batAt) {
                velocity = push;
                batAt = -1;
            }
            velocity = velocity * exp(-1.7 * dt);
            if (velocity.norm() < 3 * dpi)
                velocity = {};
            auto wanted = center + velocity * dt;
            move(wanted);
            if (center.x != wanted.x)
                velocity.x *= -.6;
            if (center.y != wanted.y)
                velocity.y *= -.6;
        }
        double k = limit(((held ? 200 : velocity.norm() / dpi) - 20) / 140., 0, 1);
        double calm = 1 - exp(-dt * 7 * (1 - k * k * (3 - 2 * k)));
        thread[0] = center + curl[0] * radius();
        settling = false;
        for (int i = 1; i < 9; i++) {
            auto target = center + curl[i] * radius();
            thread[i] = thread[i] + (target - thread[i]) * calm;
            double reach = (curl[i] - curl[i - 1]).norm() * radius() * 1.15;
            auto v = thread[i] - thread[i - 1];
            if (v.norm() > reach)
                thread[i] = thread[i - 1] + v * (reach / v.norm());
            if ((target - thread[i]).norm() > .30 * dpi)
                settling = true;
        }
    }
};
} // namespace wool

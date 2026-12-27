#include "../src/yarn.h"
#include "../src/model.h"
#include <cassert>
#include <cstdio>
#include <cstdint>
#include <memory>
#include <chrono>

static void simulateYarn() {
    wool::Ball b;
    b.setBounds({0, 0}, {1280, 720}, 1);
    b.place({640, 300});
    assert(!b.active());
    b.grab({645, 300});
    b.drag({647, 300});
    b.release({-400, 320});
    assert(b.active() && !b.held);
    for (int i = 0; i < 10; i++)
        b.step(.016);
    assert(b.center.x == 640);
    b.step(.035);
    assert(b.center.x < 640 && b.center.y > 300);
    for (int i = 0; i < 900; i++)
        b.step(.016);
    assert(!b.active());
    b.place({650, 200});
    b.grab({653, 201});
    for (int i = 1; i <= 6; i++) {
        b.step(.016);
        b.drag({653 + 50. * i, 201});
    }
    assert(b.center.x == 950 && b.center.y == 200);
    b.release({1, 1});
    assert(b.velocity.x > 2150 && b.velocity.x <= 2200);
    for (int i = 0; i < 24; i++)
        b.step(.016);
    assert(b.velocity.x < 0 && b.velocity.x > -1321);
    for (int i = 0; i < 800; i++)
        b.step(.016);
    assert(!b.active());
    b.grab(b.center);
    b.setBounds({-2560, -1080}, {0, 0}, 2);
    b.drag({-1100, -500});
    assert(b.center.x == -1100 && b.center.y == -500);
    for (int i = 0; i < 12; i++) {
        b.step(.016);
        b.drag({-1100, -500});
    }
    b.release({0, 0});
    assert(b.velocity.norm() < .01);
    b.place({-111111, 30000});
    assert(b.center.x == -2515 && b.center.y == -45);
    for (int i = 0; i < 1024; i++) {
        if (i % 90 == 0)
            b.grab(b.center);
        if (i % 90 < 40)
            b.drag({-2000 + 410 * cos(i * .08), -510 + 230 * sin(i * .04)});
        if (i % 90 == 40)
            b.release({70, 20});
        b.step(.016);
        for (int k = 1; k < 9; k++)
            assert((b.thread[k] - b.thread[k - 1]).norm() <
                   1.151 * b.radius() * (b.curl[k] - b.curl[k - 1]).norm());
    }
    puts("PASS yarn tap delay, grab offset, speed cap, reflection, settling, thread constraint, DPI, "
         "negative origins");
}
static uint64_t hashModel(const model::Rig& rig, const model::Look& a, float angle) {
    model::Painter renderer(rig, a, angle);
    model::Image image;
    assert(renderer.render(image));
    uint64_t h = 47;
    int solids = 0;
    for (int i = 0; i < image.w * image.h; i++) {
        auto p = image.pixels[i];
        unsigned alpha = p >> 24;
        assert(((p >> 16) & 255) <= alpha && ((p >> 8) & 255) <= alpha && (p & 255) <= alpha);
        solids += (alpha == 255);
        h = h * 37 + p;
    }
    assert(solids > 250);
    return h;
}
int main() {
    simulateYarn();
    FILE* f = fopen("assets/rig.dat", "rb");
    assert(f);
    auto poses = std::make_unique<model::Rig[]>(PER_COAT);
    assert(fread(poses.get(), sizeof(model::Rig), PER_COAT, f) == PER_COAT);
    fclose(f);
    auto a = model::Look::preset(1);
    auto base = hashModel(poses[24], a, 135);
    for (int i = 0; i < 5; i++) {
        auto edit = a;
        edit.shape[i] = 120;
        assert(base != hashModel(poses[24], edit, 135));
    }
    for (int i = 0; i < 4; i++) {
        auto edit = a;
        edit.rgb[i] = 0x51e987;
        assert(base != hashModel(poses[24], edit, 135));
    }
    a.pattern = 0;
    assert(base != hashModel(poses[24], a, 135));
    a.pattern = 2;
    assert(base != hashModel(poses[24], a, 135));
    assert(hashModel(poses[24], a, 135) != hashModel(poses[24], a, 40));
    auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < PER_COAT; i++) {
        a.pattern = i % 3;
        a.shape[0] = i % 2 ? 60 : 150;
        a.shape[1] = i % 2 ? 40 : 150;
        a.shape[2] = i % 2 ? 40 : 140;
        a.shape[3] = i % 2 ? 80 : 130;
        a.shape[4] = i % 2 ? 0 : 200;
        hashModel(poses[i], a, poses[i].heading);
    }
    printf("PASS all 1260 poses, shape sliders, colors, patterns, preview rotation, alpha. %.3f ms/frame "
           "including test checks\n",
           std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() * 1000 /
               PER_COAT);
}

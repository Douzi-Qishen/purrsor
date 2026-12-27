#pragma once
// Animated CatKit joints are in forward / left / up coordinates. The renderer
// projects them only after applying the per-character proportions.
#include "motion.h"
#include <stdlib.h>
#include <string.h>
#include <algorithm>
namespace model {
struct V {
    float x, y, z;
    V operator+(V b) const { return {x + b.x, y + b.y, z + b.z}; }
    V operator-(V b) const { return {x - b.x, y - b.y, z - b.z}; }
    V operator*(float f) const { return {x * f, y * f, z * f}; }
    float dot(V b) const { return x * b.x + y * b.y + z * b.z; }
};
struct Axes {
    V f, l, u;
    V local(V p) const { return {f.dot(p), l.dot(p), u.dot(p)}; }
    V apply(V p) const { return f * p.x + l * p.y + u * p.z; }
};
struct Rig {
    V spine[3], head;
    Axes face, body;
    V leg[4][4], tail[13], ear[2][2];
    float hip, chest, eyes, mouth, happy, dizzy, ball, heading, spinner;
    uint32_t overlay, bytes;
};
static_assert(sizeof(Rig) == 560);
enum ColorSlot { Fur, Marks, Eyes, Outline, DotColor, EdgeColor };
enum Attribute { EyesSize, EarsSize, TailSize, BodySize, LineSize };
enum Pattern { Plain, Tabby, Socks };
struct Look {
    unsigned rgb[4] = {0x030303, 0xf6f4ed, 0xe2b546, 0xf4f4f2};
    int pattern = 0;
    int shape[5] = {100, 100, 100, 100, 100};
    static Look preset(int coat) {
        Look a;
        if (coat) {
            a.rgb[Fur] = 0xeb8c33;
            a.rgb[Marks] = 0xc36111;
            a.rgb[Eyes] = 0xfaf2d6;
            a.pattern = Tabby;
        }
        return a;
    }
    bool operator==(const Look& b) const {
        return !memcmp(rgb, b.rgb, sizeof rgb) && pattern == b.pattern &&
               !memcmp(shape, b.shape, sizeof shape);
    }
};
inline unsigned mix(unsigned a, unsigned b, int k) {
    unsigned t = 256 - k;
    return (((a & 0xff00ff) * t + (b & 0xff00ff) * k) >> 8 & 0xff00ff) |
           (((a & 0xff00) * t + (b & 0xff00) * k) >> 8 & 0xff00);
}
inline float luminosity(unsigned c) {
    return ((c >> 16) * .2126f + ((c >> 8) & 255) * .7152f + (c & 255) * .0722f) / 255.f;
}
inline float frac(float x) {
    return x - floorf(x);
}
inline float sq(float x) {
    return x * x;
}
inline int constrain(int x, int a, int b) {
    return x < a ? a : x > b ? b : x;
}
enum Piece { Body = 1, Head, Ear, Tail, Leg };
struct Pixel {
    float depth, along;
    unsigned char part;
};
struct Image {
    int w, h, ox, oy;
    unsigned* pixels = nullptr;
    ~Image() { free(pixels); }
    Image() = default;
    Image(const Image&) = delete;
};
struct Painter {
    static constexpr int S = 2, U = 68 * S, W = 440 * S, H = 408 * S, X = 220 * S, Y = 300 * S;
    Pixel* depth = (Pixel*)malloc(W * H * sizeof(Pixel));
    ~Painter() { free(depth); }
    const Rig& r;
    const Look& a;
    Axes cam;
    V head, mid;
    Axes face, body;
    int left = W, top = H, right = 0, bottom = 0;
    bool dark;
    float ring;
    Painter(const Rig& rig, const Look& look, float heading) : r(rig), a(look) {
        float c = cosf(heading * .017453293f), s = sinf(heading * .017453293f);
        cam = {{c, -s * .37460659f, s * .92718385f},
               {s, c * .37460659f, -c * .92718385f},
               {0, .92718385f, .37460659f}};
        head = cam.apply(r.head);
        mid = cam.apply(r.spine[1]);
        face = {cam.apply(r.face.f), cam.apply(r.face.l), cam.apply(r.face.u)};
        body = {cam.apply(r.body.f), cam.apply(r.body.l), cam.apply(r.body.u)};
        dark = luminosity(a.rgb[Fur]) < .22f;
        ring = .00075f * a.shape[LineSize];
    }
    // A tapered tube is evaluated only over its projected footprint.
    void segment(V p, V q, float rad, float end, Piece part, float start = 0, float finish = 1) {
        float pad = (fmaxf(rad, end) + ring) * U;
        int l = std::max(0, int(X + fminf(p.x, q.x) * U - pad - 1)),
            t = std::max(0, int(Y - fmaxf(p.y, q.y) * U - pad - 1));
        int rr = std::min(W, int(X + fmaxf(p.x, q.x) * U + pad + 2)),
            b = std::min(H, int(Y - fminf(p.y, q.y) * U + pad + 2));
        left = std::min(left, l);
        top = std::min(top, t);
        right = std::max(right, rr);
        bottom = std::max(bottom, b);
        V d = q - p;
        float inv = 1 / (d.x * d.x + d.y * d.y + .000001f);
        float slope = d.z * sqrtf(inv / (1 + sq(d.z) * inv));
        for (int y = t; y < b; y++) {
            float y0 = (Y - y - .5f) / U - p.y;
            for (int x = l; x < rr; x++) {
                float x0 = (x + .5f - X) / U - p.x;
                float k = std::clamp((x0 * d.x + y0 * d.y) * inv, 0.f, 1.f);
                float z = rad + (end - rad) * k;
                float d2 = sq(x0 - k * d.x) + sq(y0 - k * d.y);
                if (d2 > sq(z + ring))
                    continue;
                Pixel& o = depth[y * W + x];
                if (d2 > z * z) {
                    if (!o.part)
                        o.part = 255;
                    continue;
                }
                float along = std::clamp(k + slope * sqrtf((z * z - d2) * inv), 0.f, 1.f);
                float radius = rad + (end - rad) * along;
                float f = radius * radius - sq(x0 - along * d.x) - sq(y0 - along * d.y);
                if (f < 0) {
                    along = k;
                    f = z * z - d2;
                }
                float h = p.z + along * d.z + sqrtf(f);
                if (!o.part || o.part == 255 || h > o.depth)
                    o = {h, start + (finish - start) * along, (unsigned char)part};
            }
        }
    }
    // Orthographic ray against the rotated skull. Face markings are in head space.
    void skull() {
        const float ax = 1 / sq(.46f), ay = 1 / sq(.563f), az = 1 / sq(.442f);
        V ray = face.local({0, 0, 1}), w = {ray.x * ax, ray.y * ay, ray.z * az};
        float inv = 1 / w.dot(ray), outer = sq(1 + ring / .49f);
        int cx = int(X + head.x * U), cy = int(Y - head.y * U), half = int((.57f + ring * 1.2f) * U) + 1;
        int l = std::max(0, cx - half), t = std::max(0, cy - half), b = std::min(H, cy + half),
            rightmost = std::min(W, cx + half);
        left = std::min(left, l);
        right = std::max(right, rightmost);
        top = std::min(top, t);
        bottom = std::max(bottom, b);
        for (int y = t; y < b; y++)
            for (int x = l; x < rightmost; x++) {
                V h = face.local({(x + .5f - X) / U - head.x, (Y - y - .5f) / U - head.y, 0});
                float hitZ = -h.dot(w) * inv;
                V k = h + ray * hitZ;
                float q = ax * k.x * k.x + ay * k.y * k.y + az * k.z * k.z;
                if (q > outer)
                    continue;
                Pixel& o = depth[y * W + x];
                if (q > 1) {
                    if (!o.part)
                        o.part = 255;
                    continue;
                }
                float z = head.z + hitZ + sqrtf((1 - q) * inv);
                if (!o.part || o.part == 255 || z > o.depth)
                    o = {z, 0, Head};
            }
    }
    unsigned paint(V point, const Pixel& s) const {
        unsigned fur = a.rgb[Fur], mark = a.rgb[Marks], eye = a.rgb[Eyes];
        V b = body.local(point - mid);
        if (a.pattern == Socks) {
            if ((s.part == Leg && s.along > .42f) || (s.part == Tail && s.along > .84f))
                return mark;
            if (s.part == Body && luminosity(mark) > luminosity(fur) &&
                (sq((b.x - .54f) / .31f) + sq(b.y / .285f) + sq((b.z + .22f) / .36f) < 1))
                return mark;
        } else if (a.pattern == Tabby) {
            if (s.part == Tail &&
                ((s.along > .12f && fabsf(frac(s.along * 6.2f + .35f) - .5f) < .14f) || s.along > .93f))
                return mark;
            if (s.part == Leg && (fabsf(s.along - .42f) < .07f || fabsf(s.along - .86f) < .07f))
                return mark;
            if (s.part == Body && fabsf(frac((b.x + .10f * b.z + .05f * sinf(7 * b.z)) * 4.6f + .18f) -
                                        .5f) < .215f * std::clamp((b.z + .25f) * 1.55f, 0.f, 1.f))
                return mark;
        }
        if (s.part != Head)
            return fur;
        V h = face.local(point - head);
        float side = fabsf(h.y);
        if (a.pattern == Tabby) {
            if (h.x > .02f && h.z > .225f && h.z < .425f &&
                (side < .026f || fabsf(side - .11f - (h.z - .32f) * .21f) < .027f))
                fur = mark;
            if (side > .3f && h.x > -.06f && h.x < .16f &&
                (fabsf(h.z + .08f + h.x * .16f) < .021f || fabsf(h.z + .195f) < .019f))
                fur = mark;
            if (h.x < -.06f && side < .36f &&
                fabsf(frac(h.z * 4.4f + .2f) - .5f) < .15f * (1 - side / .36f))
                fur = mark;
        }
        if (h.x <= 0)
            return fur;
        float k = a.shape[EyesSize] * .01f, ex = side - .215f, ey = h.z - .045f, rad = .116f * k;
        unsigned ink = fabsf(luminosity(eye) - luminosity(fur)) > .3f ? eye : dark ? 0xf5efe0 : 0x130e0a;
        if (r.dizzy > .5f) {
            float dist = hypotf(ex, ey);
            if (dist < rad * 1.25f &&
                fabsf(frac(dist / (rad * .56f) - atan2f(ey, ex) / 6.283f) - .5f) < .2f)
                return ink;
        } else if (r.happy > .5f || r.eyes < .12f) {
            float v = (r.happy > .5f ? ey : -ey) + .05f * k;
            if (v > 0 && fabsf(ex) < .106f * k && fabsf(hypotf(ex, v) - .116f * k) < .022f)
                return ink;
        } else {
            float d = fmaxf(hypotf(ex, ey) - rad, ey - (-rad * .62f + (rad * 1.62f + .05f) * r.eyes));
            if (fabsf(d) < .0215f)
                return r.eyes < .3f ? ink : eye;
            if (d < 0 && !dark)
                return 0x080808;
        }
        if (r.mouth > .05f) {
            float v = (h.z + .135f + .03f * r.mouth) / (.165f * r.mouth + .015f);
            if (v < .55f && v * v + sq(h.y / .144f) < 1)
                return v < -.34f ? 0xf2848c : 0xa91d37;
        }
        if (r.spinner >= 0) {
            float dy = h.z - .24f;
            if (fabsf(hypotf(h.y, dy) - .09f) < .019f)
                return mix(fur, ink, 55 + int(frac(atan2f(dy, h.y) / 6.283f - r.spinner) * 200));
        }
        return fur;
    }
    bool render(Image& out) {
        if (!depth)
            return false;
        memset(depth, 0, W * H * sizeof(Pixel));
        float girth = .01f * a.shape[BodySize], hip = girth * r.hip, chest = girth * r.chest;
        V pelvis = cam.apply(r.spine[0]), shoulder = cam.apply(r.spine[2]);
        segment(pelvis, mid, hip, (hip + chest) * .5f + .016f, Body);
        segment(mid, shoulder, (hip + chest) * .5f + .016f, chest, Body);
        segment(shoulder, head, chest * .9f, .315f, Body);
        for (auto& leg : r.leg) {
            float radii[] = {.188, .173, .139, .132}, at[] = {-.8, 0, 1, 1.2};
            for (int j = 0; j < 3; j++)
                segment(cam.apply(leg[j]), cam.apply(leg[j + 1]), radii[j], radii[j + 1], Leg, at[j],
                        at[j + 1]);
        }
        auto tail = [&](int n) {
            return cam.apply(r.tail[0] + (r.tail[n] - r.tail[0]) * (a.shape[TailSize] * .01f));
        };
        auto radius = [](int n) { return .111f - .069f * powf(n / 12.f, .69f); };
        for (int n = 0; n < 12; n++)
            segment(tail(n), tail(n + 1), radius(n), radius(n + 1), Tail, n / 12.f, (n + 1) / 12.f);
        for (auto& ear : r.ear) {
            V root = head + face.apply(ear[0]);
            V tip = root + face.apply(ear[1] - ear[0]) * (a.shape[EarsSize] * .01f);
            float thick = .25f * (.70f + a.shape[EarsSize] * .003f);
            segment(root, tip, thick, .034f, Ear);
        }
        skull();
        int l = std::max(0, std::min(left, X - U) / S - 2),
            t = std::max(0, std::min(top, Y - U / 2) / S - 2);
        out.w = std::min(W / S, std::max(right, X + U * 2) / S + 3) - l;
        out.h = std::min(H / S, std::max(bottom, Y + U / 2) / S + 3) - t;
        out.ox = X / S - l;
        out.oy = Y / S - t;
        out.pixels = (unsigned*)calloc(out.w * out.h, 4);
        if (!out.pixels)
            return false;
        unsigned folds = mix(a.rgb[Fur], dark ? 0xffffff : 0, dark ? 64 : 90);
        for (int j = 0; j < out.h; j++)
            for (int i = 0; i < out.w; i++) {
                unsigned red = 0, green = 0, blue = 0, alpha = 0;
                for (int v = 0; v < S; v++)
                    for (int u = 0; u < S; u++) {
                        int x = (i + l) * S + u, y = (j + t) * S + v;
                        auto& p = depth[y * W + x];
                        float xx = (x + .5f - X) / U, yy = (Y - y - .5f) / U;
                        if (!p.part) {
                            float d = sq((xx - .4f) / 1.26f) + sq((yy + .04f) / .34f);
                            if (d < 1)
                                alpha += int(64 * sq(1 - d));
                            continue;
                        }
                        unsigned c = p.part == 255 ? a.rgb[Outline] : paint({xx, yy, p.depth}, p);
                        if (p.part != 255 && r.ball < .5f && x > 0 && y > 0) {
                            for (int d : {-1, -W}) {
                                auto& q = depth[y * W + x + d];
                                if (q.part && q.part != 255 && q.part != p.part &&
                                    fabsf(q.depth - p.depth) > .20f) {
                                    c = mix(c, folds, 164);
                                    break;
                                }
                            }
                        }
                        alpha += 255;
                        red += c >> 16;
                        green += c >> 8 & 255;
                        blue += c & 255;
                    }
                out.pixels[j * out.w + i] =
                    (alpha / 4 << 24) | (red / 4 << 16) | (green / 4 << 8) | (blue / 4);
            }
        return true;
    }
};
} // namespace model

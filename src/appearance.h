#pragma once
#include "model.h"
struct Appearance {
    model::Look look[2] = {model::Look::preset(0), model::Look::preset(1)};
    int size = 100, edge = 0;
    unsigned dot = 0xf2b333, rim = 0x0b0b0b;
    bool autoRim = true;
    unsigned outline() const {
        return autoRim ? (model::luminosity(dot) < .23f ? 0xffffff : 0xb0b0b) : rim;
    }
};
static Appearance style;
static bool yarnEnabled = false;
static const model::Rig* poses = nullptr;
static const BYTE* bones = nullptr;
static const int lowShape[6] = {50, 60, 40, 40, 80, 0}, highShape[6] = {200, 150, 150, 140, 130, 200};
static const int presetSizes[] = {72, 100, 125, 150, 200};
static const unsigned swatches[6][6] = {{0x030303, 0x7c828a, 0xf5f2ec, 0xf0dfc4, 0xeb8c33, 0x6b4a34},
                                        {0xf6f4ed, 0x3a3a3d, 0x7c828a, 0xc36111, 0x4a3a32, 0xf3a6c0},
                                        {0xe2b546, 0x63b85c, 0x59b7ff, 0xdd7a2e, 0xf28ab2, 0xf7f2e6},
                                        {0xf4f4f2, 0x17171a, 0xe5b43a, 0xe8483a, 0x3d8bff, 0x7c828a},
                                        {0xf2b333, 0xff2921, 0x3d8bff, 0x63b85c, 0x0b0b0b, 0xffffff},
                                        {0x0b0b0b, 0xffffff, 0xf2b333, 0xff2921, 0x3d8bff, 0x63b85c}};
static void appearanceSettings(bool saving, const wchar_t* path, int oldSize) {
    auto value = [&](const wchar_t* section, const wchar_t* key, auto& x, int def, int low, int high) {
        if (saving) {
            wchar_t buf[24];
            swprintf(buf, 24, L"%u", (unsigned)x);
            WritePrivateProfileStringW(section, key, buf, path);
        } else {
            int v = (int)GetPrivateProfileIntW(section, key, def, path);
            x = v >= low && v <= high ? v : def;
        }
    };
    auto general = L"Purrsor";
    value(general, L"SizePercent", style.size, presetSizes[oldSize], 50, 200);
    value(general, L"DotColor", style.dot, 0xf2b333, 0, 0xffffff);
    value(general, L"Rim", style.rim, 0x0b0b0b, 0, 0xffffff);
    value(general, L"AutoRim", style.autoRim, 1, 0, 1);
    value(general, L"EdgeStyle", style.edge, 0, 0, 2);
    value(general, L"Yarn", yarnEnabled, 0, 0, 1);
    for (int i = 0; i < 2; ++i) {
        auto section = i ? L"Orange" : L"Black";
        auto& a = style.look[i];
        auto defaults = model::Look::preset(i);
        const wchar_t* colors[] = {L"Fur", L"Marks", L"Eyes", L"Border"};
        const wchar_t* lengths[] = {L"EyeSize", L"Ears", L"Tail", L"Body", L"Outline"};
        for (int k = 0; k < 4; ++k)
            value(section, colors[k], a.rgb[k], defaults.rgb[k], 0, 0xffffff);
        value(section, L"Pattern", a.pattern, defaults.pattern, 0, 2);
        for (int k = 0; k < 5; ++k)
            value(section, lengths[k], a.shape[k], 100, lowShape[k + 1], highShape[k + 1]);
    }
}
// Assemble the rendered cat and the effects exported by CatKit in a common coordinate space.
static Bitmap* customized(int id, const model::Look& a, float heading, int& ox, int& oy,
                          RECT* silhouette = nullptr) {
    const auto& p = poses[id % PER_COAT];
    model::Image sprite;
    model::Painter renderer(p, a, heading);
    if (!renderer.render(sprite))
        return nullptr;
    // Exclude transparent margins and the offset ground shadow when centering the editor.
    if (silhouette) {
        RECT bounds = {sprite.w, sprite.h, 0, 0};
        for (int y = 0; y < sprite.h; y++)
            for (int x = 0; x < sprite.w; x++) {
                if ((sprite.pixels[y * sprite.w + x] >> 24) < 150)
                    continue;
                if (x < bounds.left)
                    bounds.left = x;
                if (x >= bounds.right)
                    bounds.right = x + 1;
                if (y < bounds.top)
                    bounds.top = y;
                if (y >= bounds.bottom)
                    bounds.bottom = y + 1;
            }
        *silhouette = bounds;
    }
    int w = sprite.w, h = sprite.h;
    ox = sprite.ox;
    oy = sprite.oy;
    if (p.bytes) {
        const auto& frame = frames[id];
        ox = std::max(ox, int(frame.originX));
        oy = std::max(oy, int(frame.originY));
        const auto* png = atlas + frame.offset;
        int fw = png[18] * 256 + png[19], fh = png[22] * 256 + png[23];
        w = std::max(w + ox - sprite.ox, fw + ox - frame.originX);
        h = std::max(h + oy - sprite.oy, fh + oy - frame.originY);
    }
    auto image = new Bitmap(w, h, PixelFormat32bppPARGB);
    BitmapData dst;
    Rect rect(0, 0, w, h);
    if (image->LockBits(&rect, ImageLockModeWrite, PixelFormat32bppPARGB, &dst) != Ok) {
        delete image;
        return nullptr;
    }
    for (int y = 0; y < h; y++) {
        auto row = (BYTE*)dst.Scan0 + y * dst.Stride;
        memset(row, 0, w * 4);
        int v = y - oy + sprite.oy;
        if (v >= 0 && v < sprite.h)
            memcpy(row + (ox - sprite.ox) * 4, sprite.pixels + v * sprite.w, 4 * sprite.w);
    }
    image->UnlockBits(&dst);
    if (p.bytes) {
        auto stream = SHCreateMemStream(bones + p.overlay, p.bytes);
        if (stream) {
            {
                Bitmap fx(stream);
                Graphics g(image);
                g.DrawImage(&fx, ox - 256, oy - 304, 512, 448);
            }
            stream->Release();
        }
    }
    return image;
}

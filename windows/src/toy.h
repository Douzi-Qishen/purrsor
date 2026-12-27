#pragma once
#include "yarn.h"
namespace toy {
static HWND window = nullptr, grip = nullptr;
static int gripRadius = 0;
static Surface canvas;
static wool::Ball ball;
static bool dirty = true;
static int mid = 0;
static void bounds(POINT p) {
    HMONITOR mon = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info = {sizeof(info)};
    if (GetMonitorInfoW(mon, &info)) {
        RECT r = info.rcWork;
        ball.setBounds({double(r.left), double(r.top)}, {double(r.right), double(r.bottom)},
                       monitorDpi(mon) / 96.);
    }
}
static void quad(GraphicsPath& path, PointF a, PointF c, PointF b) {
    path.AddBezier(a, PointF((a.X + 2 * c.X) / 3, (a.Y + 2 * c.Y) / 3),
                   PointF((b.X + 2 * c.X) / 3, (b.Y + 2 * c.Y) / 3), b);
}
static void draw(Graphics& g) {
    float r = (float)ball.radius();
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform((float)mid, (float)mid);
    // Use pixel widths for the pens so narrow strands stay thin across GDI+ implementations.
    for (int i = 10; i > 0; --i) {
        float size = i * .114f;
        SolidBrush shade(Color(6, 0, 0, 0));
        g.FillEllipse(&shade, (.72f - size) * r, (.96f - size * .44f) * r, 2 * size * r, .88f * size * r);
    }
    auto local = [](int i) {
        auto p = ball.thread[i] - ball.center;
        return PointF((float)p.x, (float)p.y);
    };
    GraphicsPath end;
    PointF a = local(0);
    for (int i = 1; i < 8; i++) {
        auto p = local(i), n = local(i + 1);
        PointF target = i == 7 ? n : PointF((p.X + n.X) / 2, (p.Y + n.Y) / 2);
        quad(end, a, p, target);
        a = target;
    }
    SolidBrush cream(Color(246, 246, 242)), yellow(Color(230, 181, 58));
    Pen outer(Color(246, 246, 242), .32f * r), inner(Color(223, 176, 60), .114f * r),
        strand(Color(181, 134, 22), .085f * r);
    for (Pen* pen : {&outer, &inner, &strand})
        pen->SetLineCap(LineCapRound, LineCapRound, DashCapRound);
    g.DrawPath(&outer, &end);
    g.FillEllipse(&cream, -1.13f * r, -1.13f * r, 2.26f * r, 2.26f * r);
    g.DrawPath(&inner, &end);
    g.FillEllipse(&yellow, -r, -r, 2 * r, 2 * r);
    auto state = g.Save();
    GraphicsPath circle;
    circle.AddEllipse(-r, -r, 2 * r, 2 * r);
    g.SetClip(&circle);
    g.RotateTransform((float)(ball.spin * 57.29578));
    const float paths[][6] = {{-1, -.62, -.2, -.82, .50, -.70},     {-1, -.48, -.2, -.54, .46, -.4},
                              {-1, -.2, -.2, -.24, .42, -.13},      {-1, .08, -.2, .02, .38, .13},
                              {-1, .40, -.3, .27, .28, .41},        {.48, -.74, .82, -.12, .26, .42},
                              {.66, -.76, 1.06, .02, .4, .66},      {.8, -.62, 1.18, .14, .56, .78},
                              {-.64, .42, -.60, .62, -.46, .8},     {-.4, .4, -.36, .68, -.2, .92},
                              {-.15, .4, -.10, .7, .06, .96},       {.08, .42, .16, .7, .34, .92},
                              {-.24, -.82, -.18, -.92, -.06, -.98}, {-.02, -.8, .05, -.90, .16, -.97},
                              {.20, -.78, .26, -.86, .36, -.92}};
    for (auto& v : paths) {
        GraphicsPath s;
        quad(s, {v[0] * r, v[1] * r}, {v[2] * r, v[3] * r}, {v[4] * r, v[5] * r});
        g.DrawPath(&strand, &s);
    }
    g.Restore(state);
    strand.SetWidth(.055f * r);
    g.DrawEllipse(&strand, -.975f * r, -.975f * r, 1.95f * r, 1.95f * r);
}
static void release() {
    if (!ball.held)
        return;
    double rad = (135 + int(GetTickCount64() % 51) - 25) * .0174532925;
    ball.release({480 * cos(rad) * ball.dpi, 340 * sin(rad) * ball.dpi});
    if (GetCapture() == grip)
        ReleaseCapture();
    dirty = true;
}
static void suspend() {
    if (!window)
        return;
    if (ball.held) {
        ball.held = false;
        ReleaseCapture();
    }
    ShowWindow(grip, SW_HIDE);
    ShowWindow(window, SW_HIDE);
    dirty = true;
}
static void recall() {
    if (GetCapture() == grip)
        ReleaseCapture();
    POINT p = {};
    GetCursorPos(&p);
    bounds(p);
    double sign = p.x > (ball.lo.x + ball.hi.x) / 2 ? -1 : 1;
    ball.place({p.x + sign * 170 * ball.dpi, p.y - 40 * ball.dpi});
    dirty = true;
    if (!paused)
        schedule(16);
}
static bool drawWindow() {
    mid = (int)ceil(76 * ball.dpi);
    int side = 2 * mid;
    if (!canvas.ensure(side, side))
        return false;
    {
        Bitmap texture(canvas.width, canvas.height, canvas.width * 4, PixelFormat32bppPARGB,
                       (BYTE*)canvas.data);
        Graphics g(&texture);
        g.Clear(Color(0, 0, 0, 0));
        draw(g);
    }
    SIZE size = {side, side};
    POINT origin = {}, pos = {(LONG)round(ball.center.x) - mid, (LONG)round(ball.center.y) - mid};
    BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    if (!UpdateLayeredWindow(window, nullptr, &pos, &size, canvas.dc, &origin, 0, &blend, ULW_ALPHA))
        return false;
    // The painted window is click-through, including its shadow and thread.
    // Only the small, round grip is a mouse target.
    if (!testing && !ball.held) {
        int radius = (int)ceil(21.5 * ball.dpi);
        if (radius != gripRadius) {
            gripRadius = radius;
            HRGN region = CreateEllipticRgn(0, 0, radius * 2 + 1, radius * 2 + 1);
            if (!SetWindowRgn(grip, region, TRUE))
                DeleteObject(region);
        }
        SetWindowPos(grip, HWND_TOPMOST, pos.x + mid - radius, pos.y + mid - radius, radius * 2, radius * 2,
                     SWP_SHOWWINDOW | SWP_NOACTIVATE);
    }
    if (!IsWindowVisible(window) && !testing) {
        SetWindowPos(window, HWND_TOPMOST, pos.x, pos.y, side, side, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        SetWindowPos(layer, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    }
    return true;
}
static void step(double dt, POINT p, bool held) {
    if (!window || !yarnEnabled || paused || (!dirty && !ball.active()))
        return;
    if (ball.held) {
        if (p.x < ball.lo.x || p.x >= ball.hi.x || p.y < ball.lo.y || p.y >= ball.hi.y)
            bounds(p);
        ball.drag({double(p.x), double(p.y)});
        if (!held)
            release();
    }
    ball.step(dt);
    dirty = !drawWindow();
}
static LRESULT CALLBACK handle(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: {
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ClientToScreen(h, &p);
        ball.grab({double(p.x), double(p.y)});
        SetCapture(h);
        schedule(16);
        dirty = true;
        cat.press(1, p.x, p.y, false);
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ClientToScreen(h, &p);
        if (ball.held) {
            if (p.x < ball.lo.x || p.x >= ball.hi.x || p.y < ball.lo.y || p.y >= ball.hi.y)
                bounds(p);
            ball.drag({double(p.x), double(p.y)});
            release();
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
    case WM_CANCELMODE:
        release();
        return 0;
    case WM_ERASEBKGND:
        if (h == grip) {
            RECT r;
            GetClientRect(h, &r);
            FillRect((HDC)wp, &r, (HBRUSH)GetStockObject(WHITE_BRUSH));
        }
        return 1;
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static bool create() {
    WNDCLASSW wc = {};
    wc.hInstance = inst;
    wc.lpszClassName = L"PurrsorBall";
    wc.lpfnWndProc = handle;
    wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
    if (!RegisterClassW(&wc))
        return false;
    wc.lpszClassName = L"PurrsorGrip";
    if (!RegisterClassW(&wc))
        return false;
    grip = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                           wc.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    if (!grip || !SetLayeredWindowAttributes(grip, 0, 1, LWA_ALPHA))
        return false;
    wc.lpszClassName = L"PurrsorBall";
    window = CreateWindowExW(WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_NOACTIVATE |
                                 WS_EX_TOOLWINDOW,
                             wc.lpszClassName, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    if (window && yarnEnabled)
        recall();
    return window != nullptr;
}
} // namespace toy

#pragma once
// Modeless appearance editor. Global pointer options are separate from each coat.
namespace editor {
constexpr int width = 800, height = 574, patternId = 301, edgeId = 302, autoId = 303, coatId = 304,
              resetId = 305, doneId = 306, showDotId = 307, sliderId = 320, colorId = 400;
static HWND window = nullptr;
static HFONT normal = nullptr, heavy = nullptr;
static int scale = 96, lastX = 0;
static bool spinning = false, updating = false;
static double rotation = 135;
static int u(int n) {
    return MulDiv(n, scale, 96);
}
static HWND widget(int id) {
    return GetDlgItem(window, id);
}
static RECT box(int x, int y, int w, int h) {
    return {u(x), u(y), u(x + w), u(y + h)};
}
static int rowY(int row) {
    const int top[] = {16, 88, 124, 160, 204, 276};
    return top[row];
}
static unsigned current(int row) {
    if (row == 4)
        return style.dot;
    if (row == 5)
        return style.outline();
    return style.look[coat].rgb[row];
}
static unsigned swapChannels(unsigned c) {
    return ((c & 255) << 16) | (c & 0xff00) | (c >> 16);
}
static int& slider(int i) {
    return i ? style.look[coat].shape[i - 1] : style.size;
}
static void update() {
    if (!window)
        return;
    updating = true;
    SetWindowTextW(window, tr(L"Purrsor  ·  外观", L"Purrsor  ·  Appearance"));
    auto combo = [](int id, const wchar_t* const* items, int count, int value) {
        auto c = widget(id);
        SendMessageW(c, CB_RESETCONTENT, 0, 0);
        for (int k = 0; k < count; k++)
            SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)items[k]);
        SendMessageW(c, CB_SETCURSEL, value, 0);
    };
    const wchar_t* coats[] = {tr(L"黑猫", L"Black cat"), tr(L"橘猫", L"Orange cat")};
    const wchar_t* patterns[] = {tr(L"纯色", L"Plain"), tr(L"条纹", L"Stripes"), tr(L"袜套", L"Socks")};
    const wchar_t* edges[] = {tr(L"清晰", L"Sharp"), tr(L"柔和", L"Soft"), tr(L"无", L"None")};
    combo(coatId, coats, 2, coat);
    combo(patternId, patterns, 3, style.look[coat].pattern);
    combo(edgeId, edges, 3, style.edge);
    SetWindowTextW(widget(resetId), tr(L"恢复当前猫咪的外观", L"Reset this cat"));
    SetWindowTextW(widget(doneId), tr(L"完成", L"Done"));
    SetWindowTextW(widget(autoId), tr(L"自动配色", L"Auto color"));
    SetWindowTextW(widget(showDotId), tr(L"用光标点替换箭头", L"Replace arrow with dot"));
    SendMessageW(widget(showDotId), BM_SETCHECK, dot, 0);
    EnableWindow(widget(autoId), style.edge != 2);
    for (int row = 0; row < 6; row++) {
        SendMessageW(widget(sliderId + row), TBM_SETPOS, TRUE, slider(row));
        for (int k = 0; k < 7; k++) {
            HWND w = widget(colorId + 7 * row + k);
            wchar_t label[64];
            swprintf(label, 64, k == 6 ? tr(L"自选颜色 #%06X", L"Choose color #%06X") : L"#%06X",
                     k == 6 ? current(row) : swatches[row][k]);
            SetWindowTextW(w, label);
            EnableWindow(w, (row != 1 || style.look[coat].pattern != 0) && (row != 5 || style.edge != 2));
            InvalidateRect(w, nullptr, TRUE);
        }
    }
    InvalidateRect(window, nullptr, FALSE);
    updating = false;
}
static void layout() {
    auto create = [](int id, LPCWSTR cls, DWORD flags, int x, int y, int w, int h) {
        HWND c = widget(id);
        if (!c)
            c = CreateWindowExW(0, cls, L"", WS_CHILD | WS_TABSTOP | WS_VISIBLE | flags, 0, 0, 1, 1, window,
                                (HMENU)(INT_PTR)id, inst, nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)normal, TRUE);
        MoveWindow(c, u(x), u(y), u(w), u(h), TRUE);
    };
    if (normal) {
        DeleteObject(normal);
        DeleteObject(heavy);
    }
    auto font = [](int weight) {
        return CreateFontW(-u(14), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH,
                           L"Microsoft YaHei UI");
    };
    normal = font(400);
    heavy = font(600);
    create(coatId, L"COMBOBOX", CBS_DROPDOWNLIST, 26, 393, 248, 130);
    create(showDotId, L"BUTTON", BS_AUTOCHECKBOX, 26, 438, 248, 30);
    create(patternId, L"COMBOBOX", CBS_DROPDOWNLIST, 437, 56, 332, 130);
    create(edgeId, L"COMBOBOX", CBS_DROPDOWNLIST, 437, 244, 205, 130);
    create(autoId, L"BUTTON", BS_PUSHBUTTON, 652, 242, 117, 27);
    create(resetId, L"BUTTON", BS_PUSHBUTTON, 26, 504, 248, 36);
    create(doneId, L"BUTTON", BS_DEFPUSHBUTTON, 666, 518, 103, 34);
    for (int row = 0; row < 6; row++) {
        for (int k = 0; k < 7; k++)
            create(colorId + row * 7 + k, L"BUTTON", BS_OWNERDRAW, 435 + k * 50, rowY(row), 34, 32);
        create(sliderId + row, TRACKBAR_CLASSW, TBS_HORZ | TBS_NOTICKS, 431, 326 + 31 * row, 270, 25);
        SendMessageW(widget(sliderId + row), TBM_SETRANGE, TRUE, MAKELPARAM(lowShape[row], highShape[row]));
    }
    update();
}
static void paintChoice(DRAWITEMSTRUCT* d) {
    int n = d->CtlID - colorId, row = n / 7, k = n % 7;
    if (n < 0 || n >= 42)
        return;
    unsigned c = k == 6 ? current(row) : swatches[row][k];
    bool chosen = c == current(row);
    if (k == 6)
        for (int i = 0; i < 6; i++)
            if (swatches[row][i] == c)
                chosen = false;
    FillRect(d->hDC, &d->rcItem, white);
    Graphics g(d->hDC);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.ScaleTransform(scale / 96.f, scale / 96.f);
    bool enabled = !(d->itemState & ODS_DISABLED);
    SolidBrush fill(Color(0xff000000u | (enabled ? c : model::mix(c, 0xffffff, 191))));
    g.FillEllipse(&fill, 6, 5, 22, 22);
    Pen stroke(Color(54, 0, 0, 0), 1.f);
    g.DrawEllipse(&stroke, 6, 5, 22, 22);
    if (chosen && enabled) {
        Pen gold(Color(236, 172, 41), 2.5f);
        g.DrawEllipse(&gold, 3, 2, 28, 28);
    }
    if (k == 6) {
        Pen plus(Color(model::luminosity(c) < .50f ? 0xffffffffu : 0xff252321u), 1.9f);
        g.DrawLine(&plus, 11, 16, 23, 16);
        g.DrawLine(&plus, 17, 10, 17, 22);
    }
    if (d->itemState & ODS_FOCUS)
        DrawFocusRect(d->hDC, &d->rcItem);
}
static Surface back;
static void draw(HDC out) {
    if (!back.ensure(u(width), u(height)))
        return;
    HDC dc = back.dc;
    RECT rect = box(0, 0, width, height);
    FillRect(dc, &rect, white);
    rect = box(0, 0, 300, height);
    FillRect(dc, &rect, paper);
    SetBkMode(dc, TRANSPARENT);
    auto text = [&](int x, int y, int w, LPCWSTR s, bool muted = false, bool center = false) {
        auto old = SelectObject(dc, muted ? normal : heavy);
        SetTextColor(dc, muted ? RGB(100, 96, 90) : RGB(38, 36, 30));
        RECT r = box(x, y, w, 30);
        DrawTextW(dc, s, -1, &r,
                  DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS |
                      (center ? DT_CENTER : DT_LEFT));
        SelectObject(dc, old);
    };
    const wchar_t* names[] = {tr(L"毛色", L"Fur"),           tr(L"花纹颜色", L"Markings"),
                              tr(L"眼睛", L"Eyes"),          tr(L"轮廓", L"Outline"),
                              tr(L"光标点", L"Pointer dot"), tr(L"描边颜色", L"Edge color")};
    const wchar_t* shape[] = {tr(L"大小", L"Size"), tr(L"眼睛", L"Eyes"), tr(L"耳朵", L"Ears"),
                              tr(L"尾巴", L"Tail"), tr(L"身体", L"Body"), tr(L"轮廓", L"Outline")};
    for (int k = 0; k < 6; k++) {
        text(324, rowY(k) + 1, 106, names[k],
             (k == 1 && !style.look[coat].pattern) || (k == 5 && style.edge == 2));
        text(324, 322 + 31 * k, 106, shape[k]);
        wchar_t number[16];
        swprintf(number, 16, L"%d%%", slider(k));
        text(714, 322 + 31 * k, 65, number, true);
    }
    text(324, 52, 105, tr(L"花纹", L"Pattern"));
    text(324, 240, 105, tr(L"描边", L"Dot edge"));
    text(324, 519, 315, tr(L"更改会立即保存", L"Changes are saved automatically"), true);
    text(18, 24, 264, tr(L"外观预览", L"Preview"), false, true);
    text(8, 337, 284, tr(L"左右拖动旋转，双击复位", L"Drag to turn · Double-click to reset"), true, true);
    for (int y : {197, 316, 508}) {
        RECT line = box(324, y, 445, 1);
        FillRect(dc, &line, paper);
    }
    {
        Graphics g(dc);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        SolidBrush bg1(Color(255, 255, 255)), bg2(Color(43, 43, 46));
        g.FillRectangle(&bg1, u(18), u(67), u(132), u(258));
        g.FillRectangle(&bg2, u(150), u(67), u(132), u(258));
        int ox = 0, oy = 0;
        RECT bounds = {};
        auto catImage = customized(24, style.look[coat], (float)rotation, ox, oy, &bounds);
        if (catImage) {
            int w = catImage->GetWidth(), h = catImage->GetHeight();
            const double fit =
                fmin(236. / (bounds.right - bounds.left), 232. / (bounds.bottom - bounds.top));
            double size = fit * (.75 + .25 * style.size / 200.);
            int dx = u(int(w * size)), dy = u(int(h * size));
            auto clip = g.Save();
            g.SetClip(Rect(u(18), u(67), u(264), u(258)));
            g.DrawImage(catImage, u(150) - dx * (bounds.left + bounds.right) / (2 * w),
                        u(196) - dy * (bounds.top + bounds.bottom) / (2 * h), dx, dy);
            g.Restore(clip);
            delete catImage;
        }
        auto disc = [&](int radius, unsigned c) {
            SolidBrush brush(Color(0xff000000u | c));
            int d = u(radius);
            g.FillEllipse(&brush, u(58) - d, u(287) - d, 2 * d, 2 * d);
        };
        if (style.edge == 0) {
            disc(10, model::luminosity(style.outline()) < .5 ? 0xffffff : 0x171717);
            disc(8, style.outline());
            disc(6, style.dot);
        } else if (style.edge == 1) {
            for (int i = 10; i > 0; i--)
                disc(i, model::mix(style.dot, style.outline(), std::max(0, (i - 5) * 50)));
        } else
            disc(9, style.dot);
    }
    BitBlt(out, 0, 0, u(width), u(height), dc, 0, 0, SRCCOPY);
}
static void changed(bool pointer = false) {
    for (auto& entry : cache)
        entry.clear();
    previousFrame = -1;
    if (pointer && dot && !paused && !testing) {
        if (!setDot(false) || !setDot(true)) {
            dot = false;
            failure(tr(L"无法应用光标点样式。", L"Could not apply the pointer style."));
        }
    }
    save();
    translate();
}
static void pick(int n) {
    int row = n / 7, k = n % 7;
    unsigned rgb;
    if (k < 6)
        rgb = swatches[row][k];
    else {
        static COLORREF colors[16] = {};
        CHOOSECOLORW cc = {sizeof(cc)};
        cc.hwndOwner = window;
        cc.rgbResult = swapChannels(current(row));
        cc.lpCustColors = colors;
        cc.Flags = CC_FULLOPEN | CC_RGBINIT;
        if (!ChooseColorW(&cc))
            return;
        rgb = swapChannels(cc.rgbResult);
    }
    if (row < 4) {
        auto& skin = style.look[coat];
        skin.rgb[row] = rgb;
        if (row == 0 && skin.pattern &&
            fabs(model::luminosity(skin.rgb[1]) - model::luminosity(rgb)) < .055) {
            if (skin.pattern == model::Socks)
                skin.rgb[1] = model::luminosity(rgb) > .8 ? 0x4a3a32 : 0xf6f4ed;
            else
                skin.rgb[1] = model::mix(rgb, model::luminosity(rgb) < .22 ? 0xffffff : 0, 72);
        }
    } else if (row == 4)
        style.dot = rgb;
    else {
        style.rim = rgb;
        style.autoRim = false;
    }
    changed(row >= 4);
}
static LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
        SetBkColor((HDC)wp, RGB(247, 246, 242));
        return (LRESULT)paper;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        auto dc = BeginPaint(w, &ps);
        if (heavy)
            draw(dc);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_DRAWITEM:
        paintChoice((DRAWITEMSTRUCT*)lp);
        return TRUE;
    case WM_DPICHANGED:
        if (heavy) {
            auto r = (RECT*)lp;
            scale = HIWORD(wp);
            SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOACTIVATE | SWP_NOZORDER);
            layout();
            return 0;
        }
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK: {
        RECT preview = box(18, 67, 264, 258);
        POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        if (PtInRect(&preview, p)) {
            if (msg == WM_LBUTTONDBLCLK) {
                rotation = 135;
                InvalidateRect(w, &preview, FALSE);
            } else {
                lastX = p.x;
                spinning = true;
                SetCapture(w);
            }
        }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (spinning) {
            int x = GET_X_LPARAM(lp);
            rotation += ((x - lastX) * 120.) / scale;
            lastX = x;
            RECT preview = box(18, 67, 264, 258);
            InvalidateRect(w, &preview, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:
        if (spinning)
            ReleaseCapture();
        spinning = false;
        return 0;
    case WM_CAPTURECHANGED:
        spinning = false;
        return 0;
    case WM_HSCROLL:
        if (lp && !updating) {
            int i = GetDlgCtrlID((HWND)lp) - sliderId;
            if (i < 0 || i > 5)
                break;
            int value = (int)SendMessageW((HWND)lp, TBM_GETPOS, 0, 0);
            if (slider(i) != value) {
                slider(i) = value;
                for (auto& e : cache)
                    e.clear();
                previousFrame = -1;
                InvalidateRect(w, nullptr, FALSE);
                if (!testing) {
                    const wchar_t* keys[] = {L"SizePercent", L"EyeSize", L"Ears",
                                             L"Tail",        L"Body",    L"Outline"};
                    wchar_t buf[16];
                    swprintf(buf, 16, L"%d", value);
                    WritePrivateProfileStringW(i == 0 ? L"Purrsor"
                                               : coat ? L"Orange"
                                                      : L"Black",
                                               keys[i], buf, ini);
                }
            }
            if (LOWORD(wp) == TB_ENDTRACK)
                translate();
            return 0;
        }
        break;
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (updating)
            return 0;
        if (HIWORD(wp) == CBN_SELCHANGE) {
            int i = (int)SendMessageW((HWND)lp, CB_GETCURSEL, 0, 0);
            if (i < 0)
                return 0;
            if (id == coatId)
                coat = i;
            else if (id == patternId) {
                auto& a = style.look[coat];
                a.pattern = i;
                bool dark = model::luminosity(a.rgb[0]) < .22;
                a.rgb[1] = i == 2 ? (model::luminosity(a.rgb[0]) > .8 ? 0x4c3d36 : 0xf6f4ed)
                                  : model::mix(a.rgb[0], dark ? 0xffffff : 0, dark ? 46 : 65);
                if (i == model::Look::preset(coat).pattern && a.rgb[0] == model::Look::preset(coat).rgb[0])
                    a.rgb[1] = model::Look::preset(coat).rgb[1];
            } else if (id == edgeId)
                style.edge = i;
            else
                return 0;
            changed(id == edgeId);
        } else if (id == IDCANCEL || id == doneId || id == IDOK)
            SendMessageW(w, WM_CLOSE, 0, 0);
        else if (id == resetId) {
            style.look[coat] = model::Look::preset(coat);
            rotation = 135;
            changed();
        } else if (id == autoId) {
            style.autoRim = true;
            changed(true);
        } else if (id == showDotId) {
            command(Dot);
        } else if (id >= colorId && id < colorId + 42)
            pick(id - colorId);
        return 0;
    }
    case WM_CLOSE:
        ShowWindow(w, SW_HIDE);
        translate();
        return 0;
    case WM_DESTROY:
        DeleteObject(normal);
        DeleteObject(heavy);
        normal = heavy = nullptr;
        back.close();
        window = nullptr;
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
static void open() {
    if (!window) {
        WNDCLASSW wc = {};
        wc.hInstance = inst;
        wc.style = CS_DBLCLKS;
        wc.lpfnWndProc = proc;
        wc.lpszClassName = L"PurrsorLook";
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
        RegisterClassW(&wc);
        scale = dpi;
        DWORD flags = WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
        RECT r = box(0, 0, width, height);
        AdjustWindowRectExForDpi(&r, flags, FALSE, 0, scale);
        MONITORINFO info = {sizeof(info)};
        GetMonitorInfoW(MonitorFromWindow(panel, MONITOR_DEFAULTTONEAREST), &info);
        RECT b = info.rcWork;
        window = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"", flags,
                                 (b.left + b.right - r.right + r.left) / 2,
                                 (b.top + b.bottom - r.bottom + r.top) / 2, r.right - r.left,
                                 r.bottom - r.top, panel, nullptr, inst, nullptr);
        if (!window)
            return;
        scale = GetDpiForWindow(window);
        layout();
    }
    update();
    ShowWindow(window, SW_SHOWNORMAL);
    SetForegroundWindow(window);
}
} // namespace editor
